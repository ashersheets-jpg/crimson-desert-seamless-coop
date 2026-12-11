# mesh_list_check (2026-12-01): before each run of the game's mesh update job (0x42C10C0, slot 2 of vtable 0x632E400),
# every entry of its two processing lists (16-byte entries at [0x73A3210] count [0x73A3218], the pointer at +8; pointers
# at [0x73A3220] count [0x73A3228]) is checked: a non-null entry whose header does not read or whose vtable is not inside
# the game's image is set to null, which the game's own code skips (the sort 0x35BA800 and the release test for null;
# the per-object call 0x3E74E50 is kMeshNull's guard). cs148a: the swap 0x42C0D90 never overlaps the job (0 of 3000+),
# so the bad entries are already in the pending list when it is swapped: something puts them there on 3840+ (the job's
# code is 3732's, instruction for instruction); farfight2's crash was one (0x40911112 written through in the sort).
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
    '''    // 2026-12-01: the game's mesh update job and its buffer swap (guest_s3.cpp): 0 | probe (count overlaps) | 1 (the swap
    // waits up to 50 ms for the previous job). Both roles.
    std::string s2_mesh_job_sync = "1";''',
    '''    // 2026-12-01: the game's mesh update job (guest_s3.cpp): 1 = before each run, an entry of its lists that is not
    // null and does not look like an object of the game is set to null (the game skips nulls). Both roles.
    bool s2_mesh_list_check = true;''')])

patch('config.cpp', [(
    '''    c.s2_mesh_job_sync = narrow(read_string(ini_path, L"session2", L"mesh_job_sync", "1"));''',
    '''    c.s2_mesh_list_check = read_uint(ini_path, L"session2", L"mesh_list_check", 1) != 0;''')])

