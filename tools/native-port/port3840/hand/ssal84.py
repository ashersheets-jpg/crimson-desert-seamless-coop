"""ServerStartActionLogic (3732 0x2D73B60; 2976 0x2A78CA0): npc_action_probe's action entry and host_scene_diag's H1 /
H1b points (the NPC containment needs both: pp66-fresh "sondas entrada accion=false H1b=false"). Its only caller is
TrocTrStartActionReq's vf2. Find the vf2 in both builds by RTTI, its direct calls, and print the 3732 / 3840 callee
listings side by side up to 0x400 bytes."""
import struct, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p

IB = 0x140000000


def vtables(img, name):
    d = img.d
    want = ('.?AV%s@pa@@' % name).encode()
    out = []
    i = d.find(want)
    while i >= 0:
        td = None
        for n, va, vs, ro, rs, ch in img.secs:
            if ro <= i - 0x10 < ro + rs:
                td = va + i - 0x10 - ro
        if td:
            pat = struct.pack('<I', td)
            j = d.find(pat)
            while j >= 0:
                col = j - 0x0C
                if struct.unpack_from('<I', d, col)[0] == 1:
                    for n, va, vs, ro, rs, ch in img.secs:
                        if ro <= col < ro + rs:
                            colrva = va + col - ro
                            k = d.find(struct.pack('<Q', IB + colrva))
                            while k >= 0:
                                for n2, va2, vs2, ro2, rs2, ch2 in img.secs:
                                    if ro2 <= k < ro2 + rs2:
                                        out.append(va2 + k - ro2 + 8)
                                k = d.find(struct.pack('<Q', IB + colrva), k + 1)
                j = d.find(pat, j + 1)
        i = d.find(want, i + 1)
    return sorted(set(out))


def follow(img, a):
    """a jmp stub -> its target (once)."""
    ins = list(img.insns(a, 16))
    if ins and ins[0].mnemonic == 'jmp' and ins[0].op_str.startswith('0x'):
        return int(ins[0].op_str, 16)
    return a


def calls(img, a, n=0x800):
    out = []
    for x in img.insns(a, n):
        if x.mnemonic == 'call' and x.op_str.startswith('0x'):
            out.append((x.address, int(x.op_str, 16)))
        if x.mnemonic == 'ret' or x.mnemonic == 'int3':
            break
    return out


for name, img in (('3732', p.OLD), ('3840', p.NEW)):
    vts = vtables(img, 'TrocTrStartActionReq')
    print('==', name, 'vtables', ['%X' % v for v in vts])
    for vt in vts:
        f2 = struct.unpack('<Q', img.rd(vt + 16, 8))[0] - IB
        g = follow(img, f2)
        print('   vf2 %X -> %X; calls:' % (f2, g), ['%X->%X' % c for c in calls(img, g)][:20])
