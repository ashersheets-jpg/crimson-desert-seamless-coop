# MerchantUnhide: the game's hide setter runs on the game's frame thread (the field-tick hook), not on the module's worker.
# 2026-12-01: cs140a-c bisect of the joined player's crash at exe+0x3E74E73 (3850; 3840 0x3E74F73), a null entry in the
# game's StaticMesh update list, 0.3-0.5 s after each setter call the worker made.
import sys
P = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/upstream/cdmp-native/src/mod/session2/merchant_unhide.cpp'
s = open(P, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'


def rep(a, b, cnt=1):
    global s
    a2, b2 = a.replace('\n', nl), b.replace('\n', nl)
    assert s.count(a2) == cnt, (a[:80], s.count(a2))
    s = s.replace(a2, b2)


# 1. the mailbox and the game-thread side, before on_tick_mgr
rep("""SafetyHookMid g_tick_hook;
std::atomic<uintptr_t> g_tick_field{0};""",
"""SafetyHookMid g_tick_hook;
// 2026-12-01 (the joined player's crash at exe+0x3E74E73 since 3840: a null entry in the game's StaticMesh update list,
// 0.3-0.5 s after each setter call; cs140a route off: no crash, cs140c merchant_unhide=0: no crash): the setter queues
// the NPC's meshes on a list the game's frame swaps without a lock, so it must run on the game's frame thread. The
// worker no longer calls it: it posts one request here and waits; the field-tick hook below (the client's frame, many
// calls a frame) claims it, checks that the key still names an actor with that component, and calls the setter there.
// States: 0 idle, 1 asked, 5 claimed by the frame, 2 done, 3 refused (the actor or its component changed), 4 faulted.
std::atomic<int> g_req{0};
std::atomic<uint32_t> g_req_key{0};
std::atomic<uintptr_t> g_req_info{0};
std::atomic<uint64_t> c_req_frame{0}, c_req_timeout{0}, c_req_refused{0};
SetterFn g_setter_frame = nullptr;  // = g_setter, read by the frame thread only after start
bool setter_guarded(uintptr_t info) noexcept {
    __try {
        g_setter_frame(info, mul::kHideBit, 0, 0.5f, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void run_request_on_frame() noexcept {
    int expect = 1;
    if (!g_req.compare_exchange_strong(expect, 5, std::memory_order_acq_rel)) return;
    const uint32_t key = g_req_key.load(std::memory_order_relaxed);
    const uintptr_t info = g_req_info.load(std::memory_order_relaxed);
    int r = 3;
    if (g_setter_frame) {
        if (const auto a = game::find_actor_fast(key); a && *a) {
            uintptr_t comps = 0, now_info = 0;
            if (game::fast_read(*a + 0x68, &comps, 8) && comps && game::fast_read(comps + 0x20, &now_info, 8) &&
                now_info == info)
                r = setter_guarded(info) ? 2 : 4;
        }
    }
    if (r == 2) c_req_frame.fetch_add(1, std::memory_order_relaxed);
    if (r == 3) c_req_refused.fetch_add(1, std::memory_order_relaxed);
    g_req.store(r, std::memory_order_release);
}
std::atomic<uintptr_t> g_tick_field{0};""")

# 2. the hook runs the request
rep("""        g_tick_owner.store(owner, std::memory_order_relaxed);
        g_tick_field.store(ctx.rcx, std::memory_order_relaxed);
    }
}""",
"""        g_tick_owner.store(owner, std::memory_order_relaxed);
        g_tick_field.store(ctx.rcx, std::memory_order_relaxed);
    }
    if (g_req.load(std::memory_order_relaxed) == 1) run_request_on_frame();
}""")

# 3. the worker side
rep("""// The call, SEH-guarded: the game's own setter on its own component (it takes the owner's lock itself).
bool call_setter(uintptr_t info) {
    __try {
        g_setter(info, mul::kHideBit, 0, 0.5f, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}""",
"""// The call: the game's own setter on its own component, run by the frame (above); this thread waits up to 2 s. Without
// the field-tick hook nothing is called (never from this thread since 2026-12-01).
bool call_setter(uintptr_t info, uint32_t key) {
    if (!g_tick_hook || !g_setter_frame) return false;
    g_req_key.store(key, std::memory_order_relaxed);
    g_req_info.store(info, std::memory_order_relaxed);
    g_req.store(1, std::memory_order_release);
    for (int i = 0; i < 800; ++i) {  // 4 s at most: 2 s for the frame to claim it, then its call
        const int st = g_req.load(std::memory_order_acquire);
        if (st == 2 || st == 3 || st == 4) {
            g_req.store(0, std::memory_order_release);
            return st == 2;
        }
        if (i == 400) {  // not claimed in 2 s: withdrawn (a claimed one is waited for)
            int expect = 1;
            if (g_req.compare_exchange_strong(expect, 0, std::memory_order_acq_rel)) {
                c_req_timeout.fetch_add(1, std::memory_order_relaxed);
                return false;
            }
        }
        Sleep(5);
    }
    c_req_timeout.fetch_add(1, std::memory_order_relaxed);
    return false;  // claimed and not finished in 4 s (never seen): the slot stays busy, later calls time out
}""")

# 4. the three call sites name the key
rep("""            if (!mul::should_unhide(hide, b.at_ms, now)) continue;
            const bool ok = call_setter(info);""",
"""            if (!mul::should_unhide(hide, b.at_ms, now)) continue;
            const bool ok = call_setter(info, b.key);""")
rep("""                if (!(hide & mul::kHideBit)) continue;  // already shown here
                const bool ok = call_setter(info);""",
"""                if (!(hide & mul::kHideBit)) continue;  // already shown here
                const bool ok = call_setter(info, k);""")
rep("""                // the hide mirror: visible on the host, still hidden here: cleared as the NPC's AI does solo
                const bool ok = call_setter(info);""",
"""                // the hide mirror: visible on the host, still hidden here: cleared as the NPC's AI does solo
                const bool ok = call_setter(info, b.key);""")
assert 'call_setter(info)' not in s

# 5. start: the frame's copy of the setter, and the line says where the call runs
rep("""    g_setter = reinterpret_cast<SetterFn>(g_base + kSetter);""",
"""    g_setter = reinterpret_cast<SetterFn>(g_base + kSetter);
    g_setter_frame = g_setter;""")
rep("""    log::info("MerchantUnhide ON (merchant_unhide=1, {}): NPCs bound to the {} shop scenes keeping hide bit 0x200 for "
              "{} ms are unhidden with the game's setter 0x{:X}{}",
              guest ? "guest" : "host", mul::kShopScenes.size() + mul::kUnhideOnlyScenes.size(), mul::kStuckMs, kSetter,
              guest ? " (bindings from guest_seq_route's 2380 point)" : " (own hook of the 2380 point 0xDC689E)");""",
"""    log::info("MerchantUnhide ON (merchant_unhide=1, {}): NPCs bound to the {} shop scenes keeping hide bit 0x200 for "
              "{} ms are unhidden with the game's setter 0x{:X}{}, called on the game's frame thread ({})",
              guest ? "guest" : "host", mul::kShopScenes.size() + mul::kUnhideOnlyScenes.size(), mul::kStuckMs, kSetter,
              guest ? " (bindings from guest_seq_route's 2380 point)" : " (own hook of the 2380 point 0xDC689E)",
              g_tick_hook ? "the field-tick hook 0xB28AF0" : "NOT available: nothing is unhidden");""")
open(P, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('merchant_unhide.cpp patched', repr(nl))
