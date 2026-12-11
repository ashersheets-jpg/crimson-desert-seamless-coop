# mesh_job_sync (2026-12-01): the game's mesh update lists are double buffers swapped by 0x42C0D90 (pending 0x73A31F0 /
# 0x73A3200 <-> processing 0x73A3210 / 0x73A3220), which also releases every entry of the buffer it hands back (each
# slot set to null), zeroes its counts and submits a job (vtable 0x632E400, run = slot 2 = 0x42C10C0) that walks the
# processing buffers on a worker thread. Nothing in the swap waits for the previous job: a swap while that job still
# walks gives it nulls (the empty entries the guard skips) and, once producers refill and grow the buffer, freed memory
# (farfight2's write through 0x40911112 in the job's sort 0x35BA800). cs140-cs147: every feature switched off in turn
# left it; it comes with the bursts after the host's far teleports on the joined player's game.
P = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/upstream/cdmp-native/src/mod/'


def patch(rel, pairs):
    p = P + rel
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    for a, b in pairs:
        a2, b2 = a.replace('\n', nl), b.replace('\n', nl)
        assert s.count(a2) == 1, (rel, a[:90], s.count(a2))
        s = s.replace(a2, b2)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched', repr(nl))


patch('config.h', [(
    '''    std::string s2_guest_seq_route_off;''',
    '''    std::string s2_guest_seq_route_off;
    // 2026-12-01: the game's mesh update job and its buffer swap (guest_s3.cpp): 0 | probe (count overlaps) | 1 (the swap
    // waits up to 50 ms for the previous job). Both roles.
    std::string s2_mesh_job_sync = "1";''')])

patch('config.cpp', [(
    '''    c.s2_guest_seq_route_off = narrow(read_string(ini_path, L"session2", L"guest_seq_route_off", ""));''',
    '''    c.s2_guest_seq_route_off = narrow(read_string(ini_path, L"session2", L"guest_seq_route_off", ""));
    c.s2_mesh_job_sync = narrow(read_string(ini_path, L"session2", L"mesh_job_sync", "1"));''')])

