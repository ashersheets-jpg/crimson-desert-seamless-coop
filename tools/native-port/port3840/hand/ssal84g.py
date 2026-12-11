import sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
for name, img, a, b in (('3732', p.OLD, 0x2D73E60, 0x2D73F60), ('3840', p.NEW, 0x30A6C70, 0x30A6D90)):
    print('==', name)
    for x in img.insns(a, b - a):
        print('   %X  %-5s %s' % (x.address, x.mnemonic, x.op_str))
