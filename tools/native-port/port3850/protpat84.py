"""Addresses INSIDE the protection that are not a call / return (functions the protection keeps, sites after an
indirect call ...), 3840 -> 3850: the old bytes around the address searched in the new protection section.
For each old address: windows [a - B, a + A) with (B, A) from wide to narrow, exact bytes first, then with every
rel32 of a call / jmp (E8 / E9) masked; a window that occurs ONCE in the new section gives new = hit + B.
   python protpat84.py <old hex> ..."""
import re, sys
import portmap as p

OLD_LO, OLD_HI = 0x7C78000, 0x1385C000   # 3840 .reloc
NEW_LO, NEW_HI = 0x7C78000, 0x13E4A000   # 3850 .sxdata
o = p.NEW.off(NEW_LO)
SEC = p.NEW.d[o:o + (NEW_HI - NEW_LO)]


def masked(b):
    out = b''
    i = 0
    while i < len(b):
        if b[i] in (0xE8, 0xE9) and i + 5 <= len(b):
            out += re.escape(b[i:i + 1]) + b'.{4}'
            i += 5
        else:
            out += re.escape(b[i:i + 1])
            i += 1
    return out


for s in sys.argv[1:]:
    a = int(s, 16)
    res = None
    for before, after in ((32, 32), (24, 24), (16, 24), (24, 16), (16, 16), (12, 16), (16, 12), (12, 12), (8, 12)):
        w = p.OLD.rd(a - before, before + after)
        for kind, rx in (('exact', re.compile(re.escape(w), re.S)), ('masked', re.compile(masked(w), re.S))):
            hits = [m.start() for m in rx.finditer(SEC)]
            if len(hits) == 1:
                res = (NEW_LO + hits[0] + before, kind, before, after)
                break
            if len(hits) > 1:
                res = res or ('%d hits' % len(hits), kind, before, after)
        if isinstance(res, tuple) and isinstance(res[0], int):
            break
    if isinstance(res, tuple) and isinstance(res[0], int):
        n = res[0]
        same = p.OLD.rd(a, 16) == p.NEW.rd(n, 16)
        print('0x%X -> 0x%X  (%s window -%d/+%d, 16 bytes at the site %s)' % (a, n, res[1], res[2], res[3],
                                                                              'identical' if same else 'differ'))
    else:
        print('0x%X -> NOT FOUND (%s)' % (a, res[0] if res else 'no window occurs'))
