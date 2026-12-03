#include "mod/session2/ondemand_owner.h"

#include <windows.h>

#include <safetyhook.hpp>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <format>
#include <span>
#include <string>
#include <vector>

#include "mod/game/offsets.h"
#include "mod/game/safe_memory.h"
#include "mod/log.h"
#include "mod/session2/ondemand_owner_logic.h"
#include "mod/session2/p8_probes.h"
#include "mod/session2/server.h"

namespace cdmp::session2 {
namespace {

namespace g2976 = game::build_2976;
using odo::Mode;
using odo::Verdict;

// ---------------------------------------------------------------- 1.0.0.3850: verified bytes
// (Listings of 2026-12-03: the 2444 handler 0x2DE8580 = TrocTrSceneLevelOnDemandGimmickUnspawnReq vtable 0x60F8C18
// slot 2, its worker 0x2C06740 (.pdata [0x2C06740, 0x2C06F68)), the 2481 worker 0x2C05D20, the Ack writer 0x2DC1C50
// (.pdata [0x2DC1C50, 0x2DC218F)); the writer's only callers are the two workers, each worker's only caller its
// handler.)

// R: the Ack writer's entry: mov [rsp+8],rbx | mov [rsp+0x20],r9 | mov [rsp+0x18],r8 (the patch takes the first).
constexpr uintptr_t kAckWriter = 0x2DC1C50;
constexpr uint8_t kAckWriterHead[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x4C, 0x89, 0x4C,
                                        0x24, 0x20, 0x4C, 0x89, 0x44, 0x24, 0x18};
// Its spawn call (the 2481 worker): mov byte [rbp+0x860],1 | ... | mov r9,[rbp+0x870] (the handler's id span, its 5th
// argument) | lea r8,[rbp+0x860] (&flag) | lea rdx,[rsp+0x50] | mov rcx,r13 (the requester) | call 0x2DC1C50.
constexpr uintptr_t kSpawnAckCall = 0x2C064EF;
constexpr uint8_t kSpawnAckCallBytes[68] = {
    0xC6, 0x85, 0x60, 0x08, 0x00, 0x00, 0x01, 0x48, 0x8D, 0x1D, 0xCB, 0x3C, 0x4F, 0x03, 0x48, 0x89, 0x5C,
    0x24, 0x50, 0xC6, 0x44, 0x24, 0x58, 0x01, 0x48, 0x8D, 0x05, 0xDA, 0x3C, 0x4F, 0x03, 0x48, 0x89, 0x44,
    0x24, 0x50, 0x4C, 0x89, 0x6C, 0x24, 0x60, 0x4C, 0x8B, 0x8D, 0x70, 0x08, 0x00, 0x00, 0x4C, 0x8D, 0x85,
    0x60, 0x08, 0x00, 0x00, 0x48, 0x8D, 0x54, 0x24, 0x50, 0x49, 0x8B, 0xCD, 0xE8, 0x1D, 0xB7, 0x1B, 0x00};
// Its unspawn call (the 2444 worker, after the key loops): mov byte [rsp+0x20],0 (&flag) | ... | mov rcx,[rbp+0x420]
// (the requester) | lea r9,[rbp-0x70] (= {[rbp+0x1C0], dword [rbp+0x1C8]}: the ids unspawned) | lea r8,[rsp+0x20] |
// lea rdx,[rsp+0x78] | call 0x2DC1C50.
constexpr uintptr_t kUnspawnAckCall = 0x2C06E7E;
constexpr uint8_t kUnspawnAckCallBytes[63] = {
    0xC6, 0x44, 0x24, 0x20, 0x00, 0x48, 0x8D, 0x1D, 0x3E, 0x33, 0x4F, 0x03, 0x48, 0x89, 0x5C, 0x24,
    0x78, 0xC6, 0x45, 0x80, 0x01, 0x48, 0x8D, 0x05, 0x4E, 0x33, 0x4F, 0x03, 0x48, 0x89, 0x44, 0x24,
    0x78, 0x48, 0x8B, 0x8D, 0x20, 0x04, 0x00, 0x00, 0x48, 0x89, 0x4D, 0x88, 0x4C, 0x8D, 0x4D, 0x90,
    0x4C, 0x8D, 0x44, 0x24, 0x20, 0x48, 0x8D, 0x54, 0x24, 0x78, 0xE8, 0x93, 0xAD, 0x1B, 0x00};
// S: the unspawn worker's prologue: r8 (the requester) stored at [entry rsp+0x18]; 7 pushes; lea rbp,[rsp-0x3D0];
// sub rsp,0x4D0. So rbp = entry rsp - 0x408 and the requester is [rbp+0x420] (read again so at 0x2C06E9F).
constexpr uintptr_t kWorker = 0x2C06740;
constexpr uint8_t kWorkerHead[41] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x4C, 0x89, 0x44, 0x24, 0x18, 0x48,
                                     0x89, 0x54, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55,
                                     0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0xAC, 0x24, 0x30, 0xFC, 0xFF,
                                     0xFF, 0x48, 0x81, 0xEC, 0xD0, 0x04, 0x00, 0x00};
// The key loop (r14 = the key, [r14] its u32): its on-demand object looked up by id: lea rdi,[r8+0x20] (the 16-byte
// id) | add r8,0x30 | lea rdx,[rsp+0x58] (the result: +0x10 = found) | mov rcx,r13 | call 0x1A94B00.
constexpr uintptr_t kIdBlock = 0x2C06924;
constexpr uint8_t kIdBlockBytes[21] = {0x49, 0x8D, 0x78, 0x20, 0x49, 0x83, 0xC0, 0x30, 0x48, 0x8D, 0x54,
                                       0x24, 0x58, 0x49, 0x8B, 0xCD, 0xE8, 0xC7, 0xE1, 0xE8, 0xFE};
// The hook site, right after that call: nop | cmp [rsp+0x68],bl (bl = 0 here) | je 0x2C06C05 (not found: the game's
// error path, untouched). The patch: the nop and the cmp (5 bytes; no branch in the function targets 0x2C0693A-D).
constexpr uintptr_t kKeyHook = 0x2C06939;
constexpr uint8_t kKeyHookHead[11] = {0x90, 0x38, 0x5C, 0x24, 0x68, 0x0F, 0x84, 0xC1, 0x02, 0x00, 0x00};
// The way out for a skipped key: the native exit of a key whose group is still in use (jumped to from 0x2C06A26 /
// 0x2C06A3E / 0x2C06A50 after the group's own handle is released): the lookup result at [rsp+0x58] destroyed (its
// vtables, then 0x16E3A50), rdi := the handle vtable, jmp 0x2C06BE4.
constexpr uintptr_t kSkipResume = 0x2C06A56;
constexpr uint8_t kSkipResumeBytes[52] = {
    0x48, 0x8D, 0x05, 0xE3, 0x0E, 0x18, 0x03, 0x48, 0x89, 0x44, 0x24, 0x58, 0x48, 0x8D, 0x05, 0x17, 0x7D, 0xF0,
    0x02, 0x48, 0x89, 0x44, 0x24, 0x58, 0x48, 0x8D, 0x3D, 0x8B, 0xDF, 0x0C, 0x03, 0x48, 0x89, 0x7C, 0x24, 0x58,
    0x48, 0x8D, 0x4C, 0x24, 0x58, 0xE8, 0xCC, 0xCF, 0xAD, 0xFE, 0x90, 0xE9, 0x5A, 0x01, 0x00, 0x00};
// 0x2C06BE0: lea r12,[r13+8] (the B6D path's; the group path sets it at 0x2C069B1 before the exit above, so the skip
// sets r12 itself) | mov [rsp+0x30],rdi | lea rcx,[rsp+0x30] | call 0x16E3A50 (the key's actor handle released) |
// add r14,4 | cmp r14,rsi | jne 0x2C06880 (the next key) | jmp 0x2C067F2 (the group members, then the Ack).
constexpr uintptr_t kLoopTail = 0x2C06BE0;
constexpr uint8_t kLoopTailBytes[37] = {0x4D, 0x8D, 0x65, 0x08, 0x48, 0x89, 0x7C, 0x24, 0x30, 0x48, 0x8D, 0x4C, 0x24,
                                        0x30, 0xE8, 0x5D, 0xCE, 0xAD, 0xFE, 0x49, 0x83, 0xC6, 0x04, 0x4C, 0x3B, 0xF6,
                                        0x0F, 0x85, 0x80, 0xFC, 0xFF, 0xFF, 0xE9, 0xED, 0xFB, 0xFF, 0xFF};
constexpr uintptr_t kW_Requester = 0x420;  // [rbp+0x420]
constexpr uintptr_t kW_Found = 0x68;       // byte [rsp+0x68]
constexpr uint32_t kActor_Key = 0x60;      // a character actor's key (the Nak / Ack name it)
// An Ack's ids are read in one guarded copy (review 2026-12-03: the game's id vectors grow past 32 by design); the
// writer sends at most a packet's worth (0x7FC1 bytes / 16), so 2048 never cuts a real one.
constexpr uint32_t kMaxAckIds = 2048;

std::atomic<bool> g_started{false}, g_reset{false};
std::atomic<uint8_t> g_mode{0};
uintptr_t g_base = 0;
SafetyHookMid g_ack_mid, g_key_mid;
// The thread the hooks run on (the server's): the first one adopted, again after a replaced server; on any other
// thread a hook only counts and passes (the table is not shared).
std::atomic<DWORD> g_thread{0};

// The server's thread only (both hooks).
odo::OwnerTable<2048> g_table;
uint32_t g_user2 = 0;
uint64_t g_clock = 0;
odo::Id g_ack_buf[kMaxAckIds];

// Counters (the summary reads them from its own thread).
std::atomic<uint64_t> g_acks[2][2] = {};  // [flag 0 unspawn / 1 spawn][requester 0 the host's client / 1 user 2]
std::atomic<uint64_t> g_ack_ids[2] = {};
std::atomic<uint64_t> g_ack_odd{0}, g_ack_bad{0}, g_ack_cut{0}, g_ack_not_player{0}, g_ack_multi{0},
    g_other_thread{0};
std::atomic<uint64_t> g_keys{0}, g_not_found{0}, g_unread{0};
std::atomic<uint64_t> g_verdict[static_cast<size_t>(Verdict::Count)] = {};
std::atomic<uint64_t> g_skip_by[2] = {};  // [0 the host's client asked / 1 user 2 asked]
std::atomic<uint64_t> g_forgotten{0}, g_user2_changes{0}, g_resets{0}, g_evicted{0};
std::atomic<uint32_t> g_used{0};
std::atomic<int> g_skip_lines{0}, g_rec_lines{0};
constexpr int kMaxSkipLines = 30, kMaxRecLines = 6;

bool bytes_at(uintptr_t rva, std::span<const uint8_t> want) {
    std::vector<uint8_t> got(want.size());
    return game::safe_read(g_base + rva, got.data(), got.size()) && std::memcmp(got.data(), want.data(), want.size()) == 0;
}

std::string hex(const odo::Id& id) {
    std::string s;
    for (uint8_t b : id.b) s += std::format("{:02X}", b);
    return s;
}

// At the top of each hook: false on a thread that is not the server's (counted; the hook then does nothing). On the
// server's: a replaced server forgets everything; the table follows user 2.
bool enter() noexcept {
    const DWORD me = GetCurrentThreadId();
    DWORD t = g_thread.load(std::memory_order_relaxed);
    if (t != me) {
        if (g_reset.load(std::memory_order_relaxed)) {
            g_thread.store(me, std::memory_order_relaxed);  // a replaced server: its thread from now on
        } else if (t != 0 || !g_thread.compare_exchange_strong(t, me, std::memory_order_relaxed)) {
            g_other_thread.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
    }
    if (g_reset.load(std::memory_order_relaxed) && g_reset.exchange(false)) {
        g_table.clear();
        g_resets.fetch_add(1, std::memory_order_relaxed);
    }
    const uint32_t now = server_user2_player_key();
    if (now != g_user2) {
        size_t gone = 0;
        g_user2 = odo::follow_user2(g_table, g_user2, now, &gone);
        g_forgotten.fetch_add(gone, std::memory_order_relaxed);
        g_user2_changes.fetch_add(1, std::memory_order_relaxed);
    }
    return true;
}

// R: every UpdateOnDemandGimmickAck the server writes (the server's thread). Reads only.
void ack_mid(safetyhook::Context& ctx) {
    if (!enter()) return;
    const auto flag = ctx.r8 ? game::fast<uint8_t>(ctx.r8) : std::nullopt;
    if (!flag || *flag > 1) {
        g_ack_odd.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    const int f = *flag;
    const uint32_t req = ctx.rcx ? game::fast<uint32_t>(ctx.rcx + kActor_Key).value_or(0) : 0;
    g_acks[f][req && req == g_user2 ? 1 : 0].fetch_add(1, std::memory_order_relaxed);
    const uintptr_t ids = ctx.r9 ? game::fast<uintptr_t>(ctx.r9).value_or(0) : 0;
    const uint32_t count = ctx.r9 ? game::fast<uint32_t>(ctx.r9 + 8).value_or(0) : 0;
    if (!count) return;
    if (!ids) {
        g_ack_bad.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    if (f == 1 && !odo::player_key(req)) {
        g_ack_not_player.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    // A spawn Ack lists the request's whole span, also an id the worker skipped (not found, or already standing for
    // the other player) when another id of the same request spawned (review 2026-12-03, 0x2C06086 / 0x2C060CB): its
    // owner cannot be told, so a multi-id spawn Ack records nothing (every 2481 of cs153q-s had one id).
    if (f == 1 && count > 1) {
        g_ack_multi.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    const uint32_t n = std::min(count, kMaxAckIds);
    if (count > kMaxAckIds) g_ack_cut.fetch_add(1, std::memory_order_relaxed);
    if (!game::safe_read(ids, g_ack_buf, static_cast<size_t>(n) * sizeof g_ack_buf[0].b)) {
        g_ack_bad.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    for (uint32_t i = 0; i < n; ++i) {
        if (f == 1) {
            g_table.set(g_ack_buf[i], req, ++g_clock);
        } else {
            g_table.forget(g_ack_buf[i]);
        }
    }
    g_ack_ids[f].fetch_add(n, std::memory_order_relaxed);
    g_used.store(static_cast<uint32_t>(g_table.used()), std::memory_order_relaxed);
    g_evicted.store(g_table.evicted(), std::memory_order_relaxed);
    if (f == 1 && g_rec_lines.fetch_add(1, std::memory_order_relaxed) < kMaxRecLines) {
        log::info("OnDemandOwner: spawned for {} (character 0x{:08X}): id {}",
                  req == g_user2 ? "user 2" : "the host's client (not user 2)", req, hex(g_ack_buf[0]));
    }
}

// S: each key of a 2444 whose on-demand object the server found (the server's thread).
void key_mid(safetyhook::Context& ctx) {
    if (!enter()) return;
    g_keys.fetch_add(1, std::memory_order_relaxed);
    // [rsp+0x68] and [rbp+0x420] are this frame's and its caller's, on this thread's own stack.
    const uint8_t found = *reinterpret_cast<const volatile uint8_t*>(ctx.rsp + kW_Found);
    if (!found) {
        g_not_found.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    const uintptr_t requester = *reinterpret_cast<const volatile uintptr_t*>(ctx.rbp + kW_Requester);
    const uint32_t req = requester ? game::fast<uint32_t>(requester + kActor_Key).value_or(0) : 0;
    odo::Id id;
    if (!ctx.rdi || !game::fast_read(ctx.rdi, id.b, sizeof id.b)) {
        g_unread.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    const Verdict v = odo::decide(g_table.owner(id), req, g_user2);
    g_verdict[static_cast<size_t>(v)].fetch_add(1, std::memory_order_relaxed);
    if (v != Verdict::Skip) return;
    const int by = req == g_user2 ? 1 : 0;
    g_skip_by[by].fetch_add(1, std::memory_order_relaxed);
    const bool act = static_cast<Mode>(g_mode.load(std::memory_order_relaxed)) == Mode::On;
    if (act) {
        ctx.r12 = ctx.r13 + 8;  // as 0x2C069B1 / 0x2C06BE0 leave it for the group loop after the keys
        ctx.rip = g_base + kSkipResume;
    }
    if (g_skip_lines.fetch_add(1, std::memory_order_relaxed) < kMaxSkipLines) {
        const uint32_t key = ctx.r14 ? game::fast<uint32_t>(ctx.r14).value_or(0) : 0;
        log::info("OnDemandOwner: {} unspawn 2444 of actor 0x{:08X} (id {}): {}, {}'s client spawned it",
                  by ? "user 2's" : "the host's client's", key, hex(id), act ? "SKIPPED" : "[would skip]",
                  by ? "the host" : "user 2");
    }
}

bool code_ready() {
    return bytes_at(kAckWriter, kAckWriterHead) && bytes_at(kSpawnAckCall, kSpawnAckCallBytes) &&
           bytes_at(kUnspawnAckCall, kUnspawnAckCallBytes) && bytes_at(kWorker, kWorkerHead) &&
           bytes_at(kIdBlock, kIdBlockBytes) && bytes_at(kKeyHook, kKeyHookHead) &&
           bytes_at(kSkipResume, kSkipResumeBytes) && bytes_at(kLoopTail, kLoopTailBytes);
}

void summary() {
    std::string v;
    for (size_t i = 0; i < static_cast<size_t>(Verdict::Count); ++i) {
        if (const uint64_t n = g_verdict[i].load()) {
            v += std::format("{}{} {}", v.empty() ? "" : ", ", odo::verdict_name(static_cast<Verdict>(i)), n);
        }
    }
    const bool act = static_cast<Mode>(g_mode.load()) == Mode::On;
    log::info("OnDemandOwner summary (ondemand_owner={}): spawn Acks the host's client {} / user 2 {} ({} ids), unspawn "
              "Acks the host's client {} / user 2 {} ({} ids) | unspawn keys {}: not found {}, unread {}{}{} | {} "
              "{} (the host's client asked {}, user 2 {}) | table {}/{} used, evicted {} | user 2 changes {} (ids "
              "forgotten {}), resets {} | odd Acks {} bad {} cut {} not a player {}, multi-id spawn Acks not recorded {} | "
              "calls on another thread {}",
              odo::mode_name(static_cast<Mode>(g_mode.load())), g_acks[1][0].load(), g_acks[1][1].load(),
              g_ack_ids[1].load(), g_acks[0][0].load(), g_acks[0][1].load(), g_ack_ids[0].load(), g_keys.load(),
              g_not_found.load(), g_unread.load(), v.empty() ? "" : ", ", v, act ? "skipped" : "would skip",
              g_skip_by[0].load() + g_skip_by[1].load(), g_skip_by[0].load(), g_skip_by[1].load(), g_used.load(),
              decltype(g_table)::size(), g_evicted.load(), g_user2_changes.load(), g_forgotten.load(),
              g_resets.load(), g_ack_odd.load(), g_ack_bad.load(), g_ack_cut.load(), g_ack_not_player.load(),
              g_ack_multi.load(), g_other_thread.load());
}

uint64_t activity() {
    return g_acks[0][0].load() + g_acks[0][1].load() + g_acks[1][0].load() + g_acks[1][1].load() + g_keys.load();
}

DWORD WINAPI module_thread(LPVOID) {
    g_base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    std::vector<gad::Section> secs;
    if (g_base != g2976::kImageBase || !game::safe_read(g_base, &dos, sizeof dos) ||
        !game::safe_read(g_base + dos.e_lfanew, &nt, sizeof nt) || nt.FileHeader.TimeDateStamp != g2976::kPeTimestamp ||
        !p8_exe_sections(g_base, secs)) {
        log::error("OnDemandOwner: not the game build this was made for (or its sections unreadable); off");
        return 0;
    }
    bool ready = false;
    for (int i = 0; i < 24000 && !(ready = code_ready()); ++i) Sleep(5);
    if (!ready) {
        log::error("OnDemandOwner: the server's on-demand gimmick code is not the expected one (1.0.0.3850) after 2 "
                   "minutes; nothing hooked");
        return 0;
    }
    if (!p8_install_mid(g_base, secs, kAckWriter, 5, kAckWriterHead, &ack_mid, g_ack_mid, "OnDemandOwner",
                        "the server's UpdateOnDemandGimmickAck writer 0x2DC1C50 (entry)")) {
        log::error("OnDemandOwner: no owners without the Ack writer's hook; off");
        return 0;
    }
    const bool s = p8_install_mid(g_base, secs, kKeyHook, 5, kKeyHookHead, &key_mid, g_key_mid, "OnDemandOwner",
                                  "the server's unspawn worker, each key after its object's lookup (0x2C06939)");
    const Mode mode = static_cast<Mode>(g_mode.load());
    log::info("OnDemandOwner ON (ondemand_owner={}): owners from the server's Acks (0x2DC1C50, spawn flag 1 / unspawn "
              "flag 0); each 2444 key {}",
              odo::mode_name(mode),
              !s ? "NOT checked (its hook refused)"
                 : mode == Mode::On ? "whose object the OTHER player's client spawned is skipped (0x2C06939 -> the "
                                      "worker's own exit 0x2C06A56)"
                                    : "whose object the other player's client spawned is only counted ([would skip])");
    uint64_t last = 0;
    for (;;) {
        Sleep(60000);
        const uint64_t now = activity();
        if (now == last) continue;
        last = now;
        summary();
    }
}

}  // namespace

void ondemand_owner_start(const std::string& raw, bool guest) {
    const odo::ParsedMode p = odo::parse_mode(raw);
    if (!p.known) log::warn("OnDemandOwner: ondemand_owner='{}' is not 0, probe or 1; off", raw);
    if (p.mode == Mode::Off) return;
    if (guest) {
        log::info("OnDemandOwner: ondemand_owner={} is the host's only; nothing on the guest", raw);
        return;
    }
    if (g_started.exchange(true)) return;
    g_mode.store(static_cast<uint8_t>(p.mode));
    if (HANDLE h = CreateThread(nullptr, 0, module_thread, nullptr, 0, nullptr)) CloseHandle(h);
}

void ondemand_owner_on_server_replaced() noexcept {
    if (g_started.load(std::memory_order_relaxed)) g_reset.store(true, std::memory_order_relaxed);
}

}  // namespace cdmp::session2
