# Port 1.0.0.3850 -> 1.0.0.4014 (patch 2.07.00, 2026-12-11): MEASURE ONLY. Makes the working folder build/port4014
# as a copy of build/port3850's tools (not their outputs) with the build pair moved on (3840 -> 3850 becomes
# 3850 -> 4014). The developer stopped here: no p86.py was made. To do the port, continue as make_port3850.py does
# (make p86.py / p86_hand.py from p85.py with the new section limits) and follow docs/research/port-3840.md.
import pathlib, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
src, dst = ROOT / 'build/port3850', ROOT / 'build/port4014'
if dst.exists():
    sys.exit('build/port4014 exists already')
dst.mkdir()
n = 0
for f in sorted(src.glob('*.py')):
    s = f.read_text(encoding='utf-8')
    s = s.replace('3850', '\0NEW\0').replace('3840', '3850').replace('\0NEW\0', '4014')
    (dst / f.name).write_text(s, encoding='utf-8')
    n += 1
print('copied', n, 'tools to build/port4014')
