"""After cs152 passes both sessions (B19, Lootr shares kept across sessions): with "Items in the world" on Lootr (the
default), the host's native ini also gets lootr_persist=1, so a share the friend has not taken yet survives the host's
save and the next session. Apply only after cs152b shows "ARMED: the host loaded slot 0: 1 share(s)" and the joined
player's "got its own share" from the kept file."""
import pathlib
L = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cd-coop-3446\src\mod")
T = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cd-coop-3446\tests")


def rep(path, old, new):
    s = path.read_text(encoding="utf-8")
    assert s.count(old) == 1, (path.name, old)
    path.write_text(s.replace(old, new), encoding="utf-8")


rep(L / "net/native_mode_text.h", """        if (s.world_items_lootr) line("lootr=1");
""", """        // B19 (2026-12-02, cs152): a share the other player has not taken yet is written with the host's save
        // (cdmp_lootr\\slotN.txt beside the co-op world) and waits at its place in the next session.
        if (s.world_items_lootr) {
            line("lootr=1");
            line("lootr_persist=1");
        }
""")
rep(T / "tests.cpp", """    CHECK(has(ht, "lootr=1") && !has(gt, "lootr=1"));  // Lootr by default, the host's key
""", """    CHECK(has(ht, "lootr=1") && !has(gt, "lootr=1"));  // Lootr by default, the host's key
    CHECK(has(ht, "lootr_persist=1") && !has(gt, "lootr_persist=1"));  // B19: kept across sessions with it (cs152)
""")
print("ok")
