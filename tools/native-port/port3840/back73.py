"""3840 code addresses -> the 3576 decomp: the 3840 function, its 3732 pair, its 3576 pair (both fmap pickles,
inverted), the same offset in the 3576 function, and the decomp name from build/decomp/functions.tsv.
  python back73.py <3840 rva hex> [<rva> ...]      (e.g. FreezeWatch samples' exe+RVA values)
Reads only the two fmap.pickle files and functions.tsv (no exe images)."""
import bisect
import os
import pickle
import sys

ROOT = 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/'


def load(path):
    A, B, PAIRS, HOW = pickle.load(open(path, 'rb'))
    inv = {j: i for i, j in PAIRS.items()}
    return A, B, inv, HOW


A63, B73, INV73, HOW73 = load(ROOT + 'port3840/fmap.pickle')   # A = 3732, B = 3840
A76, B63, INV63, HOW63 = load(ROOT + 'port3732/fmap.pickle')   # A = 3576, B = 3732
B73_BEGIN = [b for b, _ in B73]
B63_BEGIN = [b for b, _ in B63]

NAMES = {}
for line in open(ROOT + 'decomp/functions.tsv', encoding='utf-8', errors='replace'):
    parts = line.rstrip('\n').split('\t')
    if len(parts) >= 3 and parts[0].startswith('0x'):
        try:
            NAMES[int(parts[0], 16)] = (parts[2], int(parts[1]))
        except ValueError:
            pass
N_BEGIN = sorted(NAMES)


def find(begins, funcs, rva):
    i = bisect.bisect_right(begins, rva) - 1
    if i >= 0 and funcs[i][0] <= rva < funcs[i][1]:
        return i
    return None


def name76(rva):
    i = bisect.bisect_right(N_BEGIN, rva) - 1
    if i < 0:
        return '?'
    b = N_BEGIN[i]
    nm, size = NAMES[b]
    inside = rva < b + max(size, 1)
    return '%s+0x%X%s' % (nm, rva - b, '' if inside else ' (past its end)')


def back(rva):
    i = find(B73_BEGIN, B73, rva)
    if i is None:
        return '0x%X: not inside a 3840 function (.pdata)' % rva
    b73, e73 = B73[i]
    off = rva - b73
    j = INV73.get(i)
    if j is None:
        return '0x%X: 3840 fn 0x%X+0x%X, no 3732 pair' % (rva, b73, off)
    b63, e63 = A63[j]
    k = find(B63_BEGIN, B63, b63)
    if k is None or B63[k][0] != b63:
        return '0x%X: 3840 fn 0x%X+0x%X -> 3732 0x%X (not a 3732 function start in the 3576 map)' % (rva, b73, off, b63)
    m = INV63.get(k)
    if m is None:
        return '0x%X: 3840 fn 0x%X+0x%X -> 3732 0x%X, no 3576 pair' % (rva, b73, off, b63)
    b76, e76 = A76[m]
    sizes = (e73 - b73, e63 - b63, e76 - b76)
    same = '' if len(set(sizes)) == 1 else ' (sizes 3840/3732/3576 %d/%d/%d: offset approximate)' % sizes
    return '0x%X: 3840 fn 0x%X+0x%X -> 3576 FUN_14%07x (0x%X) +0x%X: %s%s' % (
        rva, b73, off, b76, b76, off, name76(b76 + off), same)


if __name__ == '__main__':
    for a in sys.argv[1:]:
        print(back(int(a.replace('exe+', ''), 16)))
