"""Message numbers 3850 -> 4014 WITHOUT class names.

4014 no longer has the RTTI names of the game's classes (15,188 ".?AV" names in 3850, 1,644 in 4014; none of the
1,193 "TrocTr<Message>" names), so troc63.py finds nothing in the new exe. Here a message is followed by its code:
  old exe: name -> static object (vtable, number at +0x0C) as troc63.py reads it
  old vtable slots 0..5 -> the functions they point to -> fmap.pair() -> the same functions in the new exe
  new exe: every static object built the same way (lea vtable; mov [object], vtable) -> its vtable's slots
  a new object whose vtable has one of the paired functions in the SAME slot is the same message; votes are counted.
Writes troc_3850_4014.csv (name, old id, new id, votes, runner-up votes). Rows with few votes or a close runner-up
need a look by hand. Measure only: nothing was ported with it.
"""
import csv, re, struct, sys
from collections import Counter, defaultdict

import portmap as p
import fmap

IB = 0x140000000
PAT = re.compile(rb'\x48\x8D([\x05\x0D\x15\x1D\x35\x3D])(....)\x48\x89(\1)(....)', re.S)
SLOTS = 6


def rtti(img, vt):
    try:
        col = struct.unpack('<Q', img.rd(vt - 8, 8))[0] - IB
        td = struct.unpack('<I', img.rd(col + 12, 4))[0]
        raw = img.rd(td + 0x10, 200).split(b'\0')[0].decode('ascii', 'replace')
    except Exception:
        return None
    m = re.match(r'\.\?AVTrocTr(\w+?)@pa@@', raw)
    return m.group(1) if m else None


def objects(img, lo, hi):
    """(vtable rva, object rva) of every 'lea r, [vtable]; mov [object], r' whose object lies in lo..hi"""
    out = []
    for _n, va, vs, ro, rs, _c in img.code:
        blob = img.d[ro:ro + min(vs, rs)]
        for m in PAT.finditer(blob):
            a = va + m.start()
            vt = a + 7 + struct.unpack('<i', m.group(2))[0]
            inst = va + m.start(3) - 2 + 7 + struct.unpack('<i', m.group(4))[0]
            if lo <= inst < hi:
                out.append((vt, inst))
    return out


def slots(img, vt):
    try:
        return [struct.unpack('<Q', img.rd(vt + 8 * i, 8))[0] - IB for i in range(SLOTS)]
    except Exception:
        return []


old = {}
for vt, inst in objects(p.OLD, 0x6F00000, 0x7A57000):          # 3850: '.trace' + '.bss'
    n = rtti(p.OLD, vt)
    if n and n not in old:
        old[n] = (vt, struct.unpack('<H', p.OLD.rd(inst + 0x0C, 2))[0])
print('3850 messages', len(old))

index = defaultdict(list)                                        # (slot, new function) -> new objects
newobj = {}
for vt, inst in objects(p.NEW, 0x57F6000, 0x7743000):            # 4014: every data section before the protection
    try:
        op = struct.unpack('<H', p.NEW.rd(inst + 0x0C, 2))[0]
    except Exception:
        continue
    newobj[inst] = (vt, op)
    for i, f in enumerate(slots(p.NEW, vt)):
        index[(i, f)].append(inst)
print('4014 static objects built the same way', len(newobj))

rows, found, changed, weak = [], 0, 0, 0
for name in sorted(old):
    vt, op = old[name]
    votes = Counter()
    for i, f in enumerate(slots(p.OLD, vt)):
        pr = fmap.pair(f) if 0 < f < 0x57A5000 else None
        if not pr or pr[1] != f:
            continue
        cands = index.get((i, pr[0]), [])
        if len(cands) <= 3:                                       # a function shared by many messages says nothing
            for c in cands:
                votes[c] += 1
    best = votes.most_common(2)
    if not best:
        rows.append((name, op, '', 0, 0))
        continue
    inst, v = best[0]
    v2 = best[1][1] if len(best) > 1 else 0
    nop = newobj[inst][1]
    rows.append((name, op, nop, v, v2))
    found += 1
    changed += nop != op
    weak += (v < 2 or v2 >= v)
with open('troc_3850_4014.csv', 'w', newline='') as f:
    w = csv.writer(f)
    w.writerow(['name', 'id_3850', 'id_4014', 'votes', 'runner_up'])
    w.writerows(rows)
print('found', found, 'of', len(old), '| number changed', changed, '| weak (1 vote or a tie)', weak)
dup = Counter(r[2] for r in rows if r[2] != '')
print('new numbers given to more than one name', sum(1 for k, v in dup.items() if v > 1))
for n in ('MoveActorReq', 'MoveActorAck', 'StartActionReq', 'DoFrameEventReq', 'ActorLoadDataAck', 'MoveFieldCompleteReq'):
    r = [x for x in rows if x[0] == n]
    print('  %-24s %s' % (n, r[0][1:] if r else None))
