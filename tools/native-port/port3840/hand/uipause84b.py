import sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
for name, img, fb, call in (('3732', p.OLD, 0xF9AA70, 0xF9ABA9), ('3840', p.NEW, 0x10026F0, 0x100282C)):
    print('==', name)
    for x in img.insns(fb, call + 5 - fb):
        s = x.op_str
        if x.address == call or s.startswith('rcx') or '0x1240' in s or ('rip' in s and x.mnemonic == 'mov') or s.startswith('rdi') or s.startswith('rsi') or s.startswith('r14,'):
            print('   %X  %s %s' % (x.address, x.mnemonic, s))
