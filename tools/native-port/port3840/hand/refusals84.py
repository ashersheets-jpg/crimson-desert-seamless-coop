"""After a live run on 3840: every hook / install / refusal line of the native and layer logs, compared with the same
step's last run on 3732 (LESSONS: a refusal that is new on the new build is a port gap). Lines are normalised
(timestamps, thread ids, hex numbers, counts) and printed when they occur in only one of the two runs.
   python hand/refusals84.py <old run name> <new run name>     e.g. pp65-fresh pp67-fresh"""
import os, re, sys

N = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/native/'
KEY = re.compile(r'REFUSED|refused|rechaz|not the expected|could not be installed|forced OFF|stays off|NOT hooked|'
                 r'not hooked|installed|hooked|sondas entrada|containment|contenci|MISMATCH|is not the', re.I)


def norm(line):
    line = re.sub(r'^\[[0-9:.]+\] (\w+) \[T\d+\] ', r'\1 ', line.rstrip())
    line = re.sub(r'0x[0-9A-Fa-f]+', '0x#', line)
    line = re.sub(r'\b\d+\b', '#', line)
    return line[:220]


def lines(run):
    out = {}
    for who in ('host', 'guest'):
        for kind in ('', 'coopplus.'):
            path = N + '%s.%s%s.log' % (run, kind, who)
            if not os.path.exists(path):
                continue
            for raw in open(path, encoding='utf-8', errors='replace'):
                if KEY.search(raw):
                    k = (who, kind or 'native.', norm(raw))
                    out[k] = out.get(k, 0) + 1
    return out


old, new = lines(sys.argv[1]), lines(sys.argv[2])
for title, a, b in (('ONLY ON THE NEW BUILD (%s)' % sys.argv[2], new, old), ('only on the old build (%s)' % sys.argv[1], old, new)):
    print('==', title)
    for k in sorted(a):
        if k not in b:
            print('  %-5s %-9s x%-3d %s' % (k[0], k[1], a[k], k[2]))
