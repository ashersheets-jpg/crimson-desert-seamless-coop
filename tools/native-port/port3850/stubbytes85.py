"""Every 5-byte jump / call array in src ({0xE9|0xE8, b, b, b, b}) next to an address constant (the same line or the line
before): if the array is the 3840 bytes at the 3840 address and the 3850 bytes at the (ported) address are the same
kind of branch to the same body, print the rewrite; --apply writes it.
   python stubbytes85.py [--apply]"""
import glob, re, sys
import portmap as p
import fmap

ROOT = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/upstream/'
ARR = re.compile(r'\{\s*(0x[eE][89])\s*,\s*(0x[0-9A-Fa-f]{1,2})\s*,\s*(0x[0-9A-Fa-f]{1,2})\s*,\s*(0x[0-9A-Fa-f]{1,2})\s*,\s*(0x[0-9A-Fa-f]{1,2})\s*\}')
ADDR = re.compile(r'(k\w+)\s*=\s*(0x[0-9A-Fa-f]{5,8})\b')
apply = '--apply' in sys.argv
# 3850 -> 3840 for the addresses in src (they are ported already): invert fmap where we can
NEW2OLD = {}


def old_of(new):
    if new in NEW2OLD:
        return NEW2OLD[new]
    for d in (0, 0x110, 0xF0, 0x100, 0x120, 0x90, 0x80, 0xA0, -0x10):
        o = new + d
        if p.OLD.rd(o, 1) == p.NEW.rd(new, 1) and p.OLD.rd(o, 1) in (b'\xE9', b'\xE8'):
            ot = o + 5 + int.from_bytes(p.OLD.rd(o + 1, 4), 'little', signed=True)
            nt = new + 5 + int.from_bytes(p.NEW.rd(new + 1, 4), 'little', signed=True)
            if p.OLD.rd(ot, 24) == p.NEW.rd(nt, 24):
                return o
    return None


changes = 0
for f in sorted(glob.glob(ROOT + 'cdmp-native/src/**/*.*', recursive=True) + glob.glob(ROOT + 'cd-coop-3446/src/**/*.*', recursive=True)):
    if not f.endswith(('.cpp', '.h')) or re.search(r'offsets_(3[4-7]\d\d|3840)\.h$', f):
        continue
    raw = open(f, encoding='utf-8', errors='surrogateescape', newline='').read()
    lines = raw.split('\n')
    out = list(lines)
    for i, ln in enumerate(lines):
        m = ARR.search(ln)
        if not m:
            continue
        arr = bytes(int(x, 16) for x in m.groups())
        am = ADDR.search(ln) or (ADDR.search(lines[i - 1]) if i else None)
        for j in range(i + 1, min(i + 5, len(lines))):  # 2026-11-30: an array declared BEFORE its address (mount_sync)
            if am:
                break
            am = ADDR.search(lines[j])
        if not am:
            continue
        new = int(am.group(2), 16)
        nb = p.NEW.rd(new, 5)
        if nb == arr:
            continue
        o = old_of(new)
        ob = p.OLD.rd(o, 5) if o is not None else b''
        rel = f[len(ROOT):]
        if ob != arr:
            print('?? %s:%d %s 0x%X: the array is not the 3840 bytes there either (%s / old %s / new %s)' % (
                rel, i + 1, am.group(1), new, arr.hex(' '), ob.hex(' '), nb.hex(' ')))
            continue
        txt = '{' + ', '.join('0x%02X' % x for x in nb) + '}'
        print('%s:%d %s 0x%X: %s -> %s (3840 at 0x%X)' % (rel, i + 1, am.group(1), new, arr.hex(' '), nb.hex(' '), o))
        out[i] = ln[:m.start()] + txt + ln[m.end():]
        changes += 1
    if apply and out != lines:
        open(f, 'w', encoding='utf-8', errors='surrogateescape', newline='').write('\n'.join(out))
print(changes, 'arrays', 'written' if apply else '(dry run)')
