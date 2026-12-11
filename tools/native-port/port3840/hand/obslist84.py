"""The sector's observer list (child_hold.h: count u32 +0x70, data +0x68, entries of 0x10 = {ServerUserActor*, refs}).
Find 3732 functions that read u32 [X+0x70] and qword [X+0x68] on the same base register and index a 16-byte stride
(shl 4 / *0x10 / +0x10 loop), then show the same reads in their 3840 pairs (fmap)."""
import re, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
import fmap


def sig(img, fb, fe):
    cnt, dat, stride = {}, {}, False
    for x in img.insns(fb, fe - fb):
        o = x.op_str
        m1 = re.match(r'e\w\w?, dword ptr \[(\w+) \+ (0x[0-9a-f]+)\]$', o)
        m2 = re.match(r'r\w\w?, qword ptr \[(\w+) \+ (0x[0-9a-f]+)\]$', o)
        if x.mnemonic in ('mov', 'cmp') and m1:
            cnt.setdefault(m1.group(1), set()).add(m1.group(2))
        if x.mnemonic == 'mov' and m2:
            dat.setdefault(m2.group(1), set()).add(m2.group(2))
        if (x.mnemonic == 'shl' and o.endswith(', 4')) or re.search(r'\*8 \+ 8\]|\+ r\w+\*8\]', o):
            stride = True
    return cnt, dat, stride


found = 0
for i, (fb, fe) in enumerate(fmap.A):
    if not (0x2000000 <= fb < 0x3200000) or fe - fb > 0x800:
        continue
    cnt, dat, stride = sig(p.OLD, fb, fe)
    regs = [r for r in cnt if '0x70' in cnt[r] and r in dat and '0x68' in dat[r]]
    if not regs or not stride:
        continue
    pair = fmap.PAIRS.get(i) if isinstance(fmap.PAIRS, dict) else None
    nb = fmap.B[pair] if pair is not None and pair >= 0 else None
    line = '3732 %X..%X regs %s' % (fb, fe, regs)
    if nb:
        c2, d2, s2 = sig(p.NEW, nb[0], nb[1])
        r2 = [(r, sorted(c2.get(r, [])), sorted(d2.get(r, []))) for r in set(c2) & set(d2)]
        line += '\n   3840 %X..%X: %s' % (nb[0], nb[1], [x for x in r2 if any(v in ('0x68', '0x70', '0x78', '0x80', '0x60') for v in x[1] + x[2])][:4])
    print(line)
    found += 1
    if found >= 20:
        break
