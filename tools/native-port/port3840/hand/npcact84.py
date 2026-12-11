"""npc_activation (3840): the group caller's frame. read_group reads the group at [caller rsp + 0x88] (= [rbp-0x78]
with rbp = rsp+0x100) at the two returns kGroupLeaderRet / kGroupMemberRet. Print the caller's prologue and every
use of [rbp-0x78] and r13 writes between the entry and the member call."""
import bisect, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
import fmap

for name, img, funcs, rets in (('3732', p.OLD, fmap.A, (0x2AC5A35, 0x2AC5B09)), ('3840', p.NEW, fmap.B, (0x2BEF3B5, 0x2BEF489))):
    begins = [b for b, e in funcs]
    i = bisect.bisect_right(begins, rets[0]) - 1
    fb, fe = funcs[i]
    print('==', name, 'function %X..%X' % (fb, fe), 'rets', ['%X' % r for r in rets])
    ins = list(img.insns(fb, fe - fb))
    for k, x in enumerate(ins[:14]):
        print('   %X  %s %s' % (x.address, x.mnemonic, x.op_str))
    print('   ...')
    for x in ins:
        s = x.op_str
        if 'rbp - 0x78' in s or (s.startswith('r13,') and x.address < rets[1]) or x.address + x.size in rets:
            print('   %X  %s %s' % (x.address, x.mnemonic, s))
