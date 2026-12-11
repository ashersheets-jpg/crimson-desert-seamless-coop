"""Test kit for B19 on by default (2026-12-02, before lootr_persist_on.py): with lootr_persist=1 every save of the
host's game writes coop_worlds\\with_127_0_0_1\\cdmp_lootr\\slotN.txt (0 shares too, lootr.cpp persist_write_slot), so
(1) coopworld.sh's checksums leave the mod's Lootr files out (they are not the game's world), and (2) every run that
does not keep the co-op slots (-KeepSlots, cs152's session 2) moves a Lootr folder a previous run left there to
build/native/<name>-cdmp_lootr-before (kept for looking), so no run restores another run's shares.
Run only when no game and no test runs."""
import pathlib

N = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\build\native")


def rep(path, old, new, count=1):
    with open(path, encoding="utf-8", newline="") as f:  # the file's own line ends kept
        s = f.read()
    if "\r\n" in s:
        old, new = old.replace("\n", "\r\n"), new.replace("\n", "\r\n")
    assert s.count(old) == count, (path.name, old, s.count(old))
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(s.replace(old, new))


rep(N / "coopworld.sh", "'user_engine_option_save.xml|/slot204/'", "'user_engine_option_save.xml|/slot204/|/cdmp_lootr/'",
    count=4)
rep(N / "twocopy.ps1", """Remove-Item "$bin\\cdmp.host.log", "$bin\\cdmp.guest.log" -ErrorAction SilentlyContinue
""", """Remove-Item "$bin\\cdmp.host.log", "$bin\\cdmp.guest.log" -ErrorAction SilentlyContinue
# 2026-12-02 (B19 on by default): the host's Lootr shares file of an earlier run's save goes out of the test world
# unless this run keeps the co-op slots (-KeepSlots: a second session of the same world, cs152).
$lootrDir = "$cd\\coop_worlds\\with_127_0_0_1\\cdmp_lootr"
if ((Test-Path $lootrDir) -and -not $KeepSlots) {
    $aside = "$here\\$Name-cdmp_lootr-before"
    if (Test-Path $aside) { Remove-Item $aside -Recurse -Force }
    Move-Item $lootrDir $aside
    "Lootr shares folder of an earlier run moved out of the test world to $aside"
}
""")
print("ok")
