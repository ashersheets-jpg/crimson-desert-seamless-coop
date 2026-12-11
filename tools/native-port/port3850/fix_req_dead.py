"""2026-12-01: the host's crash at exe+0x169FA80 (pp76-shop, 3850): a dead request object's virtual call.
A vectored handler, as kMeshNull: a fault AT the call with RAX == 0 (the object's vtable zeroed) reading 0x28 resumes at
the function's own skip 0x169FA9B (where the sentinel and the 0x19F flag go)."""
import pathlib
F = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cdmp-native\src\mod\session2\guest_s3.cpp")
s = F.read_text(encoding="utf-8")


def rep(old, new, count=1):
    global s
    assert s.count(old) == count, (old[:60], s.count(old))
    s = s.replace(old, new)


rep("""constexpr uintptr_t kMeshJobRun = 0x42C10C0, kMeshJobVtable = 0x632E400;""",
    """// 2026-12-01 (pp76-shop, 3850, once in ~60 runs): the HOST's game crashed during its own load at exe+0x169FA80 reading
// 0x28 on the server's logic thread (13 ms after its own MoveFieldAck). 0x169F9D0 (called from protected code) takes the
// lock at +0x50 and, unless the object at [rdi+0x160] is the static sentinel 0x70BE008 or byte +0x19F is set, marks it
// (xchg byte [obj+0x10]) and calls its vf 0x28, then vf 0x10 when that returns false. The object's vtable read as 0: a
// request already released and zeroed. A fault AT that call (call qword [rax+0x28]) with RAX == 0 reading 0x28 resumes
// at 0x169FA9B, the function's own skip for the sentinel / flag cases (the unlock with [rsp+0x40], then its own tail):
// the call had not pushed anything, so the frame is the one the skip expects. Anything else is passed on.
constexpr uint8_t kReqDeadBytes[] = {0xFF, 0x50, 0x28};  // call qword [rax+0x28]
// mov rbx,[rdi+0x160] ; mov rax,[rbx] ; mov rcx,rbx
constexpr uint8_t kReqDeadPreBytes[] = {0x48, 0x8B, 0x9F, 0x60, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x03, 0x48, 0x8B, 0xCB};
// mov rax,[rsp+0x40] ; xchg [rsp+0x40],rax
constexpr uint8_t kReqDeadResumeBytes[] = {0x48, 0x8B, 0x44, 0x24, 0x40, 0x48, 0x87, 0x44, 0x24, 0x40};
constexpr uintptr_t kReqDeadPre = 0x169FA73, kReqDeadResume = 0x169FA9B;
constexpr Site kReqDead{0x169FA80, kReqDeadBytes, 3, "0x169FA80 (a released request's virtual call)"};
constexpr uintptr_t kMeshJobRun = 0x42C10C0, kMeshJobVtable = 0x632E400;""")

rep("""std::atomic<uint64_t> c_mesh_null{0};
std::atomic<bool> g_mesh_null_on{false};""",
    """std::atomic<uint64_t> c_mesh_null{0};
std::atomic<bool> g_mesh_null_on{false};
std::atomic<uint64_t> c_req_dead{0};
std::atomic<bool> g_req_dead_on{false};""")

rep("""// The mesh update job's empty entry (kMeshNull): a read of null+0x138 AT the site resumes at the function's own exit.
PVOID g_mesh_null_veh = nullptr;""",
    """// A released request's virtual call (kReqDead): a read of 0x28 AT the call with RAX == 0 resumes at the function's skip.
PVOID g_req_dead_veh = nullptr;
LONG CALLBACK req_dead_veh(EXCEPTION_POINTERS* ep) noexcept {
    const EXCEPTION_RECORD* r = ep ? ep->ExceptionRecord : nullptr;
    CONTEXT* c = ep ? ep->ContextRecord : nullptr;
    if (!r || !c || r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    if (!g_base || c->Rip != g_base + kReqDead.rva || c->Rax != 0) return EXCEPTION_CONTINUE_SEARCH;
    if (r->NumberParameters >= 2 && r->ExceptionInformation[1] != 0x28) return EXCEPTION_CONTINUE_SEARCH;
    c_req_dead.fetch_add(1, std::memory_order_relaxed);
    c->Rip = g_base + kReqDeadResume;
    return EXCEPTION_CONTINUE_EXECUTION;
}

// The mesh update job's empty entry (kMeshNull): a read of null+0x138 AT the site resumes at the function's own exit.
PVOID g_mesh_null_veh = nullptr;""")

