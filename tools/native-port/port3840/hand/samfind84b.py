import re, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
a = list(p.OLD.insns(0x2D7CA20, 0x2D7CBBE - 0x2D7CA20))
b = list(p.NEW.insns(0x2EB9F90, 0x2EBA12E - 0x2EB9F90))
def m(x): return '%s %s' % (x.mnemonic, re.sub(r'0x[0-9a-f]{4,}', '#', x.op_str))
for i in range(max(len(a), len(b))):
    xa = a[i] if i < len(a) else None; xb = b[i] if i < len(b) else None
    fa = m(xa) if xa else ''; fb = m(xb) if xb else ''
    print('%s %-52s | %s' % ('  ' if fa == fb else '!!', fa[:52], fb[:60]))
