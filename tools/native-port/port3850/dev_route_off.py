# [session2] guest_seq_route_off = point numbers left native (TEST ONLY, default empty): 2380 / 2920 / 2292 / 2384, the
# numbers GuestSeqRoute's lines name. A point left native is not hooked, so the delivery gate DROPS another character's
# packet of that opcode (as with the routing off). 2026-12-01, pp76-farfight2: the mesh update lists hold freed objects
# after the host character's scenes are deleted / prepared in X; this splits the four routed points.
import re
ROOT = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/upstream/cdmp-native/src/mod/'


def patch(rel, pairs):
    p = ROOT + rel
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    for a, b in pairs:
        a2, b2 = a.replace('\n', nl), b.replace('\n', nl)
        assert s.count(a2) == 1, (rel, a[:80], s.count(a2))
        s = s.replace(a2, b2)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched', repr(nl))


patch('config.h', [(
    '''    std::string s2_guest_seq_route_deny = "8CD771B1";''',
    '''    std::string s2_guest_seq_route_deny = "8CD771B1";
    // TEST ONLY (2026-12-01): GuestSeqRoute points left native, by the number its lines name (2380 2920 2292 2384).
    std::string s2_guest_seq_route_off;''')])

patch('config.cpp', [(
    '''    c.s2_guest_seq_route_deny = narrow(read_string(ini_path, L"session2", L"guest_seq_route_deny", "8CD771B1"));''',
    '''    c.s2_guest_seq_route_deny = narrow(read_string(ini_path, L"session2", L"guest_seq_route_deny", "8CD771B1"));
    c.s2_guest_seq_route_off = narrow(read_string(ini_path, L"session2", L"guest_seq_route_off", ""));''')])

patch('session2/guest_seq_route.cpp', [(
    '''        std::string why;
        if (d.point == Point::P2524) {  // the inner check first: no 2524 into X without it''',
    '''        // TEST ONLY (2026-12-01): guest_seq_route_off names this point by the number its lines carry: left native.
        if (const std::string nm = gsr::point_name(d.point), num = nm.substr(0, nm.find(' '));
            !lc.s2_guest_seq_route_off.empty() && num.size() == 4 &&
            (" " + lc.s2_guest_seq_route_off + " ").find(num) != std::string::npos) {
            g_how[i].store(static_cast<uint8_t>(How::NotWanted));
            g_point_on[i].store(false);
            refused += std::format(" {} (TEST ONLY: guest_seq_route_off={}; its foreign packets are dropped by the gate)",
                                   nm, lc.s2_guest_seq_route_off);
            continue;
        }
        std::string why;
        if (d.point == Point::P2524) {  // the inner check first: no 2524 into X without it''')])
