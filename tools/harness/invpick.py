"""Find an item in the open inventory by its icon and USE it (2026-12-04, cs155d; P1 "a tree the guest cuts down is
duplicated for the host"). cs155c: the cursor (SetCursorPos) works in the inventory (the hover tooltip shows) and a
left click only SELECTS the item; the key bar then shows "Space Use". The bag's order is not the same from run to run
(cs166b 66 items, cs155c 69), so the item is found by its icon: TPL is a half-size cut-out (36 x 36 px of an actpid
shot, which is the screen at half size) matched over the bag's part of this window's picture at half size.
    actpid step: py:invpick:PREFIX,TPL[,SPACEMS]
      PREFIX: shot names; TPL: the template file in build\\native\\scan; SPACEMS: how long Space is held (default 200). NO "_" in any argument (actpid splits steps on "_").
    python invpick.py --test SHOT TPL      the matcher alone on an actpid shot (prints the best cell and its score)
Steps: I (the inventory), 3 s, shot <PREFIX>-open; the match (best and second-best score); the cursor on it, shot
<PREFIX>-hover; a left click (select), shot <PREFIX>-sel; Space held SPACEMS, shots <PREFIX>-use1 / -use2; Esc,
shot <PREFIX>-closed. No match below the limit: Esc and stop. Its window must be in front (actpid has it there)."""
import os, sys, time
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
LIMIT = 12.0  # mean absolute difference (0-255) above which nothing counts as found; the best must also be under
# 0.6 x the second best: the other bag cells score ~11 against the axe (cs155c / cs166b shots), the axe itself 0.0


def found(s1, s2):
    return s1 <= LIMIT and s1 < 0.6 * s2
BAG = (630, 95, 940, 475)  # the bag's part of a half-size picture (x0, y0, x1, y1), generous for the window border


def find(img, tpl):
    """Best (x, y, score) and second best score at least 20 px away, of tpl in img's BAG part (half-size pictures)."""
    a = np.asarray(img.convert('L'), dtype=np.float32)
    t = np.asarray(tpl.convert('L'), dtype=np.float32)
    th, tw = t.shape
    x0, y0, x1, y1 = BAG
    region = a[y0:y1, x0:x1]
    best = []
    for y in range(0, region.shape[0] - th):
        strip = region[y:y + th]
        win = np.lib.stride_tricks.sliding_window_view(strip, (th, tw))[0]  # (positions, th, tw)
        d = np.abs(win - t).mean(axis=(1, 2))
        x = int(d.argmin())
        best.append((float(d[x]), x0 + x, y0 + y))
    best.sort()
    s1, bx, by = best[0]
    s2 = next((s for s, x, y in best[1:] if abs(x - bx) > 20 or abs(y - by) > 20), 999.0)
    return bx, by, s1, s2


if len(sys.argv) > 1 and sys.argv[1] == '--test':
    img = Image.open(sys.argv[2]).convert('RGB')
    tpl = Image.open(sys.argv[3]).convert('RGB')
    bx, by, s1, s2 = find(img, tpl)
    print('invpick test: best at (%d, %d) (centre %d, %d), score %.1f, second %.1f, %s'
          % (bx, by, bx + tpl.size[0] // 2, by + tpl.size[1] // 2, s1, s2, 'FOUND' if found(s1, s2) else 'none'))
    sys.exit(0)

os.environ['CD_PID'] = sys.argv[1]
sys.path.insert(0, os.path.join(HERE, 'camwalk'))
import walkto  # noqa: E402  (reads CD_PID through live.py)
import ctypes  # noqa: E402
import ctypes.wintypes as wt  # noqa: E402

parts = sys.argv[2].split(',')
prefix, tpl_name = parts[0], parts[1]
space_ms = int(parts[2]) if len(parts) > 2 and parts[2] else 200
SHOTS = os.path.join(HERE, 'shots')
u32 = ctypes.windll.user32


def snap(name):
    p = os.path.join(SHOTS, '%s-%s.png' % (prefix, name))
    walkto.shot(h, p)
    return p


def tap(vk, ms):
    walkto.key(vk, True)
    time.sleep(ms / 1000.0)
    walkto.key(vk, False)


h = walkto.focus()
time.sleep(0.4)
tpl = Image.open(os.path.join(HERE, 'scan', tpl_name)).convert('RGB')
tap(0x49, 150)  # I
time.sleep(3.0)
p = snap('open')
full = Image.open(p).convert('RGB')
half = full.resize((full.size[0] // 2, full.size[1] // 2))
bx, by, s1, s2 = find(half, tpl)
cx, cy = bx + tpl.size[0] // 2, by + tpl.size[1] // 2
r = wt.RECT()
u32.GetWindowRect(h, ctypes.byref(r))
print('invpick: %s best at half (%d, %d), score %.1f (second %.1f); window at (%d, %d)'
      % (tpl_name, cx, cy, s1, s2, r.left, r.top), flush=True)
if not found(s1, s2):
    print('invpick: NOT FOUND (limit %.0f, best under 0.6 x second): Esc, nothing used' % LIMIT, flush=True)
    tap(0x1B, 150)
    sys.exit(0)
u32.SetCursorPos(r.left + 2 * cx, r.top + 2 * cy)
time.sleep(1.2)
snap('hover')
u32.mouse_event(2, 0, 0, 0, 0)
time.sleep(0.09)
u32.mouse_event(4, 0, 0, 0, 0)
time.sleep(1.2)
snap('sel')
tap(0x20, space_ms)  # Space: "Use"
time.sleep(1.2)
snap('use1')
time.sleep(2.0)
snap('use2')
tap(0x1B, 150)  # Esc
time.sleep(2.5)
snap('closed')
print('invpick: the cursor on (%d, %d), clicked, Space %d ms, Esc' % (r.left + 2 * cx, r.top + 2 * cy, space_ms), flush=True)
