"""ui_pause's client fast travel (3732 0x74E830 -> 3840 0x787650 per G3): how its callers build rcx (the context
[[[global]+0x90]+0x1240] in ui_pause.cpp) in both builds. Prints the 14 instructions before every direct call."""
import re, struct, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
import fmap


def callers(img, target):
    out = []
    for n, va, vs, ro, rs, ch in img.secs:
        if not (ch & 0x20000000):  # executable
            continue
        d = img.d[ro:ro + rs]
        for m in re.finditer(b'\xE8', d):
            i = m.start()
            if i + 5 > len(d):
                continue
            rel = struct.unpack_from('<i', d, i + 1)[0]
            at = va + i
            if at + 5 + rel == target:
                out.append(at)
    return out


def window(img, funcs, at, n=14):
    import bisect
    begins = [b for b, e in funcs]
    k = bisect.bisect_right(begins, at) - 1
    fb = begins[k] if k >= 0 else at - 0x200
    ins = [x for x in img.insns(max(fb, at - 0x300), at + 5 - max(fb, at - 0x300))]
    ins = [x for x in ins if x.address <= at]
    return fb, ins[-n:]


for name, img, funcs, target in (('3732', p.OLD, fmap.A, 0x74E830), ('3840', p.NEW, fmap.B, 0x787650)):
    cs = callers(img, target)
    print('==', name, 'callers of 0x%X:' % target, ['%X' % c for c in cs])
    for c in cs:
        fb, w = window(img, funcs, c)
        print('  -- call at %X (function %X)' % (c, fb))
        for x in w:
            print('     %X  %s %s' % (x.address, x.mnemonic, x.op_str))
