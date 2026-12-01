# Port 3840 -> 3850 (2026-11-30): the installer's game check and the READMEs' game version. ONE SHOT (asserts).
import pathlib

R = pathlib.Path('C:/Users/asher/CrimsonDesert-SeamlessCoop')


def sub(rel, pairs):
    p = R / rel
    s = p.read_bytes().decode('utf-8')
    for a, b in pairs:
        assert s.count(a) == 1, (rel, a, s.count(a))
        s = s.replace(a, b)
    p.write_bytes(s.encode('utf-8'))
    print('  ', rel)


sub('kit/coopplus/install.ps1', [
    ("$expectedExeVersion = '1.0.0.3840'", "$expectedExeVersion = '1.0.0.3850'"),
    ("$expectedExeStamp = 0x6B07E5E9   # the PE build stamp of 1.0.0.3840 (3732: 0x6AFDC0CF, 3663: 0x6AF5D198)",
     "$expectedExeStamp = 0x6B0D18E9   # the PE build stamp of 1.0.0.3850 (3840: 0x6B07E5E9, 3732: 0x6AFDC0CF)"),
    ("$expectedExeImage = 0x13D05000   # its SizeOfImage (3732: 0x13C7E000, 3663: 0x144E9000)",
     "$expectedExeImage = 0x142F3000   # its SizeOfImage (3840: 0x13D05000, 3732: 0x13C7E000)"),
])
for f in ('kit/coopplus/README.txt', 'kit/coopplus/README-shared-world.txt'):
    sub(f, [('game version 1.0.0.3840 (the current', 'game version 1.0.0.3850 (the current')])
sub('README.md', [('joined from the title screen, for game build 1.0.0.3840.', 'joined from the title screen, for game build 1.0.0.3850.')])
print('kit and READMEs: 1.0.0.3850')
