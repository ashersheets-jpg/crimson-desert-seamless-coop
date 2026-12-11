"""ServerTransformSync's own methods (vtable 3732 0x5F757D8 / 3840 0x6101708, G3): per slot, the reads and writes of
[this + 0x500 .. 0x5A0] (this = rcx at entry, followed through plain register copies) in both builds, so the field moves
in that block show (the sector: 3732 +0x548, child_hold kTsSector)."""
import re, struct, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p

IB = 0x140000000
DISP = re.compile(r'\[(\w+) \+ (0x5[0-9a-f]{2})\]')


def follow(img, a):
    ins = list(img.insns(a, 16))
    if ins and ins[0].mnemonic == 'jmp' and ins[0].op_str.startswith('0x'):
        return int(ins[0].op_str, 16)
    return a


def fields(img, fn, limit=0x1200):
    regs = {'rcx'}
    out = []
    for x in img.insns(fn, limit):
        ops = x.op_str
        m = re.match(r'(\w+), (\w+)$', ops)
        if x.mnemonic == 'mov' and m and m.group(2) in regs:
            regs.add(m.group(1))
        for d in DISP.finditer(ops):
            if d.group(1) in regs and 0x500 <= int(d.group(2), 16) <= 0x5A0:
                out.append('%s %s' % (x.mnemonic, d.group(2)))
        if x.mnemonic in ('ret', 'int3'):
            break
    return out


for name, img, vt in (('3732', p.OLD, 0x5F757D8), ('3840', p.NEW, 0x6101708)):
    print('==', name)
    for k in range(0, 90):
        f = struct.unpack('<Q', img.rd(vt + 8 * k, 8))[0] - IB
        if not (0x1000 <= f < 0x7000000):
            break
        g = follow(img, f)
        fl = fields(img, g)
        if fl:
            print('  slot %2d %X: %s' % (k, g, ' '.join(sorted(set(fl)))))
