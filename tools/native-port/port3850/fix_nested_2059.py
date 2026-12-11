# User2Shops: a nested vf48 inside the ROUTED deferred delete (2059) of user 2's own scene answers user 2's manager
# (2026-12-01, pp75-door on 3850: exe+0x227118D in 0x2270F90, the deleted scene's linked-stage lookups by id
# (0x22829D0 on [r13+8]'s lock, then 0x226BBA0 / 0x23510E0 on what it finds) ran on the HOST's manager).
P = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/upstream/cdmp-native/src/mod/session2/user2_shops.cpp'
s = open(P, encoding='utf-8', errors='surrogateescape', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'


def rep(a, b, cnt=1):
    global s
    a2, b2 = a.replace('\n', nl), b.replace('\n', nl)
    assert s.count(a2) == cnt, (a[:90], s.count(a2))
    s = s.replace(a2, b2)


rep('''        if (mine_troc) {
            const bool routed = mode_now() == u2sh::Mode::On;
            g_other_vf48.add(static_cast<uint64_t>(opcode) << 32 | ret_rva | (routed ? 1ull << 48 : 0));
            if (g_nested_seen.take(static_cast<uint64_t>(opcode) << 32 | ret_rva, 1)) {
                p::Event e;
                e.v[0] = opcode;
                e.v[1] = ret_rva;
                e.v[2] = original;
                e.v[3] = routed;
                e.v[4] = field;
                push(kENested, e);
            }
            // Co-op+ 2026-11-14 (shared cutscenes, cs5c / cs5l): with user2_stages_own_quest=1 the nested vf48 of user
            // 2's own scene Troc answer ITS manager too: the story branch's deferred delete (2059) reached the host's
            // manager through them (exe+0x1CA860C, exe+0x2BFCB1E) and stepped the host's stage list.
            if (routed && user2_stages_own_quest_on()) {
                if (const uintptr_t m2 = user2_stages_user2_manager()) {
                    g_nested_own.fetch_add(1, std::memory_order_relaxed);
                    return m2;
                }
            }
        }
        return 0;''', '''        if (mine_troc) {
            const bool routed = mode_now() == u2sh::Mode::On;
            // Co-op+ 2026-11-14 (shared cutscenes, cs5c / cs5l): with user2_stages_own_quest=1 the nested vf48 of user
            // 2's own scene Troc answer ITS manager too: the story branch's deferred delete (2059) reached the host's
            // manager through them (exe+0x1CA860C, exe+0x2BFCB1E) and stepped the host's stage list.
            // Co-op+ 2026-12-01 (pp75-door on 3850): the deferred delete (2059) of user 2's own SHOP scene, routed to
            // user 2's manager, called 0x2270F90, whose vf48 (return exe+0x227118D) took the host's manager for the
            // deleted scene's linked-stage lookups by id (0x22829D0 under [mgr+8]'s lock, then 0x226BBA0 / 0x23510E0
            // on what it finds). Inside a routed 2059 of user 2's own scene every nested vf48 answers user 2's manager
            // now, own quest or not: the scene and its links live there, the host's manager has nothing of them.
            const uintptr_t m2 = routed && (user2_stages_own_quest_on() || opcode == u2sh::kOpDeleteTimer)
                                     ? user2_stages_user2_manager()
                                     : 0;
            g_other_vf48.add(static_cast<uint64_t>(opcode) << 32 | ret_rva | (routed ? 1ull << 48 : 0));
            if (g_nested_seen.take(static_cast<uint64_t>(opcode) << 32 | ret_rva, 1)) {
                p::Event e;
                e.v[0] = opcode;
                e.v[1] = ret_rva;
                e.v[2] = original;
                e.v[3] = routed;
                e.v[4] = field;
                e.v[5] = m2;
                push(kENested, e);
            }
            if (m2) {
                g_nested_own.fetch_add(1, std::memory_order_relaxed);
                return m2;
            }
        }
        return 0;''')

rep('''        case kENested:
            return std::format("User2Shops [nested vf48] {} T{} | inside {} Troc {} of user 2's own scene, a vf48 returning to "
                               "exe+0x{:X} got the host's manager 0x{:X} (the original kept; first of this opcode and "
                               "return) | review M2: step B passes only without these",
                               when, e.tid, v[3] ? "the ROUTED" : "a would-be", v[0], static_cast<uint32_t>(v[1]), v[2]);''',
'''        case kENested:
            if (v[5]) {
                return std::format("User2Shops [nested vf48] {} T{} | inside the ROUTED Troc {} of user 2's own scene, a vf48 "
                                   "returning to exe+0x{:X} got the host's manager 0x{:X}: answered with user 2's manager "
                                   "0x{:X} ({}; first of this opcode and return)",
                                   when, e.tid, v[0], static_cast<uint32_t>(v[1]), v[2], v[5],
                                   v[0] == u2sh::kOpDeleteTimer ? "its own scene's deferred delete" : "own quest");
            }
            return std::format("User2Shops [nested vf48] {} T{} | inside {} Troc {} of user 2's own scene, a vf48 returning to "
                               "exe+0x{:X} got the host's manager 0x{:X} (the original kept; first of this opcode and "
                               "return) | review M2: step B passes only without these",
                               when, e.tid, v[3] ? "the ROUTED" : "a would-be", v[0], static_cast<uint32_t>(v[1]), v[2]);''')

rep('''    if (g_nested_own.load()) other += std::format(" answered with its own manager (own quest) x{};", g_nested_own.load());''',
    '''    if (g_nested_own.load()) {
        other += std::format(" answered with its own manager (own quest, or its scene's deferred delete) x{};",
                             g_nested_own.load());
    }''')
rep('''nested vf48 of user 2's scene Trocs (the host's manager kept unless own quest):{}''',
    '''nested vf48 of user 2's scene Trocs (the host's manager kept unless own quest or a routed deferred delete):{}''')
# the WRN only when the host's manager was kept
rep('''(e.kind == kENested && e.v[3] && !e.v[5])''' if False else '''(e.kind == kENested && e.v[3])''',
    '''(e.kind == kENested && e.v[3] && !e.v[5])''')
open(P, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
print('user2_shops.cpp patched', repr(nl))
