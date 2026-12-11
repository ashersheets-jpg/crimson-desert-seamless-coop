"""Did 3840 change the layout of the messages our code builds or parses? For each message name: its TrocTr class's
vtable in both builds (RTTI), and every slot's function compared by shape (instructions with numbers masked). A slot
whose shape differs is listed; "same" means every slot's code is the same up to numbers.
   python msgshape84.py Name ..."""
import re, struct, sys
import portmap as p
import fmap

IB = 0x140000000


def vtables_of(img, name):
    """The vtable(s) whose COL names .?AVTrocTr<name>@pa@@."""
    want = ('.?AVTrocTr%s@pa@@' % name).encode()
    out = []
    for s in img.secs:
        if s[0] in ('.rdata', '.ecode') or True:
            pass
    # the type descriptor's name string, then its COL, then the vtable (vt - 8 holds the COL's address)
    i = img.d.find(want)
    while i >= 0:
        # the name is at td + 0x10
        td_off = i - 0x10
        td_rva = None
        for n, va, vs, ro, rs, ch in img.secs:
            if ro <= td_off < ro + rs:
                td_rva = va + td_off - ro
        if td_rva is not None:
            col_pat = struct.pack('<I', td_rva)
            j = img.d.find(col_pat)
            while j >= 0:
                # COL: sig(4) off(4) cd(4) td(4) chd(4) self(4) -> td at +0x0C
                col_off = j - 0x0C
                if struct.unpack_from('<I', img.d, col_off)[0] == 1:
                    col_rva = None
                    for n, va, vs, ro, rs, ch in img.secs:
                        if ro <= col_off < ro + rs:
                            col_rva = va + col_off - ro
                    if col_rva is not None:
                        k = img.d.find(struct.pack('<Q', IB + col_rva))
                        while k >= 0:
                            for n, va, vs, ro, rs, ch in img.secs:
                                if ro <= k < ro + rs:
                                    out.append(va + k - ro + 8)
                            k = img.d.find(struct.pack('<Q', IB + col_rva), k + 1)
                j = img.d.find(col_pat, j + 1)
        i = img.d.find(want, i + 1)
    return sorted(set(out))


def slot_fn(img, vt, k):
    return struct.unpack('<Q', img.rd(vt + 8 * k, 8))[0] - IB


def shape_fn(img, a, limit=0x600):
    out = []
    for ins in p.md.disasm(img.rd(a, limit), a):
        out.append((ins.mnemonic, re.sub(r'0x[0-9a-f]+', '#', ins.op_str)))
        if ins.mnemonic in ('ret', 'int3') or (ins.mnemonic == 'jmp' and len(out) > 2):
            break
    return out


for name in sys.argv[1:]:
    vo, vn = vtables_of(p.OLD, name), vtables_of(p.NEW, name)
    if len(vo) != 1 or len(vn) != 1:
        print('%-44s vtables old %s new %s' % (name, [hex(x) for x in vo], [hex(x) for x in vn]))
        continue
    diffs = []
    for k in range(8):
        fo, fnn = slot_fn(p.OLD, vo[0], k), slot_fn(p.NEW, vn[0], k)
        if not (0x1000 <= fo < 0x14000000 and 0x1000 <= fnn < 0x14000000):
            break
        so, sn = shape_fn(p.OLD, fo), shape_fn(p.NEW, fnn)
        if so != sn:
            diffs.append('slot %d (%X -> %X: %d vs %d instructions)' % (k, fo, fnn, len(so), len(sn)))
    print('%-44s %s' % (name, 'same' if not diffs else 'DIFFERS: ' + '; '.join(diffs)))
