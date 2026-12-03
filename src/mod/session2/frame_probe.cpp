#include "mod/session2/frame_probe.h"

#include <windows.h>

#include <safetyhook.hpp>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <format>
#include <iterator>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "mod/game/offsets.h"
#include "mod/game/safe_memory.h"
#include "mod/log.h"
#include "mod/session2/p8_probes.h"
#include "mod/session2/server.h"

namespace cdmp::session2 {
namespace {

namespace g2976 = game::build_2976;

// 1.0.0.3732 (build/decomp/notes_gimmick_handoff.md section 3.2): ClientGimmickActorComponent's frame-event runner.
// Entry: mov [rsp+8],rbx | mov [rsp+0x10],rsi | mov [rsp+0x18],rdi (three 5-byte instructions; the patch takes the
// first). rcx = the component ([rcx+8] = the gimmick actor), r8 = the local player ([[r8+0xA0]+0x60] = its user); its
// test at +0x6E: cmp [gimmick+0x90],eax; jne -> a silent return.
constexpr uintptr_t kRunner = 0xA4AF50;
constexpr uint8_t kRunnerHead[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10,
                                     0x48, 0x89, 0x7C, 0x24, 0x18};
constexpr uint32_t kComp_Actor = 0x08, kActor_Key = 0x60, kActor_Controller = 0x90, kPlayer_User = 0xA0,
                   kUser_Key = 0x60;
// 3732 opcodes (notes section 0 / 3.3): the summon at a cast, and the bite.
constexpr uint16_t kOpSummon = 3010, kOpDoStep = 2526;
constexpr size_t kHeader = 5;

struct Slot {
    std::atomic<uint32_t> key{0};
    std::atomic<uint32_t> calls{0}, refused{0}, ctl{0}, local{0};
};
constexpr size_t kSlots = 1024;
Slot g_tab[kSlots];
std::atomic<uint64_t> g_calls{0}, g_refused{0}, g_unread{0}, g_full{0};
std::atomic<int> g_lines{0};
constexpr int kMaxLines = 30;
SafetyHookMid g_mid;
std::atomic<bool> g_on{false}, g_server_on{false}, g_guest{false};
std::atomic<uintptr_t> g_base{0};
// [op 0 summon / 1 bite / 2 trigger enter][0 host's client / 1 user 2]
std::atomic<uint64_t> g_srv[3][2] = {};
std::atomic<int> g_srv_lines[3][2] = {};  // [op][origin], as g_srv
// 2026-12-03 (3850, build/port3850/troc_3840_3850.csv): GamePlayTriggerInfoEnterReq, a client's report that a
// character entered a game play trigger (trigger_share.h: the joined player's client sent none without the trigger
// states). Counted; the first 16 of each sender logged with their actor and trigger keys.
constexpr uint16_t kOpTriggerEnter = 2960;
constexpr int kMaxSrvLines = 20;

// 2026-12-03 (cs153o, 3850 captures): the fishing spot's summoners are on-demand scene gimmicks, spawned at a client's
// SceneLevelOnDemandGimmickSpawnReq 2481; the joined player's client got 476 SpawnOnDemandGimmickNak 2934 for its 534.
// The server's handler (TrocTrSceneLevelOnDemandGimmickSpawnReq vtable 0x60F8C38 slot 2 = 0x2DE7E60) calls its worker
// 0x2C05D20 at +0x2DE82C7 with rdx = &error ([rbp+0x10B8]), r8 = the requester's user (rbx, kept across the call),
// r9d = the scene level's name hash ([rbp-0x38]) and a span of 16-byte object ids ([rbp-0x50] ptr, [rbp-0x48] count);
// the next instruction (+0x2DE82CC, cmp dword [rbp+0x10B8],0; je) sends the Nak when the error is not 0. A mid hook
// there reads which error refuses which sender. The names are those registered next to each error variable in the
// worker (pairing by the nearest registration; the value is logged too).
// 2026-12-03 (cs153q): far from the host the dock's summoner spawned and loaded on the joined player's game (actor
// 0xB0100432, the same load data as near the host) but no frame event ran on either game; near the host its load made
// both games run them from ClientGimmickActorComponent slot 96 (0xA54060). Its entry: r9 = a context, [r9+0x58] set ->
// the event is queued in a ring ([[0x73F0CD0]+0x20]+0xF38) instead of run; r8w = the event index. Logged per call
// (budgeted): the gimmick, queued or run, the index, the caller.
constexpr uintptr_t kSlot96 = 0xA54060;
constexpr uint8_t kSlot96Head[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10,
                                     0x48, 0x89, 0x7C, 0x24, 0x18};
SafetyHookMid g_slot96_mid;
std::atomic<uint64_t> g_slot96_calls{0}, g_slot96_queued{0};
std::atomic<int> g_slot96_lines{0};
constexpr int kMaxSlot96Lines = 40;
constexpr uintptr_t kSpawnCheck = 0x2DE82CC;
constexpr uint8_t kSpawnCheckHead[9] = {0x83, 0xBD, 0xB8, 0x10, 0x00, 0x00, 0x00, 0x74, 0x48};
constexpr intptr_t kSpawn_Err = 0x10B8, kSpawn_Level = -0x38, kSpawn_Ids = -0x50, kSpawn_Count = -0x48;
struct ErrVar {
    uint32_t rva;
    const char* name;
};
constexpr ErrVar kSpawnErrs[] = {{0x735D6AC, "InvalidActorKey"},
                                 {0x7367808, "SelfPlayerActor"},
                                 {0x737B334, "NotSpawnableOnDemandGimmick"},
                                 {0x737B338, "FailSpawnOnDemandGimmick"},
                                 {0x737B32C, "NotSyncSceneLevel"},
                                 {0x737B328, "InvalidSceneLevelNameHash"}};
constexpr size_t kSpawnErrN = std::size(kSpawnErrs);
SafetyHookMid g_spawn_mid;
std::atomic<bool> g_spawn_on{false};
// [origin 0 the host's client / 1 user 2 / 2 neither][0 accepted / 1 refused]
std::atomic<uint64_t> g_spawn[3][2] = {};
// [origin][error index; kSpawnErrN = a value none of the six holds]
std::atomic<uint64_t> g_spawn_err[3][kSpawnErrN + 1] = {};
std::atomic<int> g_spawn_lines[3][2] = {};
constexpr int kMaxSpawnRefusedLines = 12, kMaxSpawnAcceptedLines = 4;
const char* const kOrigin[3] = {"the host's client", "user 2", "neither user"};

Slot* slot_for(uint32_t key) noexcept {
    const size_t h = (static_cast<size_t>(key) * 2654435761u) & (kSlots - 1);
    for (size_t i = 0; i < 64; ++i) {
        Slot& s = g_tab[(h + i) & (kSlots - 1)];
        uint32_t k = s.key.load(std::memory_order_relaxed);
        if (k == key) return &s;
        if (k == 0) {
            if (s.key.compare_exchange_strong(k, key, std::memory_order_relaxed) || k == key) return &s;
        }
    }
    return nullptr;
}

void runner_mid(safetyhook::Context& ctx) {
    g_calls.fetch_add(1, std::memory_order_relaxed);
    const auto gimmick = game::fast_ptr(ctx.rcx + kComp_Actor);
    const auto user = ctx.r8 ? game::fast_ptr(ctx.r8 + kPlayer_User) : std::nullopt;
    const auto key = gimmick ? game::fast<uint32_t>(*gimmick + kActor_Key) : std::nullopt;
    const auto ctl = gimmick ? game::fast<uint32_t>(*gimmick + kActor_Controller) : std::nullopt;
    const auto local = user ? game::fast<uint32_t>(*user + kUser_Key) : std::nullopt;
    if (!key || !ctl) {
        g_unread.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    const uint32_t loc = local ? *local : 0;
    const bool refuse = *ctl != loc;
    if (refuse) g_refused.fetch_add(1, std::memory_order_relaxed);
    Slot* s = slot_for(*key);
    if (!s) {
        g_full.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    s->calls.fetch_add(1, std::memory_order_relaxed);
    s->ctl.store(*ctl, std::memory_order_relaxed);
    s->local.store(loc, std::memory_order_relaxed);
    // 2026-12-03 (cs153k): the first run of each key named, refused or not, with its caller (the entry's return
    // address as an offset from the image base: which path ran it, e.g. an arrival or a server event).
    const uint32_t n = s->calls.load(std::memory_order_relaxed);
    const bool first_refusal = refuse && s->refused.fetch_add(1, std::memory_order_relaxed) == 0;
    if ((first_refusal || n == 1) && g_lines.fetch_add(1, std::memory_order_relaxed) < kMaxLines) {
        const auto ret = game::fast<uintptr_t>(ctx.rsp);
        const uintptr_t base = g_base.load(std::memory_order_relaxed);
        const uintptr_t off = ret && *ret > base ? *ret - base : 0;
        log::info("FrameProbe [{}]: gimmick 0x{:08X}: {} (controller 0x{:08X}, this game's user 0x{:08X}), called "
                  "from +0x{:X}",
                  g_guest.load() ? "guest" : "host", *key,
                  refuse ? "its frame events stop here: first refusal of this key" : "first run, not refused", *ctl, loc,
                  off);
    }
}

// Slot 96's entry, both games. Reads only.
void slot96_mid(safetyhook::Context& ctx) {
    g_slot96_calls.fetch_add(1, std::memory_order_relaxed);
    const uint8_t queued = ctx.r9 ? game::fast<uint8_t>(ctx.r9 + 0x58).value_or(0xFF) : 0xFE;
    if (queued == 1) g_slot96_queued.fetch_add(1, std::memory_order_relaxed);
    if (g_slot96_lines.fetch_add(1, std::memory_order_relaxed) >= kMaxSlot96Lines) return;
    const auto gimmick = game::fast_ptr(ctx.rcx + kComp_Actor);
    const uint32_t key = gimmick ? game::fast<uint32_t>(*gimmick + kActor_Key).value_or(0) : 0;
    const uint32_t ctl = gimmick ? game::fast<uint32_t>(*gimmick + kActor_Controller).value_or(0) : 0;
    const auto ret = game::fast<uintptr_t>(ctx.rsp);
    const uintptr_t base = g_base.load(std::memory_order_relaxed);
    const uintptr_t off = ret && *ret > base ? *ret - base : 0;
    log::info("FrameProbe [{}]: slot 96 gimmick 0x{:08X} event {} {} (controller 0x{:08X}), called from +0x{:X}",
              g_guest.load() ? "guest" : "host", key, static_cast<uint16_t>(ctx.r8 & 0xFFFF),
              queued == 0 ? "run now" : queued == 1 ? "QUEUED in the ring" : "context unread", ctl, off);
}

// The server thread, after the worker of each 2481. Reads only.
void spawn_check_mid(safetyhook::Context& ctx) {
    const uintptr_t rbp = ctx.rbp, requester = ctx.rbx;
    const uint32_t err = game::fast<uint32_t>(rbp + kSpawn_Err).value_or(0xFFFFFFFFu);
    uintptr_t host = 0, user2 = 0;
    int origin = 2;
    // cs153q: rbx was never a session's user object ("neither user" for all). The Nak names the requester's
    // CHARACTER key, so rbx is likely its character actor: [rbx+0x60] compared with user 2's character key.
    const uint32_t req_key = requester ? game::fast<uint32_t>(requester + kActor_Key).value_or(0) : 0;
    const uint32_t user2_char = server_user2_player_key();
    if (requester && server_user2(user2) && user2 == requester) {
        origin = 1;
    } else if (requester && server_host_user(host) && host == requester) {
        origin = 0;
    } else if (req_key && user2_char && req_key == user2_char) {
        origin = 1;
    } else if ((req_key & 0xFFF00000u) == 0xA0100000u) {
        origin = 0;  // another player character: the host's
    }
    const bool refused = err != 0;
    g_spawn[origin][refused ? 1 : 0].fetch_add(1, std::memory_order_relaxed);
    size_t which = kSpawnErrN;
    const uintptr_t base = g_base.load(std::memory_order_relaxed);
    if (refused) {
        for (size_t i = 0; i < kSpawnErrN; ++i) {
            const auto v = game::fast<uint32_t>(base + kSpawnErrs[i].rva);
            if (v && *v == err) {
                which = i;
                break;
            }
        }
        g_spawn_err[origin][which].fetch_add(1, std::memory_order_relaxed);
    }
    const int budget = refused ? kMaxSpawnRefusedLines : kMaxSpawnAcceptedLines;
    if (g_spawn_lines[origin][refused ? 1 : 0].fetch_add(1, std::memory_order_relaxed) >= budget) return;
    const uint32_t level = game::fast<uint32_t>(rbp + kSpawn_Level).value_or(0);
    const uintptr_t ids = game::fast<uintptr_t>(rbp + kSpawn_Ids).value_or(0);
    const uint32_t count = game::fast<uint32_t>(rbp + kSpawn_Count).value_or(0);  // a dword (+0x2DE8195)
    uint8_t id[16] = {};
    std::string first = "unread";
    if (ids && count && game::safe_read(ids, id, sizeof id)) {
        first.clear();
        for (uint8_t b : id) first += std::format("{:02X}", b);
    }
    const uintptr_t vt = requester ? game::fast<uintptr_t>(requester).value_or(0) : 0;
    log::info("FrameProbe server: on-demand gimmick spawn 2481 from {} (requester +0x60 = 0x{:08X}, its vtable +0x{:X}): {} "
              "(error 0x{:X}{}{}), scene level 0x{:08X}, {} id(s), first {}",
              kOrigin[origin], req_key, vt > base ? vt - base : 0, refused ? "REFUSED" : "accepted", err,
              refused ? ", " : "", refused ? (which < kSpawnErrN ? kSpawnErrs[which].name : "not one of the six") : "",
              level, count, first);
}

std::string spawn_summary() {
    if (!g_spawn_on.load()) return {};
    std::string s = " | spawn 2481 (accepted/refused):";
    for (int o = 0; o < 3; ++o) {
        const uint64_t a = g_spawn[o][0].load(), r = g_spawn[o][1].load();
        if (!a && !r && o == 2) continue;
        s += std::format(" {} {}/{}", kOrigin[o], a, r);
        std::string why;
        for (size_t i = 0; i <= kSpawnErrN; ++i) {
            if (const uint64_t n = g_spawn_err[o][i].load())
                why += std::format("{}{} {}", why.empty() ? "" : ", ", i < kSpawnErrN ? kSpawnErrs[i].name : "other", n);
        }
        if (!why.empty()) s += " (" + why + ")";
        if (o < 2) s += ";";
    }
    return s;
}

DWORD WINAPI worker(void*) {
    for (;;) {
        Sleep(30000);
        std::vector<std::pair<uint32_t, uint32_t>> top;  // (refused or calls, slot index)
        size_t keys = 0;
        for (size_t i = 0; i < kSlots; ++i) {
            if (!g_tab[i].key.load(std::memory_order_relaxed)) continue;
            ++keys;
            const uint32_t r = g_tab[i].refused.load(std::memory_order_relaxed);
            const uint32_t c = g_tab[i].calls.load(std::memory_order_relaxed);
            top.emplace_back(r ? r : c, static_cast<uint32_t>(i));
        }
        std::sort(top.begin(), top.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        std::string list;
        for (size_t n = 0; n < top.size() && n < 8; ++n) {
            const Slot& s = g_tab[top[n].second];
            list += std::format("{}0x{:08X} {}/{} (ctl 0x{:08X})", list.empty() ? "" : ", ", s.key.load(),
                                s.refused.load(), s.calls.load(), s.ctl.load());
        }
        std::string srv;
        if (g_server_on.load()) {
            srv = std::format(" | server receive: summon 3010 host's client {} user 2 {}, do step 2526 host's client {} "
                              "user 2 {}, trigger enter 2960 host's client {} user 2 {}",
                              g_srv[0][0].load(), g_srv[0][1].load(), g_srv[1][0].load(), g_srv[1][1].load(),
                              g_srv[2][0].load(), g_srv[2][1].load());
            srv += spawn_summary();
        }
        log::info("FrameProbe summary [{}]: frame-event runs {} (would stop {}) on {} gimmicks | unread {} table full {} "
                  "| most (stopped/runs): {} | slot 96 calls {} (queued {}){}",
                  g_guest.load() ? "guest" : "host", g_calls.load(), g_refused.load(), keys, g_unread.load(),
                  g_full.load(), list.empty() ? "none" : list, g_slot96_calls.load(), g_slot96_queued.load(), srv);
    }
}

}  // namespace

void frame_probe_start(uint32_t on, bool guest) {
    if (!on) return;
    if (g_on.exchange(true)) return;
    g_guest.store(guest);
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    g_base.store(base);
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    std::vector<gad::Section> secs;
    if (base != g2976::kImageBase || !game::safe_read(base, &dos, sizeof dos) ||
        !game::safe_read(base + dos.e_lfanew, &nt, sizeof nt) || nt.FileHeader.TimeDateStamp != g2976::kPeTimestamp ||
        !p8_exe_sections(base, secs)) {
        log::error("FrameProbe: not game 1.0.0.3732 (or its sections unreadable); frame_probe stays off");
        return;
    }
    if (!p8_install_mid(base, secs, kRunner, 5, kRunnerHead, &runner_mid, g_mid, "FrameProbe",
                        "the client's gimmick frame-event runner 0xA4AF50 (entry)")) {
        return;
    }
    // Slot 96's entry (both games; a failure leaves the rest on).
    p8_install_mid(base, secs, kSlot96, 5, kSlot96Head, &slot96_mid, g_slot96_mid, "FrameProbe",
                   "ClientGimmickActorComponent slot 96 0xA54060 (entry)");
    if (!guest) {
        g_server_on.store(true);
        // The server's on-demand gimmick spawn check (log only; the host's game runs the server).
        // 7: the whole cmp (safetyhook relocates whole instructions; cs153p refused a 5).
        if (p8_install_mid(base, secs, kSpawnCheck, 7, kSpawnCheckHead, &spawn_check_mid, g_spawn_mid, "FrameProbe",
                           "the server's on-demand gimmick spawn check (2481 handler +0x2DE82CC)")) {
            g_spawn_on.store(true);
        }
    }
    if (HANDLE h = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr)) CloseHandle(h);
    log::info("FrameProbe ON ({}, frame_probe=1, log only): every run of 0xA4AF50 (a gimmick's frame events on this "
              "game) counted per gimmick, with whether its controller check would stop it{}; a summary every 30 s",
              guest ? "guest" : "host",
              guest ? "" : g_spawn_on.load() ? "; at the server's receive every summon 3010, do step 2526 and trigger "
                                               "enter 2960 by origin, and each on-demand gimmick spawn 2481's answer"
                                             : "; at the server's receive every summon 3010, do step 2526 and trigger "
                                               "enter 2960 by origin (the spawn check is NOT hooked)");
}

void frame_probe_server_ingress(uint16_t op, uintptr_t packet, uint16_t size, bool from_user2) noexcept {
    if (!g_server_on.load(std::memory_order_relaxed) || (op != kOpSummon && op != kOpDoStep && op != kOpTriggerEnter))
        return;
    const int which = op == kOpSummon ? 0 : op == kOpDoStep ? 1 : 2;
    g_srv[which][from_user2 ? 1 : 0].fetch_add(1, std::memory_order_relaxed);
    if (which == 2) {  // counted; the first ones of each sender named
        if (g_srv_lines[2][from_user2 ? 1 : 0].fetch_add(1, std::memory_order_relaxed) < 16) {
            // 3850 capture (cs136b, 1 Dec): u32 actor | u32 trigger | u8 1 enter / 0 leave (14 bytes with the header).
            uint8_t b[9] = {};
            if (packet && size >= kHeader + 9 && game::safe_read(packet + kHeader, b, sizeof b)) {
                uint32_t actor = 0, trig = 0;
                std::memcpy(&actor, b, 4);
                std::memcpy(&trig, b + 4, 4);
                log::info("FrameProbe server: trigger {} 2960 from {}: actor 0x{:08X} trigger 0x{:08X} ({} bytes)",
                          b[8] == 1 ? "enter" : b[8] == 0 ? "leave" : "enter/leave?", from_user2 ? "user 2" : "the host's client",
                          actor, trig, size);
            } else {
                log::info("FrameProbe server: trigger enter 2960 from {} ({} bytes)", from_user2 ? "user 2" : "the host's client",
                          size);
            }
        }
        return;
    }
    // A budget per kind and sender (2026-12-03 review: the host's own summons used to spend it all before the joined
    // player's cast).
    if (g_srv_lines[which][from_user2 ? 1 : 0].fetch_add(1, std::memory_order_relaxed) >= kMaxSrvLines) return;
    uint32_t key = 0;
    if (packet && size >= kHeader + 4) {
        if (const auto k = game::fast<uint32_t>(packet + kHeader)) key = *k;
    }
    // The summon's place (2026-12-03, cs153h: the joined player's aim never reached a fish; the next test aims at it):
    // the summon's payload (3010 on 3850; 2594 in the notes' older build) is u32 gimmick key | u16 event index | u32 | u16 | float3 (notes_gimmick_handoff.md 3.3).
    std::string at;
    if (which == 0 && packet && size >= kHeader + 24) {
        float f[3] = {};
        if (game::safe_read(packet + kHeader + 12, f, sizeof f)) at = std::format(" at ({:.1f}, {:.1f}, {:.1f})", f[0], f[1], f[2]);
    }
    log::info("FrameProbe server: {} from {} for actor 0x{:08X} ({} bytes){}", which == 0 ? "summon 3010" : "do step 2526",
              from_user2 ? "user 2" : "the host's client", key, size, at);
}

}  // namespace cdmp::session2
