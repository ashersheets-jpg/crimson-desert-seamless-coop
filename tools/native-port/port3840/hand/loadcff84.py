"""identity_probe's shared entry hook: LoadComponentsFromFile (3732 0x2296DD0 -> 3840 0x2360510, per G3). The detour
takes (actor rcx, res* rdx, store r8, name r9, u32 slot [rsp+0x28]). Does the 3840 function take the same five?
Prints both prologues (40 instructions) and every direct caller's last 10 instructions before the call."""
import bisect, re, struct, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
import fmap


def callers(img, target):
    out = []
    for n, va, vs, ro, rs, ch in img.secs:
        if not (ch & 0x20000000):
            continue
        d = img.d[ro:ro + rs]
        for m in re.finditer(b'[\xE8\xE9]', d):
            i = m.start()
            if i + 5 > len(d):
                continue
            rel = struct.unpack_from('<i', d, i + 1)[0]
            if va + i + 5 + rel == target:
                out.append((va + i, 'call' if d[i] == 0xE8 else 'jmp'))
    return out


def before(img, funcs, at, n=10):
    begins = [b for b, e in funcs]
    k = bisect.bisect_right(begins, at) - 1
    fb = begins[k] if k >= 0 else at - 0x100
    start = max(fb, at - 0x200)
    ins = [x for x in img.insns(start, at + 5 - start) if x.address <= at]
    return fb, ins[-n:]


for name, img, funcs, fn in (('3732', p.OLD, fmap.A, 0x2296DD0), ('3840', p.NEW, fmap.B, 0x2360510)):
    print('==', name, 'LoadComponentsFromFile 0x%X' % fn)
    for x in list(img.insns(fn, 0x140))[:40]:
        print('   %X  %s %s' % (x.address, x.mnemonic, x.op_str))
    for at, kind in callers(img, fn):
        fb, w = before(img, funcs, at)
        print('  -- %s at %X (function %X)' % (kind, at, fb))
        for x in w:
            print('     %X  %s %s' % (x.address, x.mnemonic, x.op_str))
