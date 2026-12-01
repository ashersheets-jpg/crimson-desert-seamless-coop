# Port 3840 -> 3850 (2026-11-30), the native values p85.py does not see. ONE SHOT (asserts stop a second run).
# - the build stamps (PE 0x6B0D18E9, SizeOfImage 0x142F3000) in the three places that check them, and the image-size
#   labels of the stack chains;
# - the protection's range (3840 .reloc 0x7C78000..0x1385C000 -> 3850 .sxdata 0x7C78000..0x13E4A000, the next
#   section's start as before) and its section name for the diagnostic that names it;
# - call sites / returns INSIDE the protection by the k-th call to the mapped callee (build/port3850/prot73.py, old
#   and new call counts equal: the save function 0x1AB5580 -> 0x1AB5470 2 / 2, 0x1AB6780 -> 0x1AB6670 1 / 1,
#   0x1AB8C40 -> 0x1AB8B30 1 / 1, the crime function 0x2D709B0 -> 0x2D708C0 2 / 2);
# - user2_funnels' three timer returns after call [rax+0x48] by byte windows (protpat84.py: one exact -16/+24, one
#   exact -8/+12, one masked -16/+24; the bytes -8..+8 identical at all three);
# - the protection stubs the judge left weak: every one confirmed by all its callers (thunk73.py), the Status
#   vtable's slot 10 read for kStatusLoad (no direct caller): applied here by value;
# - remote_motion's is-local jump table (data: entries are rvas into the function, -0x110 like it).
ROOT = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/upstream/cdmp-native/src/mod/'


