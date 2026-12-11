"""cs169 (2026-12-04, B19): put THIS copy beside the NPC the HOST's talk just made protected. Waits (up to TIMEOUT s) for
a new line "AntiGrief: NPC 0xK is protected: the host interacts with it" in the host's native log (bin64\\cdmp.host.log),
then writes "tpactor K" (1 m east, +x, of that actor) into this copy's dev script file and runs it the way actpid's pad
step does (Ctrl+Shift+F6). Then a step py:faceto:R-1,0 faces the NPC. Its window must be in front (actpid has it there).
    actpid step: py:protactor:SCRIPT,TIMEOUT     SCRIPT = the file name in build\\native\\scan (this copy's [dev] script);
                                                 NO '_' in it: actpid splits its steps on '_' (cs169 lost its arg so)
Prints the key it found (or that none came) for scan/steps.log."""
import os, re, sys, time
os.environ['CD_PID'] = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, 'camwalk'))
import walkto  # noqa: E402  (reads CD_PID through live.py)

name, _, timeout = sys.argv[2].partition(',')
timeout = float(timeout or 120)
script = os.path.join(HERE, 'scan', name)
log = r'D:\SteamLibrary\steamapps\common\Crimson Desert\bin64\cdmp.host.log'
PROT = re.compile(r'AntiGrief: NPC 0x([0-9A-F]{8}) is protected: the host interacts with it')

key = None
end = time.time() + timeout
while time.time() < end and key is None:
    try:
        with open(log, 'rb') as f:
            for line in f.read().decode('utf-8', 'replace').splitlines():
                m = PROT.search(line)
                if m:
                    key = m.group(1)  # the newest one wins (keep reading)
    except OSError:
        pass
    if key is None:
        time.sleep(1.0)
if key is None:
    print('protactor: no "is protected" line in the host\'s log within %.0f s' % timeout, flush=True)
    sys.exit(0)
with open(script, 'w', encoding='ascii') as f:
    f.write('tpactor %s\nwait 2000\n' % key)
for vk in (0x11, 0x10, 0x75):
    walkto.key(vk, True)
time.sleep(0.09)
for vk in (0x75, 0x10, 0x11):
    walkto.key(vk, False)
time.sleep(3.0)
x, _, z = walkto.pos()
print('protactor: the host\'s protected NPC 0x%s; this copy sent beside it (now at %.1f, %.1f)' % (key, x, z), flush=True)
