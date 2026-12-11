import re, struct, sys
sys.path.insert(0, 'C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840')
import portmap as p
exec(open('hand/ssal84.py').read().split("for name, img in")[0])
vts = vtables(p.NEW, 'ServerActorMoveSyncProcessor@gameServerScript')
print('vtables', ['%X' % v for v in vts])
vt = vts[0]
for k in range(10):
    f = struct.unpack('<Q', p.NEW.rd(vt + 8 * k, 8))[0] - 0x140000000
    print('slot %d %X -> %X' % (k, f, follow(p.NEW, f)))
