"""Face one angle around a world point and hold a key there again and again until the server takes an interaction
(facesweep.py's test, one angle, repeated): for a talk the game may refuse for a while (cs167d: the inn table while two
NPCs wrestle at it).
    actpid step: py:retrytalk:X,Z,ANGLE,TRIES,EVERY_MS[,VK[,HOLDMS[,WHO]]]
Stops at the first try after which the host's native log has a new "<WHO> asked: requester" line (needs the native
shop_probe on) or the game wrote bin64\\shop_twin_open.flag. Prints one line per try and the result to scan/steps.log;
takes a screenshot-free approach (the caller's own shot steps follow)."""
import math, os, sys, time
os.environ['CD_PID'] = sys.argv[1]
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'camwalk'))
import walkto  # noqa: E402

parts = sys.argv[2].split(',')
fx, fz, ang = float(parts[0]), float(parts[1]), float(parts[2])
tries, every = int(parts[3]), float(parts[4]) / 1000.0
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
print('retrytalk: at (%.1f, %.1f), angle %+.0f from the point (%.1f, %.1f), %d tries every %.0f s, key %d held %.1f s, '
      'watching for "%s asked"' % (x, z, ang, fx, fz, tries, every, vk, hold, who), flush=True)
asked()
result = 'nothing taken by the server'
for n in range(tries):
    t0 = time.time()
    a = math.radians(base + ang)
    walkto.aim(x + 3 * math.sin(a), z + 3 * math.cos(a), gain)
    time.sleep(0.6)
    walkto.key(vk, True)
    time.sleep(hold)
    walkto.key(vk, False)
    time.sleep(1.2)
    line = asked()
    why = line or ('the shop flag' if os.path.exists(flag) else '')
    print('retrytalk %d (%s): %s' % (n, time.strftime('%H:%M:%S'), why or 'nothing'), flush=True)
    if why:
        result = 'TAKEN on try %d: %s' % (n, why)
        break
    rest = every - (time.time() - t0)
    if rest > 0 and n + 1 < tries:
        time.sleep(rest)
print('retrytalk: %s' % result, flush=True)
