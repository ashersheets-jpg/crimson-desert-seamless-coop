import sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
for name, img, a, b in (('3732', p.OLD, 0x2D7CA20, 0x2D7CBBE), ('3840', p.NEW, 0x2EB9F90, 0x2EBA12E)):
    print('==', name)
    on = False
    for x in img.insns(a, b - a):
        s = '%s %s' % (x.mnemonic, x.op_str)
        if s.startswith('and ebp'): on = True
        if on:
            print('   %X  %s' % (x.address, s))
