"""The ServerActorManager key map (guest_lifecycle.h kSamMap*: buckets +0x98 count, +0x9C size, +0xA8 bucket base, +0xB0
holders; buckets of 0x100 B {u32 n, n x {u32 index, u32 slot}}; holder +4 index, +8 actor; key & 0xFFFFF). Find the
game's find-by-key functions in both builds: code with `and r32, 0xfffff` and reads of [R+0x98] / [R+0xA8] / [R+0xB0]
within 40 instructions; print the 3732 ones and their 3840 pairs (fmap) with those reads."""
import bisect, re, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
import fmap


def scan(img, funcs, lo, hi, limit=12):
    begins = [b for b, e in funcs]
    found = []
    for fb, fe in funcs:
        if not (lo <= fb < hi) or fe - fb > 0x600:
            continue
        ins = list(img.insns(fb, fe - fb))
        txt = ['%s %s' % (x.mnemonic, x.op_str) for x in ins]
        has_and = any(re.match(r'and e\w\w?, 0xfffff$', t) for t in txt)
        if not has_and:
            continue
        reads = [t for t in txt if re.search(r'\+ 0x(98|9c|a8|b0)\]', t)]
        if len(reads) >= 3:
            found.append((fb, fe, reads[:8]))
            if len(found) >= limit:
                break
    return found


old = scan(p.OLD, fmap.A, 0x2900000, 0x2F00000)
for fb, fe, reads in old:
    i = fmap.func(fb)
    pair = fmap.PAIRS.get(i) if hasattr(fmap.PAIRS, 'get') else (fmap.PAIRS[i] if i is not None and i < len(fmap.PAIRS) else None)
    nb = fmap.B[pair] if pair is not None and pair >= 0 else None
    print('3732 %X..%X  %s' % (fb, fe, ' | '.join(reads)))
    if nb:
        ins = list(p.NEW.insns(nb[0], nb[1] - nb[0]))
        txt = ['%s %s' % (x.mnemonic, x.op_str) for x in ins]
        reads = [t for t in txt if re.search(r'\+ 0x(98|9c|a8|b0)\]', t)]
        print('3840 %X..%X  %s' % (nb[0], nb[1], ' | '.join(reads[:8])))
    else:
        print('3840 (no pair)')
