import re, struct, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
sys.argv = ['x']
exec(open('hand/ssal84.py').read().split("for name, img in")[0])  # vtables(), follow()
names = sorted(set(m.group(1).decode() for m in re.finditer(rb'\.\?AV([A-Za-z0-9_]*ProcessorScript[A-Za-z0-9_]*)@pa@@', p.NEW.d)))
print(names)
old = [ (x.mnemonic, re.sub(r'0x[0-9a-f]+', '#', x.op_str)) for x in list(p.OLD.insns(0x2D73B60, 0x60))[:14]]
print('3732 0x2D73B60 head:', '; '.join('%s %s' % o for o in old[:10]))
for n in names:
    for vt in vtables(p.NEW, n):
        f4 = struct.unpack('<Q', p.NEW.rd(vt + 0x20, 8))[0] - 0x140000000
        g = follow(p.NEW, f4)
        new = [(x.mnemonic, re.sub(r'0x[0-9a-f]+', '#', x.op_str)) for x in list(p.NEW.insns(g, 0x60))[:14]]
        same = sum(1 for a, b in zip(old, new) if a == b)
        print('%-60s vt %X slot4 %X -> %X  same-first-14 %d | %s' % (n, vt, f4, g, same, '; '.join('%s %s' % o for o in new[:6])))
