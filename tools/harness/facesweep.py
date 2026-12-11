"""Aim this copy's camera at a world point, then sweep around it, holding a key at each angle, until the server takes
an interaction (walkto.py's --face / --sweep for actpid; tcB242 opened the Hernand butcher's shop and aw_route.sh found
"Try arm wrestling" this way on 3576, while cs75d's single aim at the butcher hit the bowl on her table: "Wide Bowl:
E Buy" had the focus, the R hold sent nothing).
    actpid step: py:facesweep:X,Z,FROM,TO,STEP[,VK[,HOLDMS[,WHO]]]
        degrees around the facing; VK 82 = R (default), HOLDMS 1500, WHO u2 (the joined player, default) or host
Stops at the first angle after which the host's native log (bin64\\cdmp.host.log) has a new "ShopProbe [2671] ...
<WHO> asked: requester" line (an interaction the server took, accepted or refused: it says which), or the game wrote
bin64\\shop_twin_open.flag (the joined player's own shop opened). Its window must be in front (actpid has it there);
prints one line per angle and the result to scan/steps.log."""
import math, os, sys, time
os.environ['CD_PID'] = sys.argv[1]
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'camwalk'))
import walkto  # noqa: E402  (reads CD_PID through live.py)

parts = sys.argv[2].split(',')
fx, fz, lo, hi, st = (float(v) for v in parts[:5])
vk = int(parts[5]) if len(parts) > 5 else 82
hold = (float(parts[6]) if len(parts) > 6 else 1500.0) / 1000.0
who = 'host' if len(parts) > 7 and parts[7] == 'host' else 'USER 2'
BIN = r'D:\SteamLibrary\steamapps\common\Crimson Desert\bin64'
flag = os.path.join(BIN, 'shop_twin_open.flag')
log = os.path.join(BIN, 'cdmp.host.log')
try:
    os.remove(flag)
except OSError:
    pass
try:
    log_at = os.path.getsize(log)
except OSError:
    log_at = None


def asked():
    """The first new '<who> asked: requester' line of the host's log since the last call, or None."""
    global log_at
    if log_at is None:
        return None
    try:
        with open(log, 'rb') as f:
            f.seek(log_at)
            data = f.read()
    except OSError:
        return None
    cut = data.rfind(b'\n')
    if cut < 0:
        return None
    log_at += cut + 1
    for line in data[:cut].decode('utf-8', 'replace').splitlines():
        if '%s asked: requester' % who in line and (who != 'host' or 'requester 0xA0100001' in line):
            return line[line.find('ShopProbe'):][:220]
    return None


for _ in range(20):
    if walkto.cam_yaw() is not None:
        break
    time.sleep(0.3)
gain = walkto.calibrate()
x, _, z = walkto.pos()
base = math.degrees(math.atan2(fx - x, fz - z))
print('facesweep: at (%.1f, %.1f), the point (%.1f, %.1f) at yaw %.0f, sweep %+.0f..%+.0f by %.0f, key %d held %.1f s, '
      'watching for "%s asked" (gain %.2f)' % (x, z, fx, fz, base, lo, hi, st, vk, hold, who, gain), flush=True)
asked()  # skip whatever came before the sweep
n, off, result = 0, lo, 'nothing taken by the server'
while off <= hi + 0.01:
    a = math.radians(base + off)
    walkto.aim(x + 3 * math.sin(a), z + 3 * math.cos(a), gain)
    time.sleep(0.4)
    walkto.key(vk, True)
    time.sleep(hold)
    walkto.key(vk, False)
    time.sleep(1.2)
    line = asked()
    why = line or ('the shop flag' if os.path.exists(flag) else '')
    print('facesweep %d: yaw %+.0f -> %s' % (n, off, why or 'nothing'), flush=True)
    if why:
        result = 'TAKEN at %+.0f: %s' % (off, why)
        break
    n += 1
    off += st
print('facesweep: %s' % result, flush=True)
