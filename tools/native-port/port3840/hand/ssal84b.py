import sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
for name, img, a, b in (('3732', p.OLD, 0x2C4BE3D, 0x2C4BF13), ('3840', p.NEW, 0x2D83FED, 0x2D840CD)):
    print('==', name)
    for x in img.insns(a, b - a + 5):
        print('   %X  %s %s' % (x.address, x.mnemonic, x.op_str))
