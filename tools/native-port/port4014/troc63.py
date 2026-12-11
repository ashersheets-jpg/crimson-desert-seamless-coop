"""Troc opcode table (name -> u16) of 3549 vs 3850, read statically like tools/native-port/troc49.py."""
import csv, re, struct
import portmap as p
IB = 0x140000000
def table(img, begin, end):
    def rtti(vt):
        try:
            col = struct.unpack('<Q', img.rd(vt - 8, 8))[0] - IB
            td = struct.unpack('<I', img.rd(col + 12, 4))[0]
            raw = img.rd(td + 0x10, 200).split(b'\0')[0].decode('ascii', 'replace')
        except Exception:
            return None
        m = re.match(r'\.\?AVTrocTr(\w+?)@pa@@', raw)
        return m.group(1) if m else None
    out = {}
    pat = re.compile(rb'\x48\x8D([\x05\x0D\x15\x1D\x35\x3D])(....)\x48\x89(\1)(....)', re.S)
    for _n, va, vs, ro, rs, _c in img.code:
        blob = img.d[ro:ro + min(vs, rs)]
        for m in pat.finditer(blob):
            a = va + m.start()
            vt = a + 7 + struct.unpack('<i', m.group(2))[0]
            st_at = va + m.start(3) - 2
            inst = st_at + 7 + struct.unpack('<i', m.group(4))[0]
            if not (begin <= inst < end): continue
            name = rtti(vt)
            if not name: continue
            op = struct.unpack('<H', img.rd(inst + 0x0C, 2))[0]
            out.setdefault(name, op)
    return out
# 2026-11-26 (4014): the static TrocTr objects lie in the writable data section, which moved (3850 '.xtls'
# 0x6D5C000 +0x872000; 4014 '.bss' 0x6F00000 +0x875000): the whole writable section of each build is scanned.
def writable(img):
    return [(va, va + vs) for _n, va, vs, _ro, _rs, ch in img.secs if ch & 0x80000000 and not ch & 0x20000000]
wo, wn = writable(p.OLD)[0], writable(p.NEW)[0]
print('writable data: old %X..%X new %X..%X' % (wo + wn))
old = table(p.OLD, *wo)
new = {}
for _r in [(0x57F6000, 0x7743000)]:  # 4014: every data section between the code and the protection
    for _k, _v in table(p.NEW, *_r).items(): new.setdefault(_k, _v)
print('new writable sections', ['%X..%X' % r for r in writable(p.NEW)])
both = [n for n in old if n in new]
same = [n for n in both if old[n] == new[n]]
print('3850', len(old), '4014', len(new), 'both', len(both), 'same id', len(same), 'new-only', sorted(set(new) - set(old))[:20], 'gone', sorted(set(old) - set(new))[:20])
with open('troc_3850_4014.csv', 'w', newline='') as f:
    w = csv.writer(f); w.writerow(['name', 'id_3850', 'id_4014'])
    for n in sorted(set(old) | set(new)): w.writerow([n, old.get(n, ''), new.get(n, '')])
for n in ('SetFieldTimeReq','SetFieldTimeAck','ActorLoadDataAck','RemoveActorAck','MoveActorReq','MoveActorAck','StartActionReq','StartActionAck','RotateActorReq','RotateActorAck','UpdateWallUpDataAck','UnequipItemAck','OtherEquipItemAck','OtherUnequipItemAck','CreateOrChangePinMarkerAck','RemovePinMarkerAck','ChangeDockingSocketByFrameEventAck','RemoteCatchResultAck','UpdateOnDemandGimmickAck'):
    print('%-36s %5s -> %5s' % (n, old.get(n), new.get(n)))

chg = [(n, old[n], new[n]) for n in both if old[n] != new[n]]
print('changed ids:', len(chg), chg[:30])
import json
json.dump({'old': old, 'new': new}, open('troc_3850_4014.json', 'w'))
print('max old', max(old.values()), 'max new', max(new.values()))
