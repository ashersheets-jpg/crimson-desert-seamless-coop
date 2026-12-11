# GuestS3 / HostMoveGuard: the mesh update job's empty entry (2026-12-01, cs140a-f).
# The joined player's game crashed at exe+0x3E74E73 (3850; 3840 0x3E74F73) in every u2revive / armwrest / farfight2
# run since 3840: the job 0x42C10C0 passes a NULL object (an empty entry, kept null by its own cast) to 0x3E74E50,
# whose first read is [rcx+0x138]. A vectored handler (as kCompNull) resumes such a fault at the function's own exit.
P = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/upstream/cdmp-native/src/mod/session2/guest_s3.cpp'
s = open(P, encoding='utf-8', newline='').read()
assert '\r\n' not in s


def rep(a, b, cnt=1):
    global s
    assert s.count(a) == cnt, (a[:90], s.count(a))
    s = s.replace(a, b)


# 1. the site
rep('''constexpr Site kCompNull{0x393B8F1, kCompNullBytes, 9, "0x393B8F1 (actor update, a component's +0xA0/+0x40 read)"};
''', '''constexpr Site kCompNull{0x393B8F1, kCompNullBytes, 9, "0x393B8F1 (actor update, a component's +0xA0/+0x40 read)"};
// 2026-12-01 (game 1.0.0.3840 and 3850: the JOINED player's game crashed at exe+0x3E74E73 (3840 0x3E74F73) reading
// 0x138 in EVERY u2revive / armwrest / farfight2 run since 3840, never on 3732; cs140a-f): the job 0x42C10C0 walks two
// lists of the game's mesh updates (16-byte entries at [0x73A3210], then pointers at [0x73A3220], count from
// 0x35BA980), turns each entry's pointer into its object with the null-keeping cast (lea rcx,[p-0x28] ; cmove rcx,0)
// and calls 0x3E74E50 on it, whose first read is the object's flag byte +0x138: an EMPTY entry crashes. It came 4-6 s
// after the joined player's game prepared the host character's scenes 400+ m away (GuestSeqRoute; with the routing off
// none came, cs140a; denying the scenes moved it, cs140d-f). A fault AT that read with RCX == 0 resumes at the
// function's own exit 0x3E7527F (where the flag byte's 0x10 / 0x20 bits and three other checks go): the frame there
// is the prologue's (rsp unchanged since 0x3E74E69; rbx back from [rsp+0x80]), nothing else of the object is read or
// written; the function's 36 callers never read RAX after it. Anything else is passed on.
constexpr uint8_t kMeshNullBytes[] = {0x0F, 0xB6, 0x81, 0x38, 0x01, 0x00, 0x00};  // movzx eax, byte [rcx+0x138]
// 0x3E74E50's prologue up to the read (push rbp..r15 ; sub rsp,0x40 ; mov rbp,r8 ; mov rsi,rcx).
constexpr uint8_t kMeshNullEntryBytes[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x4C, 0x89, 0x44, 0x24, 0x18, 0x88, 0x54,
                                           0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41,
                                           0x57, 0x48, 0x83, 0xEC, 0x40, 0x49, 0x8B, 0xE8, 0x48, 0x8B, 0xF1};
// The exit: mov rbx,[rsp+0x80] ; add rsp,0x40 ; pop r15 r14 r13 r12 rdi rsi rbp ; ret.
constexpr uint8_t kMeshNullExitBytes[] = {0x48, 0x8B, 0x9C, 0x24, 0x80, 0x00, 0x00, 0x00, 0x48, 0x83, 0xC4, 0x40,
                                          0x41, 0x5F, 0x41, 0x5E, 0x41, 0x5D, 0x41, 0x5C, 0x5F, 0x5E, 0x5D, 0xC3};
constexpr uintptr_t kMeshNullEntry = 0x3E74E50, kMeshNullResume = 0x3E7527F;
constexpr Site kMeshNull{0x3E74E73, kMeshNullBytes, 7, "0x3E74E73 (the mesh update job's object read)"};
''')

# 2. the counters
rep('''std::atomic<uint64_t> c_comp_null{0};
std::atomic<bool> g_comp_null_on{false};
''', '''std::atomic<uint64_t> c_comp_null{0};
std::atomic<bool> g_comp_null_on{false};
std::atomic<uint64_t> c_mesh_null{0};
std::atomic<bool> g_mesh_null_on{false};
''')

# 3. the handler, after comp_null_veh
rep('''    c_comp_null.fetch_add(1, std::memory_order_relaxed);
    c->Rip = g_base + kCompNullResume;
    return EXCEPTION_CONTINUE_EXECUTION;
}
''', '''    c_comp_null.fetch_add(1, std::memory_order_relaxed);
    c->Rip = g_base + kCompNullResume;
    return EXCEPTION_CONTINUE_EXECUTION;
}

// The mesh update job's empty entry (kMeshNull): a read of null+0x138 AT the site resumes at the function's own exit.
PVOID g_mesh_null_veh = nullptr;
LONG CALLBACK mesh_null_veh(EXCEPTION_POINTERS* ep) noexcept {
    const EXCEPTION_RECORD* r = ep ? ep->ExceptionRecord : nullptr;
    CONTEXT* c = ep ? ep->ContextRecord : nullptr;
    if (!r || !c || r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    if (!g_base || c->Rip != g_base + kMeshNull.rva || c->Rcx != 0) return EXCEPTION_CONTINUE_SEARCH;
    if (r->NumberParameters >= 2 && r->ExceptionInformation[1] != 0x138) return EXCEPTION_CONTINUE_SEARCH;
    c_mesh_null.fetch_add(1, std::memory_order_relaxed);
    c->Rip = g_base + kMeshNullResume;
    return EXCEPTION_CONTINUE_EXECUTION;
}
''')

