# Port 1.0.0.3840 -> 1.0.0.3850 (2026-11-30): the working folder build/port3850 as a copy of build/port3840's tools
# (not their outputs), with the build pair moved on by one (3732 -> 3840 becomes 3840 -> 3850 in names and labels),
# and p85.py / p85_hand.py made from p84.py the way make_port3840.py made p84.py from p73.py.
import pathlib, re, shutil, sys

ROOT = pathlib.Path('C:/Users/asher/CrimsonDesert-SeamlessCoop')
src, dst = ROOT / 'build/port3840', ROOT / 'build/port3850'
if dst.exists():
    sys.exit('build/port3850 exists already')
dst.mkdir()
n = 0
for f in sorted(src.glob('*.py')):
    s = f.read_text(encoding='utf-8')
    # the newer number first, so that 3732 -> 3840 does not then become 3850
    s = s.replace('3840', '\0NEW\0').replace('3732', '3840').replace('\0NEW\0', '3850')
    (dst / f.name).write_text(s, encoding='utf-8')
    n += 1
print('copied', n, 'tools to build/port3850')

here = ROOT / 'tools/native-port'
p = (here / 'p84.py').read_text(encoding='utf-8')


def rep(a, b, cnt=1):
    global p
    assert p.count(a) == cnt, (a, p.count(a))
    p = p.replace(a, b)


rep("# Port 1.0.0.3732 -> 1.0.0.3840 (2026-11-26; made from p73.py by make_port3840.py) of BOTH trees",
    "# Port 1.0.0.3840 -> 1.0.0.3850 (2026-11-30; made from p84.py by make_port3850.py) of BOTH trees")
rep("sys.path.insert(0, ROOT + 'build/port3840')", "sys.path.insert(0, ROOT + 'build/port3850')")
rep("CODE_HI = 0x5618000              # 3732: the code section (0x1000 + 0x5617000) ends here (CHECK: section table)",
    "CODE_HI = 0x57A5000              # 3840: the code section (0x1000 + 0x57A4000) ends here (CHECK: section table)")
rep("DATA_HI = 0x7ACB000              # 3732: the copy protection's section (.text1) starts here",
    "DATA_HI = 0x7C78000              # 3840: the copy protection's section (.reloc) starts here")
rep("OLD_TABLES = re.compile(r'offsets_(3424|3446|3460|3479|3527|3549|3576|3663|3732)\\.h$')  # 3840: only offsets_3840.h",
    "OLD_TABLES = re.compile(r'offsets_(3424|3446|3460|3479|3527|3549|3576|3663|3732|3840)\\.h$')  # 3850: only offsets_3850.h")
rep("    import p84_hand  # OVERRIDES / SKIP decided by hand, kept apart so that this file stays the method\n    for t in TREES:\n        OVERRIDES[t].update(p84_hand.OVERRIDES.get(t, {}))\n        SKIP[t] |= p84_hand.SKIP.get(t, set())",
    "    import p85_hand  # OVERRIDES / SKIP decided by hand, kept apart so that this file stays the method\n    for t in TREES:\n        OVERRIDES[t].update(p85_hand.OVERRIDES.get(t, {}))\n        SKIP[t] |= p85_hand.SKIP.get(t, set())")
rep("build/native-port/map_3840_%s%s.json", "build/native-port/map_3850_%s%s.json")
rep("print('LEFT AS 3732 (no mapping):')", "print('LEFT AS 3840 (no mapping):')")
rep("listed bytes are not the 3732 bytes either", "listed bytes are not the 3840 bytes either")
if (here / 'p85.py').exists():
    sys.exit('p85.py exists already')
(here / 'p85.py').write_text(p, encoding='utf-8')
(here / 'p85_hand.py').write_text("# Hand decisions for p85.py (3840 -> 3850), with the evidence in a comment.\n"
                                  "OVERRIDES = {'native': {}, 'layer': {}}\nSKIP = {'native': set(), 'layer': set()}\n",
                                  encoding='utf-8')
print('p85.py, p85_hand.py made')
