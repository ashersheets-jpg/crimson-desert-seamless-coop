"""Coordinator's spot check of the hand tables' riskiest rows: game functions the mod CALLS without a byte check,
and the info getters' convention. For each: the first instructions at the 3732 and the 3840 address."""
import sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p

ROWS = [
    ('story_gate VolFn (raw call)', 0x6F4550, 0x72BC70),
    ('knowledge_grant kLearnEntry (called)', 0x2E82950, 0x2FC6490),
    ('far_travel field getter', 0x57B5D0, 0x5B1960),
    ('item getter', 0x3DB320, 0x3EA540),
    ('inventory getter', 0x57B750, 0x5B1C00),
    ('gimmick getter', 0x3DB080, 0x3EAD20),
    ('trade_probe send scope', 0x2EC97A0, 0x300E390),
    ('trade_probe delete worker', 0x2A54010, 0x2B7C140),
    ('mount_sync RideOff thunk', 0x2472600, 0x254EE80),
    ('guest_save GetOrCreate stub', 0x25BD900, 0x26A38E0),
    ('offsets_s2 RefreshSlots stub', 0x1A19F90, 0x1AB7E40),
    ('layer inventory wrapper', 0x57B750, 0x5AA2D0),
    ('layer item wrapper', 0x3DB320, 0x3E5010),
]


def show(img, a, n=8):
    out = []
    for i, x in enumerate(img.insns(a, 0x40)):
        out.append('%s %s' % (x.mnemonic, x.op_str))
        if len(out) >= n or x.mnemonic in ('ret', 'jmp'):
            break
    return out


for name, old, new in ROWS:
    print('==', name, '3732 0x%X -> 3840 0x%X' % (old, new))
    a, b = show(p.OLD, old), show(p.NEW, new)
    for i in range(max(len(a), len(b))):
        print('   %-52s | %s' % (a[i] if i < len(a) else '', b[i] if i < len(b) else ''))
