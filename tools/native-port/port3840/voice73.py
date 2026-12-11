"""B20: the 3840 voice frame-event processor (exe+0x7C72A0; 3576 ClientFrameEventVoiceSound::vfunction2 0x79A160).
The 3576 decomp: plVar1 = *param_4 (the 5th argument, [rsp+0x28] at entry); plVar1[0xc] (+0x60) an id, plVar1[0xd]
(+0x68) the component holder, [+0x68]+0x40 -> +0x140 -> +0x4A4 the voice id, plVar1[0x11] (+0x88) +1 the kind.
Prints the first instructions of the 3840 function to read the same offsets on 3840.   python voice73.py [n]"""
import sys
import portmap as p

AT = 0x7C72A0
n = int(sys.argv[1]) if len(sys.argv) > 1 else 110
count = 0
for ins in p.md.disasm(p.NEW.rd(AT, n * 15 + 16), AT):
    print('   %X: %-8s %s' % (ins.address, ins.mnemonic, ins.op_str))
    count += 1
    if count == n:
        break
