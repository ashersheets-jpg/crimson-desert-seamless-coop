"""Literals in our two source trees that point into 3840's protected section (.text1 0x7ACB000..0x137DB000): the
values p84.py does not map (they need the k-th-call / pattern method of prot73.py)."""
import glob, os, re

ROOT = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/'
OLD_T = re.compile(r'offsets_(3424|3446|3460|3479|3527|3549|3576|3663|3840)\.h$')
hits = {}
for tree in ('upstream/cdmp-native/src', 'upstream/cd-coop-3446/src'):
    for f in glob.glob(ROOT + tree + '/**/*.*', recursive=True):
        f = f.replace(os.sep, '/')
        if not f.endswith(('.cpp', '.h')) or OLD_T.search(f):
            continue
        for i, line in enumerate(open(f, encoding='utf-8', errors='replace'), 1):
            code = line.split('//')[0]
            for m in re.finditer(r'\b0x([0-9A-Fa-f]{7,8})\b', code):
                v = int(m.group(1), 16)
                if 0x7ACB000 <= v < 0x137DB000:
                    hits.setdefault(v, []).append('%s:%d' % (f.split('/src/', 1)[1], i))
for v in sorted(hits):
    print('0x%X' % v, ' '.join(hits[v][:4]))
print(len(hits), 'values')
