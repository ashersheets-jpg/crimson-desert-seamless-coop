import sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
# OnServer: 3732 0x2D757A0 (called with rcx = the control), 3840 0x2EB2C10
for name, img, a in (('3732', p.OLD, 0x2D757A0), ('3840', p.NEW, 0x2EB2C10)):
    print('==', name)
    n = 0
    for x in img.insns(a, 0x200):
        s = '%s %s' % (x.mnemonic, x.op_str)
        if 'rcx' in s or '+ 8]' in s or '+ 0x40]' in s or '+ 0x68]' in s:
            print('   %X  %s' % (x.address, s)); n += 1
        if n > 14: break
