# CatchActionResultAck on 1.0.0.3840+: the client's reader (pa::TrocTrCatchActionResultAck slot 2; 3732 0xC9E0C0,
# 3850 0xCF3010) reads 20 fixed fields instead of 19: one more u8 right after the old last byte (the template's 0x17),
# before the variable tail; it also checks the payload length against what it parses. The 55-byte grip from 3732's
# capture is one byte short on 3850: the friend's twin match stood at "E Push" (pp76-armwrest). The new byte is sent 0
# (no 3850 capture of the server's own yet).
ROOT = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/upstream/cdmp-native/'


def patch(rel, pairs):
    p = ROOT + rel
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    for a, b in pairs:
        a2, b2 = a.replace('\n', nl), b.replace('\n', nl)
        assert s.count(a2) == 1, (rel, a[:90], s.count(a2))
        s = s.replace(a2, b2)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched', repr(nl))


patch('src/mod/session2/shop_twin_logic.h', [
    ('''// u32 the target's action 0x18F128E3 | u32 0x64528294 | ... | u32 the catcher's action 0x63F9EFFD (+50) | u8 0x17.
inline constexpr uint16_t kOpCatchActionResultAck = 2560;
inline constexpr uint8_t kCatchTemplate[55] = {''',
     '''// u32 the target's action 0x18F128E3 | u32 0x64528294 | ... | u32 the catcher's action 0x63F9EFFD (+50) | u8 0x17.
// 2026-12-01 (1.0.0.3840+, pp76-armwrest: the friend's match stood at "E Push"): the client's reader (3850 0xCF3010,
// 3732 0xC9E0C0) reads one more u8 after that last byte and checks the length: 56 bytes, the new one 0.
inline constexpr uint16_t kOpCatchActionResultAck = 2560;
inline constexpr uint8_t kCatchTemplate[56] = {'''),
    ('''    0x64, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0xFD, 0xEF, 0xF9, 0x63, 0x17};''',
     '''    0x64, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0xFD, 0xEF, 0xF9, 0x63, 0x17, 0x00};'''),
])
patch('tests/optd_shop_twin_tests.cpp', [
    ('''        // twin_extra_chart=3: the grip made here (cs92's 55 bytes, catcher and target replaced) and the 2810's opponent''',
     '''        // twin_extra_chart=3: the grip made here (cs92's 55 bytes + 3840's u8, catcher and target replaced) and the 2810's opponent'''),
    ('''        CHECK(grip.size() == 5 + 55 && grip[0] == (2560 & 0xFF) && grip[1] == (2560 >> 8));''',
     '''        CHECK(grip.size() == 5 + 56 && grip[0] == (2560 & 0xFF) && grip[1] == (2560 >> 8) && grip[5 + 55] == 0);'''),
])
