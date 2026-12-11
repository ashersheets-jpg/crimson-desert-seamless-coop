"""After cs154a (B04 shared knowledge, 2026-12-02): the host's test learn of 0x0F9A was GRANTED to the joined player
through the game's own learn entry, its echo "already had it", faults 0. The host's native lines get knowledge_grant=1
(the native's install check still refuses it on code it does not expect)."""
import pathlib
L = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cd-coop-3446\src\mod")
T = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cd-coop-3446\tests")


def rep(path, old, new):
    s = path.read_text(encoding="utf-8")
    assert s.count(old) == 1, (path.name, old)
    path.write_text(s.replace(old, new), encoding="utf-8")


rep(L / "net/native_mode_text.h", """                              "level_state_share=1"}) {
""", """                              "level_state_share=1",
                              // B04 (2026-12-02, cs154a): a knowledge one player's character learns on the host's
                              // server is learned by the other's too, through the game's own learn entry (never twice).
                              "knowledge_grant=1"}) {
""")
rep(T / "tests.cpp", """    CHECK(has(ht, "lootr=1") && !has(gt, "lootr=1"));  // Lootr by default, the host's key
""", """    CHECK(has(ht, "knowledge_grant=1") && !has(gt, "knowledge_grant=1"));  // B04: shared knowledge (cs154a)
    CHECK(has(ht, "lootr=1") && !has(gt, "lootr=1"));  // Lootr by default, the host's key
""")
print("ok")