patch('session2/guest_s3.cpp', [
    ('''#include "mod/game/fault_line.h"''', '''#include "mod/config.h"
#include "mod/game/fault_line.h"'''),
    # constants after kMeshNull
    ('''constexpr Site kMeshNull{0x3E74E73, kMeshNullBytes, 7, "0x3E74E73 (the mesh update job's object read)"};
''', '''constexpr Site kMeshNull{0x3E74E73, kMeshNullBytes, 7, "0x3E74E73 (the mesh update job's object read)"};
// mesh_job_sync (2026-12-01, cs140-cs147 + the job's code): 0x42C0D90 swaps the job's double buffers (pending 0x73A31F0
// / 0x73A3200 <-> processing 0x73A3210 / 0x73A3220), releases every entry of the buffer it hands back (the slot set to
// null), zeroes its counts and submits a job (vtable 0x632E400, run = slot 2 = 0x42C10C0, priority 0x16 through
// 0x16B8830) that walks the processing buffers on a worker. Nothing waits for the previous job before the next swap: a
// swap while it still walks gives it nulls (kMeshNull's empty entries) and, once producers refill and grow the buffer,
// freed memory (pp76-farfight2: a write through 0x40911112 in its sort 0x35BA800). It came with the bursts after the
// host's far teleports on the joined player's game, whatever feature was off. Inline hooks on both functions' entries
// count jobs submitted and finished; the swap waits (at most 50 ms, then goes on and resynchronises) while a job runs.
constexpr uintptr_t kMeshJobRun = 0x42C10C0, kMeshSwap = 0x42C0D90, kMeshJobVtable = 0x632E400;
constexpr uint8_t kMeshJobRunBytes[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74,
                                        0x24, 0x18, 0x57};
constexpr uint8_t kMeshSwapBytes[] = {0x40, 0x53, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xF9};
constexpr uint64_t kMeshWaitMaxUs = 50000;
'''),
    # state after the mesh null counters
    ('''std::atomic<uint64_t> c_mesh_null{0};
std::atomic<bool> g_mesh_null_on{false};
''', '''std::atomic<uint64_t> c_mesh_null{0};
std::atomic<bool> g_mesh_null_on{false};
SafetyHookInline g_h_mesh_job, g_h_mesh_swap;
std::atomic<int> g_mesh_sync{0};  // 0 off, 1 probe, 2 wait
std::atomic<bool> g_mesh_sync_on{false};
std::atomic<uint64_t> c_mesh_submitted{0}, c_mesh_done{0}, c_mesh_swaps{0}, c_mesh_overlap{0}, c_mesh_waited{0},
    c_mesh_wait_max_us{0}, c_mesh_timeouts{0};
'''),
    # detours + arming, after mesh_null_text()
    ('''std::string mesh_null_text() {''', '''// The job's run (a worker): one more finished.
uintptr_t __fastcall mesh_job_detour(uintptr_t self) noexcept {
    const uintptr_t r = g_h_mesh_job.unsafe_call<uintptr_t>(self);
    c_mesh_done.fetch_add(1, std::memory_order_acq_rel);
    return r;
}

// The swap (the game's frame): while a submitted job has not finished, count it and (mode 1) wait for it.
uintptr_t __fastcall mesh_swap_detour(uintptr_t self) noexcept {
    const uint64_t sub = c_mesh_submitted.load(std::memory_order_acquire);
    if (c_mesh_done.load(std::memory_order_acquire) < sub) {
        c_mesh_overlap.fetch_add(1, std::memory_order_relaxed);
        if (g_mesh_sync.load(std::memory_order_relaxed) == 2) {
            LARGE_INTEGER f{}, t0{}, t{};
            QueryPerformanceFrequency(&f);
            QueryPerformanceCounter(&t0);
            uint64_t us = 0;
            for (unsigned spin = 0;; ++spin) {
                if (c_mesh_done.load(std::memory_order_acquire) >= sub) break;
                QueryPerformanceCounter(&t);
                us = f.QuadPart ? static_cast<uint64_t>((t.QuadPart - t0.QuadPart) * 1000000 / f.QuadPart) : kMeshWaitMaxUs;
                if (us >= kMeshWaitMaxUs) {
                    c_mesh_timeouts.fetch_add(1, std::memory_order_relaxed);
                    // a job that was never submitted (or never counted): no later swap waits for it
                    c_mesh_submitted.store(c_mesh_done.load(std::memory_order_acquire), std::memory_order_release);
                    break;
                }
                if (spin < 64) YieldProcessor();
                else SwitchToThread();
            }
            c_mesh_waited.fetch_add(1, std::memory_order_relaxed);
            uint64_t m = c_mesh_wait_max_us.load(std::memory_order_relaxed);
            while (us > m && !c_mesh_wait_max_us.compare_exchange_weak(m, us, std::memory_order_relaxed)) {
            }
        }
    }
    const uintptr_t r = g_h_mesh_swap.unsafe_call<uintptr_t>(self);
    c_mesh_submitted.fetch_add(1, std::memory_order_acq_rel);
    c_mesh_swaps.fetch_add(1, std::memory_order_relaxed);
    return r;
}

// Once per process (guest install thread, host guard thread): both entries' bytes and the job vtable's slot 2 checked.
bool arm_mesh_job_sync() noexcept {
    static std::atomic<bool> armed{false};
    if (armed.load()) return true;
    const std::string& m = loaded_config().s2_mesh_job_sync;
    const int mode = m == "1" ? 2 : m == "probe" ? 1 : 0;
    if (!mode) return false;
    uintptr_t slot2 = 0;
    if (!bytes_match(kMeshJobRun, kMeshJobRunBytes) || !bytes_match(kMeshSwap, kMeshSwapBytes) ||
        !game::safe_read(g_base + kMeshJobVtable + 0x10, &slot2, sizeof slot2) || slot2 != g_base + kMeshJobRun)
        return false;
    if (armed.exchange(true)) return true;
    g_mesh_sync.store(mode);
    auto j = safetyhook::InlineHook::create(reinterpret_cast<void*>(g_base + kMeshJobRun),
                                            reinterpret_cast<void*>(&mesh_job_detour), safetyhook::InlineHook::StartDisabled);
    auto s = safetyhook::InlineHook::create(reinterpret_cast<void*>(g_base + kMeshSwap),
                                            reinterpret_cast<void*>(&mesh_swap_detour), safetyhook::InlineHook::StartDisabled);
    if (!j || !s) {
        armed.store(false);
        return false;
    }
    g_h_mesh_job = std::move(*j);
    g_h_mesh_swap = std::move(*s);
    // the job's counter first: a swap counted before its job's hook could never see that job finish
    if (!g_h_mesh_job.enable()) {
        armed.store(false);
        return false;
    }
    if (!g_h_mesh_swap.enable()) {
        (void)g_h_mesh_job.disable();
        armed.store(false);
        return false;
    }
    return true;
}

std::string mesh_job_text() {
    if (!g_mesh_sync_on.load()) return "OFF (mesh_job_sync=0, or the code is not the expected one)";
    return g_mesh_sync.load() == 2 ? "ON: the buffer swap 0x42C0D90 waits (at most 50 ms) for the job 0x42C10C0 it "
                                     "submitted before"
                                   : "PROBE: overlaps of the buffer swap 0x42C0D90 with a running job 0x42C10C0 counted";
}

std::string mesh_null_text() {'''),
    # guest install
    ('''            g_mesh_null_on = arm_mesh_null_veh();
            log::info("GuestS3 guard (Co-op+, 3850): the mesh update job's object read exe+0x{:X} {}", kMeshNull.rva,
                      mesh_null_text());
''', '''            g_mesh_null_on = arm_mesh_null_veh();
            log::info("GuestS3 guard (Co-op+, 3850): the mesh update job's object read exe+0x{:X} {}", kMeshNull.rva,
                      mesh_null_text());
            g_mesh_sync_on = arm_mesh_job_sync();
            log::info("GuestS3 (Co-op+, 3850) mesh_job_sync: {}", mesh_job_text());
'''),
    # host install
    ('''    g_mesh_null_on = arm_mesh_null_veh();
    log::info("HostMoveGuard (Co-op+, host): the mesh update job's object read exe+0x{:X} {}", kMeshNull.rva,
              mesh_null_text());
    return 0;''', '''    g_mesh_null_on = arm_mesh_null_veh();
    log::info("HostMoveGuard (Co-op+, host): the mesh update job's object read exe+0x{:X} {}", kMeshNull.rva,
              mesh_null_text());
    g_mesh_sync_on = arm_mesh_job_sync();
    log::info("HostMoveGuard (Co-op+, host) mesh_job_sync: {}", mesh_job_text());
    return 0;'''),
    # tick line
    ('''    static uint64_t s_mesh_logged = 0;''', '''    static uint64_t s_mesh_logged = 0, s_overlap_logged = 0;
    if (const uint64_t ov = c_mesh_overlap.load(std::memory_order_relaxed); ov != s_overlap_logged) {
        log::info("GuestS3 mesh_job_sync: {} swaps, {} with the previous job still running ({} waited, longest {} us, "
                  "timed out {})", c_mesh_swaps.load(), ov, c_mesh_waited.load(), c_mesh_wait_max_us.load(),
                  c_mesh_timeouts.load());
        s_overlap_logged = ov;
    }'''),
    # describe
    ('''"null skips {} | mesh list null skips {}",''', '''"null skips {} | mesh list null skips {} | mesh job swaps {} overlaps {} waited {} max {} us timeouts {}",'''),
    ('''                       c_comp_null.load(), c_mesh_null.load());''', '''                       c_comp_null.load(), c_mesh_null.load(), c_mesh_swaps.load(), c_mesh_overlap.load(),
                       c_mesh_waited.load(), c_mesh_wait_max_us.load(), c_mesh_timeouts.load());'''),
])
