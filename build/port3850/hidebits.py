"""The hide setter 0x19C5360 (info, bits, set, fade, second) on 3850: its prologue and every caller with the bits it
passes (edx just before the call), to see which hide reasons exist and who clears them."""
import sys, bisect
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3850')
import portmap as p, fmap

bb = [b for b, _ in fmap.B]


def func_of(a):
    j = bisect.bisect_right(bb, a) - 1
    return fmap.B[j]


T = 0x19C5360
print('-- 0x%X' % T)
for i, ins in enumerate(p.md.disasm(p.NEW.rd(T, 0x200), T)):
    print('   %X: %-8s %s' % (ins.address, ins.mnemonic, ins.op_str))
    if i > 70 or ins.mnemonic == 'ret':
        break
calls = fmap.callers(p.NEW, T)
print('-- %d callers' % len(calls))
for c in calls:
    f = func_of(c)
    lo = max(f[0], c - 0x40)
    ins = list(p.md.disasm(p.NEW.rd(lo, c - lo + 5), lo))
    regs = {}
    for x in ins:
        if x.address >= c:
            break
        if x.mnemonic in ('mov', 'xor', 'or', 'lea') and x.op_str.split(',')[0].strip() in ('edx', 'rdx', 'dl', 'r8d', 'r8b', 'r9d', 'r9b', 'r8', 'r9'):
            regs[x.op_str.split(',')[0].strip()] = x.mnemonic + ' ' + x.op_str
    print('   call 0x%X in 0x%X..0x%X | %s' % (c, f[0], f[1], ' ; '.join('%s' % v for v in regs.values())))