rep("""// A guarded write of null into one list slot (the job's own thread, before the job reads it).""",
    """// Once per process; the call, the three instructions before it and the resume point checked.
bool arm_req_dead_veh() noexcept {
    static std::atomic<bool> armed{false};
    if (armed.load()) return true;
    if (!bytes_match(kReqDead.rva, kReqDead.bytes) || !bytes_match(kReqDeadPre, kReqDeadPreBytes) ||
        !bytes_match(kReqDeadResume, kReqDeadResumeBytes))
        return false;
    if (armed.exchange(true)) return true;
    g_req_dead_veh = AddVectoredExceptionHandler(1, req_dead_veh);
    if (!g_req_dead_veh) armed.store(false);
    return g_req_dead_veh != nullptr;
}

// A guarded write of null into one list slot (the job's own thread, before the job reads it).""")

rep("""            g_mesh_check_on = arm_mesh_list_check();
            log::info("GuestS3 guard (Co-op+, 3850) mesh_list_check: {}", mesh_check_text());""",
    """            g_mesh_check_on = arm_mesh_list_check();
            log::info("GuestS3 guard (Co-op+, 3850) mesh_list_check: {}", mesh_check_text());
            g_req_dead_on = arm_req_dead_veh();
            log::info("GuestS3 guard (Co-op+, 3850): a released request's virtual call exe+0x{:X} {}", kReqDead.rva,
                      g_req_dead_on.load() ? "guarded by a vectored handler (a zeroed object resumes at the function's "
                                             "own skip exe+0x169FA9B; the code is not patched)"
                                           : "OFF (not the expected code)");""")

rep("""    g_mesh_check_on = arm_mesh_list_check();
    log::info("HostMoveGuard (Co-op+, host) mesh_list_check: {}", mesh_check_text());
    return 0;""",
    """    g_mesh_check_on = arm_mesh_list_check();
    log::info("HostMoveGuard (Co-op+, host) mesh_list_check: {}", mesh_check_text());
    g_req_dead_on = arm_req_dead_veh();
    log::info("HostMoveGuard (Co-op+, host): a released request's virtual call exe+0x{:X} {}", kReqDead.rva,
              g_req_dead_on.load() ? "guarded by a vectored handler (a zeroed object resumes at the function's own "
                                     "skip exe+0x169FA9B; the host crashed there once, pp76-shop)"
                                   : "OFF (not the expected code)");
    return 0;""")

rep("""    return c_move_null.load(std::memory_order_relaxed) + c_comp_null.load(std::memory_order_relaxed) +
           c_mesh_null.load(std::memory_order_relaxed) + c_mesh_invalid.load(std::memory_order_relaxed);""",
    """    return c_move_null.load(std::memory_order_relaxed) + c_comp_null.load(std::memory_order_relaxed) +
           c_mesh_null.load(std::memory_order_relaxed) + c_mesh_invalid.load(std::memory_order_relaxed) +
           c_req_dead.load(std::memory_order_relaxed);""")

rep("""    if (const uint64_t mn = c_mesh_null.load(std::memory_order_relaxed); mn != s_mesh_logged) {""",
    """    static uint64_t s_req_logged = 0;
    if (const uint64_t rd = c_req_dead.load(std::memory_order_relaxed); rd != s_req_logged) {
        log::info("GuestS3 guard: {} released request{} skipped at exe+0x{:X} so far (the game crashed there once)", rd,
                  rd == 1 ? "" : "s", kReqDead.rva);
        s_req_logged = rd;
    }
    if (const uint64_t mn = c_mesh_null.load(std::memory_order_relaxed); mn != s_mesh_logged) {""")

rep("""mesh list check runs {} bad nulled {} nulls at the job's start {} / {}",""",
    """mesh list check runs {} bad nulled {} nulls at the job's start {} / {} | released request skips {}",""")
rep("""                       c_mesh_start_null[0].load(), c_mesh_start_null[1].load());""",
    """                       c_mesh_start_null[0].load(), c_mesh_start_null[1].load(), c_req_dead.load());""")

F.write_text(s, encoding="utf-8")
print("ok")
