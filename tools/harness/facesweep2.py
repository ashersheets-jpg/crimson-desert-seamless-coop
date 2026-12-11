"""facesweep.py with a camera tilt: at each angle the key is held at the camera's own pitch, then once more with the
camera tilted up (mouse up by TILT units, back down after), until the server takes an interaction. cs75e
(2026-11-21): a sweep -40..+40 around the Hernand butcher kept "Wide Bowl: E Buy" (an item on her counter) in focus at
every angle, and her "R Shop" never came; looking up over the counter at her is the try.
    actpid step: py:facesweep2:X,Z,FROM,TO,STEP,VK,HOLDMS,WHO,TILT
        degrees around the facing; VK 82 = R; HOLDMS 1500; WHO u2 (the joined player) or host; TILT mouse units (~60)
Stops at the first try after which the host's native log (bin64\\cdmp.host.log) has a new "ShopProbe [2671] ...
<WHO> asked: requester" line, or the game wrote bin64\\shop_twin_open.flag. Its window must be in front (actpid has it
there); one line per try to scan/steps.log."""
import ctypes, math, os, sys, time
os.environ['CD_PID'] = sys.argv[1]
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'camwalk'))
import walkto  # noqa: E402  (reads CD_PID through live.py)

parts = sys.argv[2].split(',')
fx, fz, lo, hi, st = (float(v) for v in parts[:5])
vk = int(parts[5]) if len(parts) > 5 else 82
hold = (float(parts[6]) if len(parts) > 6 else 1500.0) / 1000.0
who = 'host' if len(parts) > 7 and parts[7] == 'host' else 'USER 2'
tilt = int(float(parts[8])) if len(parts) > 8 else 60
BIN = r'D:\SteamLibrary\steamapps\common\Crimson Desert\bin64'
flag = os.path.join(BIN, 'shop_twin_open.flag')
log = os.path.join(BIN, 'cdmp.host.log')
u32 = ctypes.windll.user32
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


def pitch(dy):
    steps = max(1, abs(dy) // 15)
    for _ in range(steps):
        u32.mouse_event(1, 0, int(dy / steps), 0, 0)
        time.sleep(0.01)


def press():
    walkto.key(vk, True)
    time.sleep(hold)
    walkto.key(vk, False)
    time.sleep(1.2)
    return asked() or ('the shop flag' if os.path.exists(flag) else '')


for _ in range(20):
    if walkto.cam_yaw() is not None:
        break
    time.sleep(0.3)
gain = walkto.calibrate()
x, _, z = walkto.pos()
base = math.degrees(math.atan2(fx - x, fz - z))
print('facesweep2: at (%.1f, %.1f), the point (%.1f, %.1f) at yaw %.0f, sweep %+.0f..%+.0f by %.0f, key %d held %.1f s, '
      'tilt %d, watching for "%s asked" (gain %.2f)' % (x, z, fx, fz, base, lo, hi, st, vk, hold, tilt, who, gain),
      flush=True)
asked()  # skip whatever came before the sweep
n, off, result = 0, lo, 'nothing taken by the server'
while off <= hi + 0.01:
    a = math.radians(base + off)
    walkto.aim(x + 3 * math.sin(a), z + 3 * math.cos(a), gain)
    time.sleep(0.4)
    why = press()
    how = 'level'
    if not why and tilt:
        pitch(-tilt)  # mouse up: the camera looks up
        time.sleep(0.4)
        why = press()
        how = 'tilted up'
        if not why:
            pitch(tilt)
            time.sleep(0.3)
    print('facesweep2 %d: yaw %+.0f -> %s' % (n, off, ('%s: %s' % (how, why)) if why else 'nothing'), flush=True)
    if why:
        result = 'TAKEN at %+.0f (%s): %s' % (off, how, why)
        break
    n += 1
    off += st
print('facesweep2: %s' % result, flush=True)
