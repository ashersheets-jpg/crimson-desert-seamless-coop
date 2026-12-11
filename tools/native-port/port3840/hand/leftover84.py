"""After the hand apply: every literal the automatic map could not place (judge_native.txt / judge_layer.txt) that is
STILL in the source, by file and line, code or comment. The judge names only a literal's FIRST place; a second file
using the same address is how ui_pause.cpp's call slipped through. python hand/leftover84.py [native|layer]"""
import glob, os, re, sys

ROOT = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/'
tree = sys.argv[1] if len(sys.argv) > 1 else 'native'
judge = ROOT + 'build/port3840/judge_%s.txt' % tree
src = ROOT + ('upstream/cdmp-native/src' if tree == 'native' else 'upstream/cd-coop-3446/src')
old = set()
for line in open(judge, encoding='utf-8'):
    m = re.match(r'(\S+) 0x([0-9A-Fa-f]+) ', line)
    if m and m.group(1) not in ('kept', 'dropped'):
        old.add(int(m.group(2), 16))
hits = {}
for path in glob.glob(src + '/**/*.*', recursive=True):
    if not path.endswith(('.cpp', '.h')) or os.path.basename(path).startswith('offsets_3') and 'offsets_3840' not in path:
        continue
    for i, row in enumerate(open(path, encoding='utf-8', errors='replace')):
        cut = row.find('//')
        code = row if cut < 0 else row[:cut]
        for m in re.finditer(r'\b0x([0-9A-Fa-f]{5,8})\b', row):
            v = int(m.group(1), 16)
            if v in old:
                where = 'code' if m.start() < (cut if cut >= 0 else 10**9) else 'comment'
                if '"' in code[:m.start()] and code[:m.start()].count('"') % 2 == 1:
                    where = 'string'
                hits.setdefault(os.path.relpath(path, src).replace('\\', '/'), []).append((i + 1, v, where))
for f in sorted(hits):
    rows = hits[f]
    code = [r for r in rows if r[2] == 'code']
    print('%-48s %2d code, %2d text: %s' % (f, len(code), len(rows) - len(code),
                                             ' '.join('%d:0x%X' % (ln, v) for ln, v, w in code)[:150]))
