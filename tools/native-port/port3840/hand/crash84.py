"""The guest's crash on 3840 (pp71 u2revive / armwrest): exe+0x3E74F73 reading 0x138, all base registers 0.
Shows the crashing function from its start, the call at each stack return address, and each one's 3732 twin."""
import sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p

CRASH = 0x3E74F73
STACK = [0x169C97A, 0x35BAA05, 0x42C1240, 0x16B96F2, 0x16B80FE, 0x16C39CF]


def func_start(img, a, back=0x3000):
    """Scan back for the CC padding that precedes a function."""
    d = img.rd(a - back, back)
    i = len(d) - 1
    while i > 2:
        if d[i] == 0xCC and d[i - 1] == 0xCC:
            return a - back + i + 1
        i -= 1
    return None


def old_twin(new_rva, length=40):
    for ln in (length, 24, 16):
        rx, used = p.pattern(p.NEW, new_rva, ln)
        if rx is None:
            return None, 0
        hits = sorted(p.find(p.OLD, rx), key=lambda h: abs(h - new_rva))
        if hits:
            return hits[0], len(hits)
    return None, 0


def call_before(img, ret):
    for back in range(2, 8):
        ins = img.insns(ret - back, back)
        if ins and ins[0].address == ret - back and ins[0].size == back and ins[0].mnemonic == 'call':
            return ins[0]
    return None


def dump(img, start, end, mark=None, limit=400):
    n = 0
    for x in img.insns(start, end - start + 8):
        if x.address > end:
            break
        print('  %s0x%X  %-8s %s' % ('>>' if x.address == mark else '  ', x.address, x.mnemonic, x.op_str))
        n += 1
        if n >= limit:
            break


s = func_start(p.NEW, CRASH)
print('crash function starts 0x%X (crash at +0x%X)' % (s, CRASH - s))
o, hits = old_twin(s)
print('3732 twin of the start: %s (%d hits)' % (hex(o) if o else None, hits))
dump(p.NEW, s, CRASH + 0x30, CRASH)
if o:
    oc, ohits = old_twin(CRASH - 0x20, 48)
    print('\n3732 twin near the crash: %s (%d hits)' % (hex(oc) if oc else None, ohits))
for r in STACK:
    c = call_before(p.NEW, r)
    fs = func_start(p.NEW, r)
    ot, h = old_twin(fs) if fs else (None, 0)
    print('\nret 0x%X: %s | in function 0x%X (+0x%X) | 3732 twin %s (%d)' % (
        r, ('call ' + c.op_str) if c else '?', fs or 0, r - (fs or 0), hex(ot) if ot else None, h))
