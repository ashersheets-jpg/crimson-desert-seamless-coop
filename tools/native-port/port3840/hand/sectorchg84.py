"""OnActorSectorChanged (3732 0x2DFB230 -> 3840 0x2F3B7C0, G3 / child_hold): the game's own read of an actor's sector
and of the sector's observer list before NotifyAppear. Print every memory read/write with a displacement in both
builds, in order, to see the sector field and the list layout (child_hold.h kTsSector 0x548 / kSectorObservers 0x68 /
kSectorObserverCount 0x70 / kObserverStride 0x10 on 3732)."""
import re, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p

for name, img, a in (('3732', p.OLD, 0x2DFB230), ('3840', p.NEW, 0x2F3B7C0)):
    print('==', name)
    n = 0
    for x in img.insns(a, 0x900):
        s = '%s %s' % (x.mnemonic, x.op_str)
        if re.search(r'\[\w+ \+ 0x[0-9a-f]+\]|\[\w+ \+ \w+\*(8|0x10)|shl|call', s) and 'rsp' not in s and 'rbp' not in s:
            print('   %X  %s' % (x.address, s))
            n += 1
        if n > 70 or x.mnemonic == 'ret':
            break
