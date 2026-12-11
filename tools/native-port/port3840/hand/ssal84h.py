import sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
SITES = [('kActionHead', 0x30A69C0, 16), ('kH1Frame', 0x30A69D5, 8), ('kH1Args', 0x30A69E4, 12), ('kH1Actor', 0x30A69F0, 4),
         ('kH1B', 0x30A6A37, 7), ('kH1', 0x30A6A3E, 16), ('kH1Local', 0x30A6A46, 20), ('kH1bOut', 0x30A6CC8, 7),
         ('kH1b', 0x30A6E37, 16), ('kH1bCall', 0x30A6E45, 20)]
for name, a, n in SITES:
    b = p.NEW.rd(a, n)
    print('%-12s 0x%X  %s' % (name, a, ', '.join('0x%02X' % x for x in b)))
    for x in p.NEW.insns(a, n):
        print('      %X %s %s' % (x.address, x.mnemonic, x.op_str))
print('3732 kActionBytes head:', p.OLD.rd(0x2D73B60, 16).hex())