patch('session2/guest_s3.cpp', [
    ('''#include "mod/game/fault_line.h"''', '''#include "mod/config.h"
#include "mod/game/fault_line.h"'''),
    ('''constexpr Site kMeshNull{0x3E74E73, kMeshNullBytes, 7, "0x3E74E73 (the mesh update job's object read)"};
''', '''constexpr Site kMeshNull{0x3E74E73, kMeshNullBytes, 7, "0x3E74E73 (the mesh update job's object read)"};
// mesh_list_check (2026-12-01, cs140-cs148): the job's run 0x42C10C0 (slot 2 of its vtable 0x632E400) walks two
// processing lists that the buffer swap 0x42C0D90 filled from the pending ones: 16-byte entries at [0x73A3210] (count
// [0x73A3218], the node pointer at +8) and node pointers at [0x73A3220] (count [0x73A3228]); each node has its vtable at
// +0 (the release 0x35BA93D calls [[node]]). cs148a (a probe on the swap): 0 of 3000+ swaps overlapped a running job, so
// the bad entries are in the pending list before the swap: something on 3840+ puts them there (the job's code is
// 3732's, instruction for instruction). Before each run every entry is checked; one that is not null and whose node
// does not read, is not 8-aligned or whose vtable is not inside the game's image is set to null, which the game's own
// code skips (the sort 0x35BA800 and its release test for null; the per-object call is kMeshNull's guard).
constexpr uintptr_t kMeshJobRun = 0x42C10C0, kMeshJobVtable = 0x632E400;
constexpr uint8_t kMeshJobRunBytes[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74,
                                        0x24, 0x18, 0x57};
constexpr uintptr_t kMeshList1 = 0x73A3210, kMeshList1Count = 0x73A3218, kMeshList2 = 0x73A3220,
                    kMeshList2Count = 0x73A3228;
constexpr uint32_t kMeshListMax = 1u << 20;
'''),
    ('''std::atomic<uint64_t> c_mesh_null{0};
std::atomic<bool> g_mesh_null_on{false};
''', '''std::atomic<uint64_t> c_mesh_null{0};
std::atomic<bool> g_mesh_null_on{false};
SafetyHookInline g_h_mesh_job;
std::atomic<bool> g_mesh_check_on{false};
uintptr_t g_image_end = 0;
std::atomic<uint64_t> c_mesh_runs{0}, c_mesh_invalid{0}, c_mesh_last_bad{0};
'''),
    ('''std::string mesh_null_text() {''', '''// A guarded write of null into one list slot (the job's own thread, before the job reads it).
bool null_slot(uintptr_t slot) noexcept {
    __try {
        *reinterpret_cast<volatile uintptr_t*>(slot) = 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void check_mesh_slot(uintptr_t slot) noexcept {
    uintptr_t node = 0, vt = 0;
    if (!game::fast_read(slot, &node, sizeof node) || !node) return;
    if ((node & 7) == 0 && game::fast_read(node, &vt, sizeof vt) && vt >= g_base && vt < g_image_end) return;
    if (null_slot(slot)) {
        c_mesh_invalid.fetch_add(1, std::memory_order_relaxed);
        c_mesh_last_bad.store(node, std::memory_order_relaxed);
    }
}

// The job's run (a worker): its two processing lists checked first.
uintptr_t __fastcall mesh_job_detour(uintptr_t self) noexcept {
    c_mesh_runs.fetch_add(1, std::memory_order_relaxed);
    uintptr_t a = 0;
    uint32_t n = 0;
    if (game::fast_read(g_base + kMeshList1, &a, sizeof a) && game::fast_read(g_base + kMeshList1Count, &n, sizeof n) &&
        a && n < kMeshListMax) {
        for (uint32_t i = 0; i < n; ++i) check_mesh_slot(a + static_cast<uintptr_t>(i) * 16 + 8);
    }
    a = 0;
    n = 0;
    if (game::fast_read(g_base + kMeshList2, &a, sizeof a) && game::fast_read(g_base + kMeshList2Count, &n, sizeof n) &&
        a && n < kMeshListMax) {
        for (uint32_t i = 0; i < n; ++i) check_mesh_slot(a + static_cast<uintptr_t>(i) * 8);
    }
    return g_h_mesh_job.unsafe_call<uintptr_t>(self);
}

// Once per process (guest install thread, host guard thread): the entry's bytes and the vtable's slot 2 checked.
bool arm_mesh_list_check() noexcept {
    static std::atomic<bool> armed{false};
    if (armed.load()) return true;
    if (!loaded_config().s2_mesh_list_check) return false;
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    uintptr_t slot2 = 0;
    if (!game::safe_read(g_base, &dos, sizeof dos) || !game::safe_read(g_base + dos.e_lfanew, &nt, sizeof nt) ||
        !bytes_match(kMeshJobRun, kMeshJobRunBytes) ||
        !game::safe_read(g_base + kMeshJobVtable + 0x10, &slot2, sizeof slot2) || slot2 != g_base + kMeshJobRun)
        return false;
    if (armed.exchange(true)) return true;
    g_image_end = g_base + nt.OptionalHeader.SizeOfImage;
    auto j = safetyhook::InlineHook::create(reinterpret_cast<void*>(g_base + kMeshJobRun),
                                            reinterpret_cast<void*>(&mesh_job_detour), safetyhook::InlineHook::StartDisabled);
    if (!j) {
        armed.store(false);
        return false;
    }
    g_h_mesh_job = std::move(*j);
    if (!g_h_mesh_job.enable()) {
        armed.store(false);
        return false;
    }
    return true;
}

std::string mesh_check_text() {
    return g_mesh_check_on.load() ? "ON: before each run of the mesh update job 0x42C10C0 its list entries that are not "
                                    "an object of the game are set to null (the game skips nulls)"
                                  : "OFF (mesh_list_check=0, or the code is not the expected one)";
}

std::string mesh_null_text() {'''),
    ('''            g_mesh_null_on = arm_mesh_null_veh();
            log::info("GuestS3 guard (Co-op+, 3850): the mesh update job's object read exe+0x{:X} {}", kMeshNull.rva,
                      mesh_null_text());
''', '''            g_mesh_null_on = arm_mesh_null_veh();
            log::info("GuestS3 guard (Co-op+, 3850): the mesh update job's object read exe+0x{:X} {}", kMeshNull.rva,
                      mesh_null_text());
            g_mesh_check_on = arm_mesh_list_check();
            log::info("GuestS3 guard (Co-op+, 3850) mesh_list_check: {}", mesh_check_text());
'''),
    ('''    g_mesh_null_on = arm_mesh_null_veh();
    log::info("HostMoveGuard (Co-op+, host): the mesh update job's object read exe+0x{:X} {}", kMeshNull.rva,
              mesh_null_text());
    return 0;''', '''    g_mesh_null_on = arm_mesh_null_veh();
    log::info("HostMoveGuard (Co-op+, host): the mesh update job's object read exe+0x{:X} {}", kMeshNull.rva,
              mesh_null_text());
    g_mesh_check_on = arm_mesh_list_check();
    log::info("HostMoveGuard (Co-op+, host) mesh_list_check: {}", mesh_check_text());
    return 0;'''),
    ('''    static uint64_t s_mesh_logged = 0;''', '''    static uint64_t s_mesh_logged = 0, s_invalid_logged = 0;
    if (const uint64_t bad = c_mesh_invalid.load(std::memory_order_relaxed); bad != s_invalid_logged) {
        log::info("GuestS3 guard: mesh_list_check set {} bad entr{} of the mesh update job's lists to null so far (last "
                  "0x{:X}; {} runs checked)", bad, bad == 1 ? "y" : "ies", c_mesh_last_bad.load(), c_mesh_runs.load());
        s_invalid_logged = bad;
    }'''),
    ('''"null skips {} | mesh list null skips {}",''', '''"null skips {} | mesh list null skips {} | mesh list check runs {} bad nulled {}",'''),
    ('''                       c_comp_null.load(), c_mesh_null.load());''', '''                       c_comp_null.load(), c_mesh_null.load(), c_mesh_runs.load(), c_mesh_invalid.load());'''),
    ('''    return c_move_null.load(std::memory_order_relaxed) + c_comp_null.load(std::memory_order_relaxed) +
           c_mesh_null.load(std::memory_order_relaxed);''', '''    return c_move_null.load(std::memory_order_relaxed) + c_comp_null.load(std::memory_order_relaxed) +
           c_mesh_null.load(std::memory_order_relaxed) + c_mesh_invalid.load(std::memory_order_relaxed);'''),
])