def sub(path, pairs, count=1):
    s = open(ROOT + path, encoding='utf-8', errors='surrogateescape', newline='').read()
    for old, new in pairs:
        n = s.count(old)
        assert n == count, (path, old, n)
        s = s.replace(old, new)
    open(ROOT + path, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print('  ', path)


for f in ('game/offsets.h', 'session2/offsets_s2.h', 'session2/scene_level_share_logic.h'):
    sub(f, [('kPeTimestamp = 0x6B07E5E9;  /* 1.0.0.3840 (3732: 0x6AFDC0CF, 3663: 0x6AF5D198) */',
             'kPeTimestamp = 0x6B0D18E9;  /* 1.0.0.3850 (3840: 0x6B07E5E9, 3732: 0x6AFDC0CF) */')])
sub('session2/user2_shops_logic.h', [('kProtectedBegin = 0x7C78000, kProtectedEnd = 0x1385C000;  // 3840 .reloc (3732 .text1 0x7ACB000..0x137DB000)',
                                      'kProtectedBegin = 0x7C78000, kProtectedEnd = 0x13E4A000;  // 3850 .sxdata (3840 .reloc ..0x1385C000)')])
for f in ('session2/server.cpp', 'session2/story_gate.cpp'):   # stack-chain labels: the image size
    sub(f, [('base + 0x13D05000', 'base + 0x142F3000')])
sub('session2/shop_probe.cpp', [('constexpr uintptr_t kImageSize3840 = 0x13D05000;  // SizeOfImage (3732: 0x13C7E000)',
                                 'constexpr uintptr_t kImageSize3840 = 0x142F3000;  // SizeOfImage: 3850 (3840: 0x13D05000)')])
sub('session2/guest_actor_diag_logic.h',
    [('inline bool is_denuvo_name(std::string_view n) { return n == ".data1" || n == ".text1" || n == ".reloc"; }',
      'inline bool is_denuvo_name(std::string_view n) {  // 3850: ".sxdata"\n'
      '    return n == ".data1" || n == ".text1" || n == ".reloc" || n == ".sxdata";\n}')])
# the save paths' call sites in the protection (guest_save_host) and their returns (guest_save_logic)
sub('session2/guest_save_host.cpp', [('{0xE2874B0, kLoadSlot}', '{0xEAA60C0, kLoadSlot}'),
                                     ('{0xB7D9D93, kSave}', '{0xBD1212A, kSave}'),
                                     ('{0xE23E2F0, kSave}', '{0xEA45E57, kSave}'),
                                     ('{0xE5A2578, kFlush}', '{0xEDA6164, kFlush}')])
sub('session2/guest_save_logic.h', [('kRetCharacter3093 = 0xE2874B5;', 'kRetCharacter3093 = 0xEAA60C5;'),
                                    ('kRetAutosave = 0xB7D9D98;', 'kRetAutosave = 0xBD1212F;'),
                                    ('kRetManual2910 = 0xE23E2F5;', 'kRetManual2910 = 0xEA45E5C;'),
                                    ('kRetFlushTimer = 0xE5A257D;', 'kRetFlushTimer = 0xEDA6169;')])
sub('session2/anti_grief.cpp', [('kCrimeRetHit = 0xE2C96CD', 'kCrimeRetHit = 0xEAE7C9D')])
sub('session2/user2_funnels.cpp', [('return timer && (rva == 0xE59BE9A || rva == 0xE59F5CF || rva == 0xE5A019F);',
                                    'return timer && (rva == 0xED975CA || rva == 0xED9A79F || rva == 0xED9CFAF);  // 3850 (3840: 0xE59BE9A / 0xE59F5CF / 0xE5A019F)')])
# the protection stubs (judge: weak gap-guess; thunk73.py: confirmed by every caller; kStatusLoad by the vtable)
STUBS = [('session2/trade_probe.cpp', 0x3E6A70, 0x3E6A70), ('session2/story_gate.cpp', 0x72BC70, 0x72BC70),
         ('session2/offsets_s2.h', 0x1AB7E40, 0x1AB7D30), ('session2/user2_stages.cpp', 0x235FFB0, 0x235FEA0),
         ('session2/user2_funnels.cpp', 0x23E5650, 0x23E5540), ('session2/mount_sync.cpp', 0x254EE80, 0x254ED70),
         ('session2/guest_x_interaction.cpp', 0x269CCE0, 0x269CBD0), ('session2/guest_save_host.cpp', 0x26A38E0, 0x26A37D0),
         ('session2/user2_stages.cpp', 0x2B38940, 0x2B38850), ('session2/trade_probe.cpp', 0x2B7C140, 0x2B7C050),
         ('session2/user2_stages.cpp', 0x2C6D950, 0x2C6D860), ('session2/user2_stages.cpp', 0x2C6F3F0, 0x2C6F300),
         ('session2/shop_probe.cpp', 0x2C84CB0, 0x2C84BC0), ('session2/identity_fix.cpp', 0x2D52DC0, 0x2D52CD0),
         ('session2/shop_probe.cpp', 0x2F7E420, 0x2F7E330), ('session2/knowledge_grant.cpp', 0x2FC6490, 0x2FC63A0),
         ('session2/trade_probe.cpp', 0x300E390, 0x300E2A0)]
import re
for path, old, new in STUBS:
    if old == new:
        continue
    s = open(ROOT + path, encoding='utf-8', errors='surrogateescape', newline='').read()
    rx = re.compile(r'(?<![0-9A-Fa-fx])0x%X(?![0-9A-Fa-f])' % old)
    n = len(rx.findall(s))
    assert n >= 1, (path, hex(old))
    s = rx.sub('0x%X' % new, s)
    open(ROOT + path, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print('   %s 0x%X -> 0x%X (%d)' % (path, old, new, n))
sub('session2/remote_motion.cpp', [
    ('constexpr uintptr_t kIsLocalTable = 0x1A2E99C;  // 3840: kIsLocalFnBytes\' mov edx,[r9+rax*4+0x1A2E99C] (3732 0x199987C)',
     'constexpr uintptr_t kIsLocalTable = 0x1A2E88C;  // 3850: kIsLocalFnBytes\' mov edx,[r9+rax*4+0x1A2E88C] (3840 0x1A2E99C)'),
    ('constexpr uint8_t kIsLocalTableBytes[] = {0x84, 0xE9, 0xA2, 0x01, 0x84, 0xE9, 0xA2, 0x01, 0x84, 0xE9, 0xA2,\n'
     '                                          0x01, 0x84, 0xE9, 0xA2, 0x01, 0x7B, 0xE9, 0xA2, 0x01, 0x84, 0xE9,\n'
     '                                          0xA2, 0x01, 0x84, 0xE9, 0xA2, 0x01};',
     'constexpr uint8_t kIsLocalTableBytes[] = {0x74, 0xE8, 0xA2, 0x01, 0x74, 0xE8, 0xA2, 0x01, 0x74, 0xE8, 0xA2,\n'
     '                                          0x01, 0x74, 0xE8, 0xA2, 0x01, 0x6B, 0xE8, 0xA2, 0x01, 0x74, 0xE8,\n'
     '                                          0xA2, 0x01, 0x74, 0xE8, 0xA2, 0x01};')])
print('pins85 done')
