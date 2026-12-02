// Co-op+ 2026-11-16 (build 1.0.0.3663): knowledge_grant.h.
#include "mod/session2/knowledge_grant.h"

#include <windows.h>
#include <intrin.h>

#include <atomic>
#include <cstring>
#include <format>

#include <safetyhook.hpp>

#include "mod/game/game_fault.h"
#include "mod/game/safe_memory.h"
#include "mod/log.h"
#include "mod/session2/server.h"
#include "mod/session2/user2_stages.h"

namespace cdmp::session2 {
namespace {

// 3663 (the 3576 decomp + byte patterns, checked by their first bytes below):
//   kLearnCore  FUN 0x2E7C210(comp, int* err, const u16* key, u32 level, u8 fromType, i64, u32 a5, i64* a7, u8)
//               (3576 FUN_142e14c20): the learn itself, on the learner actor's server thread.
//   kLearnEntry the thunk 0x2E7E1F0 -> .xtls (3576 0x2E16BC0): int* (comp, int* err, const u16* key, i32 level, u32 a5,
//               u8 fromType, u64 a7); posts TrocTrPushKnowledgeOnceTimer 0x7FB to the comp's actor (0x2BADCF0 calls it
//               (comp, &err, &key, 1, 0, 2, 0)).
//   The knowledge comp: [[character + 0x68] + 0x150]; its +8 is the actor; +0x18 an array of 0x18-byte entries by key,
//   the level at +0 (horse_diag.cpp's user2_knowledge_share read it on the server).
//   SAM::FindActor / the scope release: as user2_stages.cpp (kFindActorFn ...).
constexpr uintptr_t kLearnCore = 0x2FC4340, kLearnEntry = 0x2FC63A0;  // entry: 3840 jmp stub (3732: 0x2E82950)
constexpr uint8_t kLearnCoreHead[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x44, 0x89, 0x4C, 0x24, 0x20};
constexpr uint8_t kLearnEntryHead[] = {0xE9};
constexpr uintptr_t kFindActorFn = 0x2EBAD50, kScopeDtorFn = 0x16E3A50, kLookupSlot = 0x73F11E0, kVtScopeBase = 0x5CD4A00;
constexpr uint8_t kFindActorHead[] = {0x44, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10};
constexpr uint32_t kActorKey = 0x60;
constexpr uint32_t kActorComps = 0x68, kCompsKnowledge = 0x150, kKnowledgeArray = 0x18, kEntrySize = 0x18;

using LearnEntryFn = int*(__fastcall*)(uintptr_t comp, int* err, const uint16_t* key, int32_t level, uint32_t a5,
                                       uint8_t from, uint64_t a7);
using FindActorFn = void*(__fastcall*)(uintptr_t sam, void* scope, uint32_t key);
using ScopeDtorFn = void(__fastcall*)(void* scope);
struct alignas(16) ActorScope {
    uintptr_t q[4];
};

uintptr_t g_base = 0;
SafetyHookInline g_hook;
std::atomic<uint64_t> c_learns{0}, c_players{0}, c_granted{0}, c_had{0}, c_no_other{0}, c_faults{0}, c_from[8]{};
std::atomic<int> g_lines{0};

bool head_is(uintptr_t rva, const uint8_t* bytes, size_t n) {
    uint8_t b[16] = {};
    return n <= sizeof b && game::safe_read(g_base + rva, b, n) && std::memcmp(b, bytes, n) == 0;
}
bool server_thread() {
    __try {
        const auto tls = reinterpret_cast<uintptr_t*>(__readgsqword(0x58));
        return tls && tls[0] && *reinterpret_cast<const uint8_t*>(tls[0] + 0x1FB) != 0  /* 3840 (3732: 0x1EB) */;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
int32_t level_of(uintptr_t comp, uint16_t key) {
    uintptr_t arr = 0;
    int32_t lvl = -1;
    if (!comp || !game::safe_read(comp + kKnowledgeArray, &arr, 8) || !arr) return -1;
    if (!game::safe_read(arr + static_cast<uintptr_t>(kEntrySize) * key, &lvl, 4)) return -1;
    return lvl;
}
uint32_t comp_actor_key(uintptr_t comp) {
    uintptr_t actor = 0;
    uint32_t k = 0;
    if (!game::safe_read(comp + 8, &actor, 8) || !actor || !game::safe_read(actor + kActorKey, &k, 4)) return 0;
    return k;
}
int grant_fault(EXCEPTION_POINTERS* ep) noexcept {
    c_faults.fetch_add(1, std::memory_order_relaxed);
    return game::game_fault_continue(ep, "KnowledgeGrant", "SAM::FindActor / the learn entry for the other player");
}
// The other player's server character: its knowledge comp, its level of `key`, and (when lower than `level`) the learn.
// 0 granted, 1 it had it already, 2 not found, 3 a fault.
int grant_other(uint32_t other, uint16_t key, int32_t level, uint32_t a5, uint8_t from, int32_t* had, int* err_out) {
    const uintptr_t lookup = [] {
        uintptr_t v = 0;
        game::safe_read(g_base + kLookupSlot, &v, 8);
        return v;
    }();
    uintptr_t sam = 0;
    if (!lookup || !game::safe_read(lookup, &sam, 8) || !sam) return 2;
    ActorScope sc{};
    int r = 2;
    __try {
        reinterpret_cast<FindActorFn>(g_base + kFindActorFn)(sam, &sc, other);
        const uintptr_t actor = sc.q[1];
        if ((sc.q[2] & 0xFF) && actor) {
            uint32_t k = 0;
            uintptr_t comps = 0, comp = 0;
            if (game::safe_read(actor + kActorKey, &k, 4) && k == other && game::safe_read(actor + kActorComps, &comps, 8) &&
                comps && game::safe_read(comps + kCompsKnowledge, &comp, 8) && comp) {
                *had = level_of(comp, key);
                if (*had >= level) {
                    r = 1;
                } else {
                    int err = 0;
                    const uint16_t k16 = key;
                    reinterpret_cast<LearnEntryFn>(g_base + kLearnEntry)(comp, &err, &k16, level, a5, from, 0);
                    *err_out = err;
                    r = 0;
                }
            }
        }
        sc.q[0] = g_base + kVtScopeBase;
        reinterpret_cast<ScopeDtorFn>(g_base + kScopeDtorFn)(&sc);
    } __except (grant_fault(GetExceptionInformation())) {
        r = 3;
    }
    return r;
}

// TEST (knowledge_grant_test, knowledge_grant.h). Keys the game's own conditions ask at level 1 (tcB66, 2026-11-08).
constexpr uint16_t kTestFirst = 0x0F9A, kTestLast = 0x0FD2;
// After the harness's start-up (the rewards list ~2.6 min after the join, cs152a), so the "Knowledge Acquired" toasts
// come while both screens are free.
constexpr uint64_t kTestDelayMs = 200000;
std::atomic<uint32_t> g_test{0};
std::atomic<bool> g_test_done{false};
uint64_t g_test_u2_since = 0;  // ServerRunThread only
uint32_t g_test_u2_key = 0;

// The levels of every test key (kTestFirst..kTestLast) on the character `who`, into `levels`: false = not found / fault.
bool test_levels(uintptr_t sam, uint32_t who, int32_t* levels) {
    ActorScope sc{};
    bool ok = false;
    __try {
        reinterpret_cast<FindActorFn>(g_base + kFindActorFn)(sam, &sc, who);
        const uintptr_t actor = sc.q[1];
        uint32_t k = 0;
        uintptr_t comps = 0, comp = 0;
        if ((sc.q[2] & 0xFF) && actor && game::safe_read(actor + kActorKey, &k, 4) && k == who &&
            game::safe_read(actor + kActorComps, &comps, 8) && comps && game::safe_read(comps + kCompsKnowledge, &comp, 8) &&
            comp) {
            for (uint32_t i = kTestFirst; i <= kTestLast; ++i) levels[i - kTestFirst] = level_of(comp, static_cast<uint16_t>(i));
            ok = true;
        }
        sc.q[0] = g_base + kVtScopeBase;
        reinterpret_cast<ScopeDtorFn>(g_base + kScopeDtorFn)(&sc);
    } __except (grant_fault(GetExceptionInformation())) {
        ok = false;
    }
    return ok;
}

// The host's character learns `key` at level 1 through the learn entry: 0 posted, 2 not found, 3 a fault.
int test_learn_host(uintptr_t sam, uint32_t host, uint16_t key, int32_t* had, int* err_out) {
    ActorScope sc{};
    int r = 2;
    __try {
        reinterpret_cast<FindActorFn>(g_base + kFindActorFn)(sam, &sc, host);
        const uintptr_t actor = sc.q[1];
        uint32_t k = 0;
        uintptr_t comps = 0, comp = 0;
        if ((sc.q[2] & 0xFF) && actor && game::safe_read(actor + kActorKey, &k, 4) && k == host &&
            game::safe_read(actor + kActorComps, &comps, 8) && comps && game::safe_read(comps + kCompsKnowledge, &comp, 8) &&
            comp) {
            *had = level_of(comp, key);
            int err = 0;
            const uint16_t k16 = key;
            // As 0x2BADCF0 (3576) calls it: (comp, &err, &key, 1, 0, 2, 0).
            reinterpret_cast<LearnEntryFn>(g_base + kLearnEntry)(comp, &err, &k16, 1, 0, 2, 0);
            *err_out = err;
            r = 0;
        }
        sc.q[0] = g_base + kVtScopeBase;
        reinterpret_cast<ScopeDtorFn>(g_base + kScopeDtorFn)(&sc);
    } __except (grant_fault(GetExceptionInformation())) {
        r = 3;
    }
    return r;
}

void test_run(uint32_t host, uint32_t u2) {
    const uintptr_t lookup = [] {
        uintptr_t v = 0;
        game::safe_read(g_base + kLookupSlot, &v, 8);
        return v;
    }();
    uintptr_t sam = 0;
    if (!lookup || !game::safe_read(lookup, &sam, 8) || !sam) {
        log::warn("KnowledgeGrant TEST: no actor manager to look the characters up in: nothing learned");
        return;
    }
    constexpr uint32_t kN = kTestLast - kTestFirst + 1;
    int32_t lh[kN] = {}, lu[kN] = {};
    const bool rh = test_levels(sam, host, lh), ru = test_levels(sam, u2, lu);
    uint32_t key = g_test.load();
    if (key == 1) {
        key = 0;
        for (uint32_t i = 0; i < kN && !key; ++i)
            if (rh && ru && lh[i] == 0 && lu[i] == 0) key = kTestFirst + i;
    }
    int known_h = 0, known_u = 0;
    for (uint32_t i = 0; i < kN; ++i) {
        known_h += lh[i] > 0;
        known_u += lu[i] > 0;
    }
    if (!key || key > 0xFFFE) {
        log::warn("KnowledgeGrant TEST: no key to learn (host 0x{:08X} read {}, {} of {} test keys known; user 2 0x{:08X} read {}, {} "
                  "known): nothing learned", host, rh ? "yes" : "NO", known_h, kN, u2, ru ? "yes" : "NO", known_u);
        return;
    }
    int32_t had = -1;
    int err = -1;
    const int r = test_learn_host(sam, host, static_cast<uint16_t>(key), &had, &err);
    log::warn("KnowledgeGrant TEST: the host 0x{:08X} learns 0x{:04X} level 1 through the game's learn entry (its level {}; "
              "user 2 0x{:08X}: {} of the {} test keys known, the host {}): {}{}", host, key, had, u2, known_u, kN, known_h,
              r == 0 ? "POSTED" : r == 2 ? "the host's character not found" : "FAULT",
              r == 0 ? std::format(", err {} (the learn and the share follow on the actor's server thread)", err)
                     : std::string());
}

int* __fastcall learn_detour(uintptr_t comp, int* err, const uint16_t* key, uint32_t level, uint8_t from, int64_t p6,
                             uint32_t a5, int64_t* a7, uint8_t p9) {
    uint16_t k = 0xFFFF;
    if (key) game::safe_read(reinterpret_cast<uintptr_t>(key), &k, 2);
    const int32_t before = k != 0xFFFF ? level_of(comp, k) : -1;
    int* const out = g_hook.unsafe_call<int*>(comp, err, key, level, from, p6, a5, a7, p9);
    c_learns.fetch_add(1, std::memory_order_relaxed);
    if (k == 0xFFFF || !server_thread()) return out;
    const uint32_t me = comp_actor_key(comp);
    if ((me >> 28) != 0xA) return out;
    const uint32_t host = user2_stages_host_key(), u2 = server_user2_player_key();
    if (!host || !u2 || (me != host && me != u2)) return out;
    c_players.fetch_add(1, std::memory_order_relaxed);
    c_from[from & 7].fetch_add(1, std::memory_order_relaxed);
    const int32_t after = level_of(comp, k);
    const int32_t lvl = after > 0 ? after : static_cast<int32_t>(level);
    if (after <= before && after < static_cast<int32_t>(level)) {
        // Not learned (refused, or already known at that level): nothing to share.
        if (g_lines.fetch_add(1) < 40)
            log::info("KnowledgeGrant: {} 0x{:08X} learn of 0x{:04X} level {} (from type {}) did not take (level {} -> {}, "
                      "err {})", me == host ? "the host" : "user 2", me, k, level, from, before, after, err ? *err : -1);
        return out;
    }
    const uint32_t other = me == host ? u2 : host;
    int32_t had = -1;
    int gerr = -1;
    const int r = grant_other(other, k, lvl, a5, from, &had, &gerr);
    if (r == 0) c_granted.fetch_add(1, std::memory_order_relaxed);
    if (r == 1) c_had.fetch_add(1, std::memory_order_relaxed);
    if (r == 2) c_no_other.fetch_add(1, std::memory_order_relaxed);
    if (g_lines.fetch_add(1) < 200)
        log::info("KnowledgeGrant: {} 0x{:08X} learned 0x{:04X} level {} (from type {}, level {} -> {}) -> {} 0x{:08X}: {} "
                  "(its level {}{})", me == host ? "the host" : "user 2", me, k, level, from, before, after,
                  me == host ? "user 2" : "the host", other,
                  r == 0 ? "GRANTED" : r == 1 ? "already had it" : r == 2 ? "not found on the server" : "FAULT", had,
                  r == 0 ? std::format(", learn entry err {}", gerr) : std::string());
    return out;
}

}  // namespace

void knowledge_grant_server_tick() noexcept {
    if (!g_test.load(std::memory_order_relaxed) || g_test_done.load(std::memory_order_relaxed) || !g_hook) return;
    if (!server_thread()) return;
    const uint32_t host = user2_stages_host_key(), u2 = server_user2_player_key();
    const uint64_t now = GetTickCount64();
    // From user 2's arrival in the world (its load done, phase Stable), not its login (~90 s earlier in cs152a), so the
    // learn comes after the harness's rewards-list step, while the joined player's screenshots run.
    if (!host || !u2 || !server_user2_in_world()) {
        g_test_u2_since = 0;
        return;
    }
    if (!g_test_u2_since || u2 != g_test_u2_key) {
        g_test_u2_since = now;
        g_test_u2_key = u2;
        log::info("KnowledgeGrant TEST: user 2's character 0x{:08X} is in the world: the host's test learn in {} s", u2,
                  kTestDelayMs / 1000);
        return;
    }
    if (now - g_test_u2_since < kTestDelayMs) return;
    g_test_done.store(true);
    try {
        test_run(host, u2);
    } catch (...) {
        log::warn("KnowledgeGrant TEST: stopped by an error while logging");
    }
}

void knowledge_grant_start(bool on, bool guest, uint32_t test) {
    if (!on || guest || g_hook) return;
    g_test.store(test);
    g_base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const bool core = head_is(kLearnCore, kLearnCoreHead, sizeof kLearnCoreHead);
    const bool entry = head_is(kLearnEntry, kLearnEntryHead, sizeof kLearnEntryHead);
    const bool find = head_is(kFindActorFn, kFindActorHead, sizeof kFindActorHead);
    if (!core || !entry || !find) {
        log::warn("KnowledgeGrant NOT installed (knowledge_grant=1, host): the code is not the expected one (learn 0x{:X} {}, "
                  "entry 0x{:X} {}, FindActor 0x{:X} {}): another game build?", kLearnCore, core ? "ok" : "DIFFERENT",
                  kLearnEntry, entry ? "ok" : "DIFFERENT", kFindActorFn, find ? "ok" : "DIFFERENT");
        return;
    }
    g_hook = safetyhook::create_inline(reinterpret_cast<void*>(g_base + kLearnCore), reinterpret_cast<void*>(&learn_detour));
    log::warn("KnowledgeGrant {} (knowledge_grant=1, host): a knowledge one player's character learns on the server is "
              "learned by the other player's character too (the game's own learn entry; never twice){}",
              g_hook ? "ON" : "NOT installed (the hook failed)",
              test ? std::format("; TEST knowledge_grant_test={}: the host learns {} {} s after user 2 arrives", test,
                                 test == 1 ? std::string("a test key neither has") : std::format("0x{:04X}", test),
                                 kTestDelayMs / 1000)
                   : std::string());
}

std::string knowledge_grant_describe() {
    if (!g_hook) return {};
    return std::format("KnowledgeGrant: learns {} (the players' {}: from types 0-7 {} {} {} {} {} {} {} {}) | granted to the "
                       "other {}, it had them {}, other not found {} | faults {}",
                       c_learns.load(), c_players.load(), c_from[0].load(), c_from[1].load(), c_from[2].load(),
                       c_from[3].load(), c_from[4].load(), c_from[5].load(), c_from[6].load(), c_from[7].load(),
                       c_granted.load(), c_had.load(), c_no_other.load(), c_faults.load());
}

}  // namespace cdmp::session2
