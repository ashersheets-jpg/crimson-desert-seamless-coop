"""cs165b (T23): which packets does the joined player's game send / get when it breaks a world object?
  python -I capwin.py <capture .log> <host native log>
The capture's file name carries its start (cdmp_packets.guest_YYYYMMDD-HHMMSS.log); its lines carry t = seconds since
the first packet. The host's AntiGrief "crime type 1 of the guest ... on 0xK" lines give the breaks' wall times and keys.
Prints: the packet names in the breaks' window vs. a window of the same length 30 s before; then every packet in the
window whose payload names one of the broken keys (little endian)."""
import collections
import re
import sys

cap, hostlog = sys.argv[1], sys.argv[2]
m = re.search(r'_(\d{8})-(\d{2})(\d{2})(\d{2})\.log$', cap)
start = int(m.group(2)) * 3600 + int(m.group(3)) * 60 + int(m.group(4))
CRIME = re.compile(r'^\[(\d\d):(\d\d):(\d\d)\.(\d{3})\].*AntiGrief: crime type 1 of the guest .* on 0x([0-9A-F]{8})')
breaks = []
for line in open(hostlog, encoding='utf-8', errors='replace'):
    c = CRIME.search(line)
    if c:
        t = int(c.group(1)) * 3600 + int(c.group(2)) * 60 + int(c.group(3)) + int(c.group(4)) / 1000.0
        breaks.append((t, c.group(5)))
if not breaks:
    print('no crime type 1 of the guest in', hostlog)
    sys.exit(0)
t0, t1 = breaks[0][0] - 2.0, breaks[-1][0] + 3.0
print('breaks: %d, %s .. %s, keys %s' % (len(breaks), breaks[0][0], breaks[-1][0], ' '.join(sorted({k for _, k in breaks}))))
LINE = re.compile(r'^\s*([0-9.]+) (C>S|S>C) (\S+)\s+(\d+) slot\s+-?\d+ len\s+(\d+)[^|]*\|(.*)$')
rows = []
for line in open(cap, encoding='utf-8', errors='replace'):
    r = LINE.match(line)
    if r:
        rows.append((start + float(r.group(1)), r.group(2), r.group(3), int(r.group(4)), int(r.group(5)), r.group(6)))
# the capture's clock: seconds since its FIRST packet, which may come a little after the file's name time; the first
# row's t is 0.000, so the offset error is the gap between the file's creation and the first packet (small).


def count(a, b):
    c = collections.Counter()
    for w, d, name, op, n, _ in rows:
        if a <= w <= b:
            c[(d, name, op)] += 1
    return c


win, base = count(t0, t1), count(t0 - 30, t1 - 30)
print('packets in the breaks window (%.1f s) vs. the same length 30 s before:' % (t1 - t0))
for (d, name, op), n in sorted(win.items(), key=lambda kv: (kv[0][0], -kv[1])):
    b = base.get((d, name, op), 0)
    print('   %s %-40s %5d  %4d  (before %d)%s' % (d, name, op, n, b, '  <-- NEW' if b == 0 else ''))
keys = {k for _, k in breaks}
needles = {k: ' '.join(k[i:i + 2] for i in (6, 4, 2, 0)) for k in keys}
print('packets in the window naming a broken key:')
shown = 0
for w, d, name, op, n, prev in rows:
    if not (t0 <= w <= t1):
        continue
    hit = [k for k, nd in needles.items() if nd in prev.upper()]
    if hit and shown < 40:
        shown += 1
        print('   %.3f %s %s %d len %d keys %s |%s' % (w - start, d, name, op, n, ','.join(hit), prev[:150]))
print('   (%d shown)' % shown)
