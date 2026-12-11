"""2026-12-02 (cs150a, 3850): the joined player's game crashed at exe+0x473158 in the pointer-array grow 0x4730A0 while it
copied the mesh update's second pending list ([0x73A3200], rbx) into a bigger array: entry 3 was garbage (the first
list's unlocked pusher writes into freed buffers; one came back as this list's array). A vectored handler: a fault AT
`mov byte [rax+0x16],1` with RBX = the list (pending 0x73A3200 or processing 0x73A3220) sets the NEW array's slot
[rsi+rdx] to null (the job's own code and the list check skip nulls) and resumes after the store (0x47315C: the old
slot's release, already nulled by the code above)."""
import pathlib
F = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cdmp-native\src\mod\session2\guest_s3.cpp")
s = F.read_text(encoding="utf-8")


def rep(old, new, count=1):
    global s
    assert s.count(old) == count, (old[:60], s.count(old))
    s = s.replace(old, new)


rep("""constexpr uintptr_t kMeshJobRun = 0x42C10C0, kMeshJobVtable = 0x632E400;""",
    """// 2026-12-02 (cs150a, 3850): the joined player's game crashed in the pointer-array grow 0x4730A0 at 0x473158
// (`mov byte [rax+0x16],1`, the mark of each entry it moves) on the mesh update's second pending list (rbx 0x73A3200):
// its entry 3 was garbage (the first list's unlocked pusher writes into freed buffers, and one came back as this
// list's array). A fault AT that store with RBX = that list (pending 0x73A3200 or processing 0x73A3220) nulls the NEW
// array's slot [rsi+rdx] (the job and mesh_list_check skip nulls) and resumes after it at 0x47315C (the old slot's
// release: already nulled above). The grow serves other arrays too: only these two lists are touched.
constexpr uint8_t kMeshGrowBytes[] = {0xC6, 0x40, 0x16, 0x01};  // mov byte [rax+0x16],1
// mov rax,[rdx+rsi] ; test rax,rax ; je +4 (the store) ... mov rcx,[rbx] ; add rcx,rdx (after it)
constexpr uint8_t kMeshGrowPreBytes[] = {0x48, 0x8B, 0x04, 0x32, 0x48, 0x85, 0xC0, 0x74, 0x04};
constexpr uint8_t kMeshGrowPostBytes[] = {0x48, 0x8B, 0x0B, 0x48, 0x03, 0xCA};
constexpr uintptr_t kMeshGrowPre = 0x47314F, kMeshGrowResume = 0x47315C;
constexpr Site kMeshGrow{0x473158, kMeshGrowBytes, 4, "0x473158 (the mesh list's grow, the mark of a moved entry)"};
constexpr uintptr_t kMeshJobRun = 0x42C10C0, kMeshJobVtable = 0x632E400;""")

rep("""std::atomic<uint64_t> c_req_dead{0};
std::atomic<bool> g_req_dead_on{false};""",
    """std::atomic<uint64_t> c_req_dead{0};
std::atomic<bool> g_req_dead_on{false};
std::atomic<uint64_t> c_mesh_grow{0};
std::atomic<bool> g_mesh_grow_on{false};""")

rep("""// A released request's virtual call (kReqDead): a read of 0x28 AT the call with RAX == 0 resumes at the function's skip.""",
    """// The mesh list's grow (kMeshGrow): a bad entry's mark AT the site, the list in RBX: its new slot nulled, then on.
PVOID g_mesh_grow_veh = nullptr;
LONG CALLBACK mesh_grow_veh(EXCEPTION_POINTERS* ep) noexcept {
    const EXCEPTION_RECORD* r = ep ? ep->ExceptionRecord : nullptr;
    CONTEXT* c = ep ? ep->ContextRecord : nullptr;
    if (!r || !c || r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    if (!g_base || c->Rip != g_base + kMeshGrow.rva) return EXCEPTION_CONTINUE_SEARCH;
    if (c->Rbx != g_base + kMeshList2 - 0x20 && c->Rbx != g_base + kMeshList2) return EXCEPTION_CONTINUE_SEARCH;
    if (!null_slot(c->Rsi + c->Rdx)) return EXCEPTION_CONTINUE_SEARCH;
    c_mesh_grow.fetch_add(1, std::memory_order_relaxed);
    c->Rip = g_base + kMeshGrowResume;
    return EXCEPTION_CONTINUE_EXECUTION;
}

// A released request's virtual call (kReqDead): a read of 0x28 AT the call with RAX == 0 resumes at the function's skip.""")

