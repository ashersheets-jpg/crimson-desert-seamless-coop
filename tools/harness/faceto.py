"""Aim this copy's camera at a world point (x, z), from actpid: the step py:faceto:X,Z (actpid passes the game's pid
first). walkto.py's own aim (the camera forward read from memory, read only; mouse moves to turn), without walking.
Its window must be in front (actpid's steps have it there). 2026-11-21: talks in this game start with R while the
camera faces the person (the shop runs' face + sweep); the cabin talks never started with E (cs25 / cs44).
    python faceto.py <pid> X,Z      aim at the world point (x, z)
    python faceto.py <pid> RDX,DZ   aim at (own x + DX, own z + DZ): after a dev script "tpactor" (1 m east of the
                                    actor, +x), R-1,0 faces the actor"""
import os, sys, time
os.environ['CD_PID'] = sys.argv[1]
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'camwalk'))
import walkto  # noqa: E402  (reads CD_PID through live.py)

arg = sys.argv[2]
rel = arg.startswith('R')
parts = [float(v) for v in (arg[1:] if rel else arg).split(',')]
for _ in range(20):
    if walkto.cam_yaw() is not None:
        break
    time.sleep(0.3)
x0, _, z0 = walkto.pos()
tx, tz = (x0 + parts[0], z0 + parts[1]) if rel else (parts[0], parts[1])
gain = walkto.calibrate()
walkto.aim(tx, tz, gain)
x, _, z = walkto.pos()
print('faceto (%.1f, %.1f) from (%.1f, %.1f): camera yaw %s, gain %.2f' % (tx, tz, x, z, walkto.cam_yaw(), gain), flush=True)
