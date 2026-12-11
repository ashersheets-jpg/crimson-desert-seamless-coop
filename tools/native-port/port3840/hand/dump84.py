"""Minidump reader for the guest's 3840 crash dumps: every thread's RIP and the exe return addresses on its stack
(a call right before each), the module list, and which threads sit in code that touches the crashing list."""
import struct, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p

path = sys.argv[1]
d = open(path, 'rb').read()
sig, ver, nstreams, dir_rva = struct.unpack_from('<IIII', d, 0)
assert sig == 0x504D444D, 'not a minidump'
streams = {}
for i in range(nstreams):
    t, size, rva = struct.unpack_from('<III', d, dir_rva + 12 * i)
    streams.setdefault(t, []).append((size, rva))

# Modules
mods = []
size, rva = streams[4][0]
n = struct.unpack_from('<I', d, rva)[0]
for i in range(n):
    o = rva + 4 + i * 108
    base, msize = struct.unpack_from('<QI', d, o)
    name_rva = struct.unpack_from('<I', d, o + 20)[0]
    ln = struct.unpack_from('<I', d, name_rva)[0]
    name = d[name_rva + 4:name_rva + 4 + ln].decode('utf-16le')
    mods.append((base, msize, name.split('\\')[-1]))
exe = [m for m in mods if m[2].lower() == 'crimsondesert.exe'][0]
asi = [m for m in mods if m[2].lower() == 'cdmp.asi']
print('exe base 0x%X size 0x%X; cdmp.asi %s' % (exe[0], exe[1], ['0x%X' % a[0] for a in asi]))


def where(a):
    for base, msize, name in mods:
        if base <= a < base + msize:
            return name, a - base
    return None, None


# Memory ranges
mem = []
if 5 in streams:
    size, rva = streams[5][0]
    n = struct.unpack_from('<I', d, rva)[0]
    for i in range(n):
        start, dsize, drva = struct.unpack_from('<QII', d, rva + 4 + i * 16)
        mem.append((start, dsize, drva))
if 9 in streams:
    size, rva = streams[9][0]
    n, base_rva = struct.unpack_from('<QQ', d, rva)
    off = base_rva
    for i in range(n):
        start, dsize = struct.unpack_from('<QQ', d, rva + 16 + i * 16)
        mem.append((start, dsize, off))
        off += dsize


def read(a, n):
    for start, dsize, drva in mem:
        if start <= a and a + n <= start + dsize:
            return d[drva + a - start: drva + a - start + n]
    return None


exc_tid = None
if 6 in streams:
    size, rva = streams[6][0]
    exc_tid = struct.unpack_from('<I', d, rva)[0]
    code, flags = struct.unpack_from('<II', d, rva + 8)
    addr = struct.unpack_from('<Q', d, rva + 8 + 16)[0]
    print('exception thread %d code 0x%X at %s' % (exc_tid, code, where(addr)))

FOCUS = (0x42C0E80, 0x42C11B0, 0x35BA910, 0x35BAA90, 0x35B38E0, 0x35C55B0, 0x3E74F50)
size, rva = streams[3][0]
n = struct.unpack_from('<I', d, rva)[0]
print('threads', n)
for i in range(n):
    o = rva + 4 + i * 48
    tid, susp, pclass, prio, teb = struct.unpack_from('<IIIIQ', d, o)
    st_start, st_size, st_rva = struct.unpack_from('<QII', d, o + 24)
    ctx_size, ctx_rva = struct.unpack_from('<II', d, o + 40)
    rip = struct.unpack_from('<Q', d, ctx_rva + 0xF8)[0] if ctx_size >= 0x100 else 0
    rsp = struct.unpack_from('<Q', d, ctx_rva + 0x98)[0] if ctx_size >= 0x100 else 0
    stack = d[st_rva:st_rva + st_size]
    frames = []
    for k in range(0, len(stack) - 7, 8):
        v = struct.unpack_from('<Q', stack, k)[0]
        name, off = where(v)
        if name and name.lower() == 'crimsondesert.exe':
            ok = False
            for back in (5, 6, 2, 3, 7):
                ins = p.NEW.insns(off - back, back)
                if ins and ins[0].address == off - back and ins[0].size == back and ins[0].mnemonic == 'call':
                    ok = True
                    break
            if ok:
                frames.append('exe+0x%X' % off)
        elif name and name.lower() == 'cdmp.asi':
            frames.append('asi+0x%X' % off)
    rn, ro = where(rip)
    mark = ' <== EXCEPTION' if tid == exc_tid else ''
    print('T%d rip %s+0x%X%s | %s' % (tid, rn, ro or 0, mark, ' '.join(frames[:14])))
