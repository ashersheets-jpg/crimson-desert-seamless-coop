"""Where did the TransformSync's sector (3732 TS+0x548, child_hold kTsSector) go in 3840? Every 3732 instruction that
reads [R+0x548] as a qword in normal code; for the function it is in, its 3840 pair (fmap) and the qword reads of
displacements 0x538..0x578 there, side by side with the 3732 function's. Also: functions that read [X+0x70] (u32 count)
and [X+0x68] (pointer) with a 0x10 stride shortly after a [R+0x548] read (the observer list)."""
import bisect, re, sys
from collections import Counter
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
import fmap

DISP = re.compile(r'qword ptr \[(\w+) \+ (0x5[3-7][0-9a-f])\]')


def reads(img, fb, fe):
    out = Counter()
    for x in img.insns(fb, fe - fb):
        m = DISP.search(x.op_str)
        if m and x.mnemonic in ('mov', 'cmp', 'lea', 'test'):
            out[m.group(2)] += 1
    return out


hits = 0
seen = set()
for i, (fb, fe) in enumerate(fmap.A):
    if fe - fb > 0x3000 or fb < 0x1000:
        continue
    code = p.OLD.rd(fb, fe - fb)
    if b'\x48\x05\x00\x00' not in code and b'\x48\x05' not in code:
        continue
    r = reads(p.OLD, fb, fe)
    if '0x548' not in r:
        continue
    pair = fmap.PAIRS[i] if i < len(fmap.PAIRS) else None
    if pair is None or pair < 0:
        print('3732 %X..%X  0x548 x%d  (no 3840 pair)' % (fb, fe, r['0x548']))
        continue
    nb = fmap.B[pair]
    r2 = reads(p.NEW, nb[0], nb[1])
    print('3732 %X: %s\n3840 %X: %s' % (fb, dict(sorted(r.items())), nb[0], dict(sorted(r2.items()))))
    hits += 1
    if hits >= 25:
        break
