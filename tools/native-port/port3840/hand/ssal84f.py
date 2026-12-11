import re, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
a = list(p.OLD.insns(0x2D73B60, 0x440))
b = list(p.NEW.insns(0x30A69C0, 0x480))
def m(x): return '%s %s' % (x.mnemonic, re.sub(r'0x[0-9a-f]{3,}', '#', x.op_str))
for i in range(max(len(a), len(b))):
    xa = a[i] if i < len(a) else None
    xb = b[i] if i < len(b) else None
    sa = '%X %s %s' % (xa.address, xa.mnemonic, xa.op_str) if xa else ''
    sb = '%X %s %s' % (xb.address, xb.mnemonic, xb.op_str) if xb else ''
    flag = '  ' if xa and xb and m(xa) == m(xb) else '!!'
    print('%s %-58s | %s' % (flag, sa[:58], sb[:70]))
