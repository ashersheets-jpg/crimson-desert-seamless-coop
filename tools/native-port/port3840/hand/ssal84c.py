import sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
for x in p.NEW.insns(0x2D8408A, 0x30):
    print('   %X  %s %s' % (x.address, x.mnemonic, x.op_str))