# null_slot is defined after the VEHs: a forward declaration before the first use
rep("""// The mesh list's grow (kMeshGrow): a bad entry's mark AT the site, the list in RBX: its new slot nulled, then on.
PVOID g_mesh_grow_veh = nullptr;""", """bool null_slot(uintptr_t slot) noexcept;
// The mesh list's grow (kMeshGrow): a bad entry's mark AT the site, the list in RBX: its new slot nulled, then on.
PVOID g_mesh_grow_veh = nullptr;""")

rep("""// Once per process; the call, the three instructions before it and the resume point checked.
bool arm_req_dead_veh() noexcept {""",
    """// Once per process; the store, the code before and after it checked.
bool arm_mesh_grow_veh() noexcept {
    static std::atomic<bool> armed{false};
    if (armed.load()) return true;
    if (!bytes_match(kMeshGrow.rva, kMeshGrow.bytes) || !bytes_match(kMeshGrowPre, kMeshGrowPreBytes) ||
        !bytes_match(kMeshGrowResume, kMeshGrowPostBytes))
        return false;
    if (armed.exchange(true)) return true;
    g_mesh_grow_veh = AddVectoredExceptionHandler(1, mesh_grow_veh);
    if (!g_mesh_grow_veh) armed.store(false);
    return g_mesh_grow_veh != nullptr;
}

// Once per process; the call, the three instructions before it and the resume point checked.
bool arm_req_dead_veh() noexcept {""")

rep("""            g_req_dead_on = arm_req_dead_veh();
            log::info("GuestS3 guard (Co-op+, 3850): a released request's virtual call exe+0x{:X} {}", kReqDead.rva,""",
    """            g_mesh_grow_on = arm_mesh_grow_veh();
            log::info("GuestS3 guard (Co-op+, 3850): the mesh list's grow exe+0x{:X} {}", kMeshGrow.rva,
                      g_mesh_grow_on.load() ? "guarded by a vectored handler (a bad entry's mark: its new slot nulled, "
                                              "then on; the code is not patched)"
                                            : "OFF (not the expected code)");
            g_req_dead_on = arm_req_dead_veh();
            log::info("GuestS3 guard (Co-op+, 3850): a released request's virtual call exe+0x{:X} {}", kReqDead.rva,""")

rep("""    g_req_dead_on = arm_req_dead_veh();
    log::info("HostMoveGuard (Co-op+, host): a released request's virtual call exe+0x{:X} {}", kReqDead.rva,""",
    """    g_mesh_grow_on = arm_mesh_grow_veh();
    log::info("HostMoveGuard (Co-op+, host): the mesh list's grow exe+0x{:X} {}", kMeshGrow.rva,
              g_mesh_grow_on.load() ? "guarded by a vectored handler (a bad entry's mark: its new slot nulled, then on)"
                                    : "OFF (not the expected code)");
    g_req_dead_on = arm_req_dead_veh();
    log::info("HostMoveGuard (Co-op+, host): a released request's virtual call exe+0x{:X} {}", kReqDead.rva,""")

rep("""           c_req_dead.load(std::memory_order_relaxed);""",
    """           c_req_dead.load(std::memory_order_relaxed) + c_mesh_grow.load(std::memory_order_relaxed);""")

rep("""    static uint64_t s_req_logged = 0;""", """    static uint64_t s_req_logged = 0, s_grow_logged = 0;
    if (const uint64_t gb = c_mesh_grow.load(std::memory_order_relaxed); gb != s_grow_logged) {
        log::info("GuestS3 guard: the mesh list's grow met {} bad entr{} so far (nulled at exe+0x{:X}; the game crashed "
                  "there before 2026-12-02)", gb, gb == 1 ? "y" : "ies", kMeshGrow.rva);
        s_grow_logged = gb;
    }""")

rep("""| released request skips {}",""", """| released request skips {} | mesh grow bad entries {}",""")
rep("""c_mesh_start_null[1].load(), c_req_dead.load());""", """c_mesh_start_null[1].load(), c_req_dead.load(),
                       c_mesh_grow.load());""")
F.write_text(s, encoding="utf-8")
print("ok")
