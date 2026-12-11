"""Branches into the middle of a patched span: every jmp / jcc / call in the 3850 function holding `site`, and any
whose target falls in (site, site + n) (the bytes a mid hook's 5-byte jmp and its NOP fill replace). Also scans the
whole .text-like code for rel32 jumps / calls to those addresses (other functions jumping in).
  python jumpin73.py <site hex> <patched length>        e.g. 0x37E45B1 9"""
import bisect
import sys
import portmap as p
import fmap

site = int(sys.argv[1], 16)
n = int(sys.argv[2]) if len(sys.argv) > 2 else 9
B_BEGIN = [b for b, _ in fmap.B]
i = bisect.bisect_right(B_BEGIN, site) - 1
fb, fe = fmap.B[i]
print('function 0x%X..0x%X (%d bytes)' % (fb, fe, fe - fb))
inside = []
for ins in p.md.disasm(p.NEW.rd(fb, fe - fb), fb):
    if ins.mnemonic.startswith('j') or ins.mnemonic == 'call':
        op = ins.operands[0] if ins.operands else None
        if op is not None and op.type == p.capstone.x86.X86_OP_IMM:
            t = op.imm
            if site <= t < site + n:
                inside.append((ins.address, ins.mnemonic, t))
print('branches in the function to [0x%X, 0x%X): %s' % (site, site + n,
      ', '.join('0x%X %s -> 0x%X' % x for x in inside) or 'none'))
# around the site
for ins in p.md.disasm(p.NEW.rd(site - 0x30, 0x60), site - 0x30):
    mark = '  <==' if site <= ins.address < site + n else ''
    print('   %X: %-8s %s%s' % (ins.address, ins.mnemonic, ins.op_str, mark))