# 4. arming, after arm_comp_null_veh
rep('''    g_comp_null_veh = AddVectoredExceptionHandler(1, comp_null_veh);
    if (!g_comp_null_veh) armed.store(false);
    return g_comp_null_veh != nullptr;
}
''', '''    g_comp_null_veh = AddVectoredExceptionHandler(1, comp_null_veh);
    if (!g_comp_null_veh) armed.store(false);
    return g_comp_null_veh != nullptr;
}

// Once per process, as arm_comp_null_veh; the site, the prologue before it and the exit checked.
bool arm_mesh_null_veh() noexcept {
    static std::atomic<bool> armed{false};
    if (armed.load()) return true;
    if (!bytes_match(kMeshNull.rva, kMeshNull.bytes) || !bytes_match(kMeshNullEntry, kMeshNullEntryBytes) ||
        !bytes_match(kMeshNullResume, kMeshNullExitBytes))
        return false;
    if (armed.exchange(true)) return true;
    g_mesh_null_veh = AddVectoredExceptionHandler(1, mesh_null_veh);
    if (!g_mesh_null_veh) armed.store(false);
    return g_mesh_null_veh != nullptr;
}

std::string mesh_null_text() {
    return g_mesh_null_on.load() ? "guarded by a vectored handler (an empty entry's read there resumes at the "
                                   "function's own exit 0x3E7527F; the code is not patched)"
                                 : "OFF (the bytes are not the expected ones)";
}
''')

# 5. the guest's install thread
rep('''            g_comp_null_on = arm_comp_null_veh();
            log::info("GuestS3 guard (Co-op+, 3732): the actor update's component read exe+0x{:X} {}", kCompNull.rva,
                      g_comp_null_on.load() ? "guarded by a vectored handler (a null read there resumes past its "
                                              "store; the code is not patched)"
                                            : "OFF");
''', '''            g_comp_null_on = arm_comp_null_veh();
            log::info("GuestS3 guard (Co-op+, 3732): the actor update's component read exe+0x{:X} {}", kCompNull.rva,
                      g_comp_null_on.load() ? "guarded by a vectored handler (a null read there resumes past its "
                                              "store; the code is not patched)"
                                            : "OFF");
            g_mesh_null_on = arm_mesh_null_veh();
            log::info("GuestS3 guard (Co-op+, 3850): the mesh update job's object read exe+0x{:X} {}", kMeshNull.rva,
                      mesh_null_text());
''')

# 6. the host's guard thread
rep('''    g_comp_null_on = arm_comp_null_veh();
    log::info("HostMoveGuard (Co-op+, host): the actor update's component read exe+0x{:X} {}", kCompNull.rva,
              g_comp_null_on.load() ? "guarded by a vectored handler (a null read there resumes past its store; the "
                                      "code is not patched)"
                                    : "OFF");
    return 0;
''', '''    g_comp_null_on = arm_comp_null_veh();
    log::info("HostMoveGuard (Co-op+, host): the actor update's component read exe+0x{:X} {}", kCompNull.rva,
              g_comp_null_on.load() ? "guarded by a vectored handler (a null read there resumes past its store; the "
                                      "code is not patched)"
                                    : "OFF");
    for (int i = 0; i < 24000 && !bytes_match(kMeshNull.rva, kMeshNull.bytes); ++i) Sleep(5);
    g_mesh_null_on = arm_mesh_null_veh();
    log::info("HostMoveGuard (Co-op+, host): the mesh update job's object read exe+0x{:X} {}", kMeshNull.rva,
              mesh_null_text());
    return 0;
''')

# 7. the counts
rep('''    return c_move_null.load(std::memory_order_relaxed) + c_comp_null.load(std::memory_order_relaxed);
''', '''    return c_move_null.load(std::memory_order_relaxed) + c_comp_null.load(std::memory_order_relaxed) +
           c_mesh_null.load(std::memory_order_relaxed);
''')
rep('''"skips {} keys {} recovered {} stuck {} | 2723 vf188 false {} | dumps {} | move null skips {} | component "
                       "null skips {}",''', '''"skips {} keys {} recovered {} stuck {} | 2723 vf188 false {} | dumps {} | move null skips {} | component "
                       "null skips {} | mesh list null skips {}",''')
rep('''                       g_guard_tab.size(), c_recovered.load(), c_stuck.load(), c_spawn_al0.load(), c_dumps.load(), c_move_null.load(),
                       c_comp_null.load());''', '''                       g_guard_tab.size(), c_recovered.load(), c_stuck.load(), c_spawn_al0.load(), c_dumps.load(), c_move_null.load(),
                       c_comp_null.load(), c_mesh_null.load());''')
# 8. one line per 5 s tick while the count grows (testers' logs show it without the summary)
rep('''    if (!g_started.load() || (!g_diag.load() && !g_guard.load() && !g_crash_on.load())) return;
    try {
        tick_once();''', '''    if (!g_started.load() || (!g_diag.load() && !g_guard.load() && !g_crash_on.load())) return;
    static uint64_t s_mesh_logged = 0;
    if (const uint64_t mn = c_mesh_null.load(std::memory_order_relaxed); mn != s_mesh_logged) {
        log::info("GuestS3 guard: the mesh update job met {} empty entr{} so far (skipped at exe+0x{:X}; the game "
                  "crashed there before 2026-12-01)", mn, mn == 1 ? "y" : "ies", kMeshNull.rva);
        s_mesh_logged = mn;
    }
    try {
        tick_once();''')
open(P, 'w', encoding='utf-8', newline='').write(s)
print('guest_s3.cpp patched')
