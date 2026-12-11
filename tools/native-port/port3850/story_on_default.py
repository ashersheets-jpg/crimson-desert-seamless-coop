"""After cs151 / cs151g (story_double_hide=2 on both games) pass: the owner's 2026-12-02 call, "Story scenes together" ON
by default once the doubled-NPC fix is proven. The story mode's native lines also turn the doubles hide on
(story_double_hide=2): the host's (user 2's own-scene copies hidden there) and, 12-02, the joined player's (the host's
copies beside its own hidden there)."""
import pathlib
L = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cd-coop-3446\src\mod")
T = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cd-coop-3446\tests")


def rep(path, old, new):
    s = path.read_text(encoding="utf-8")
    assert s.count(old) == 1, (path.name, old)
    path.write_text(s.replace(old, new), encoding="utf-8")


rep(L / "net/native_mode_text.h", """            line("story_gate=hold");
""", """            line("story_gate=hold");
            line("story_double_hide=2");  // a11 (2026-12-02): the story people a scene of the friend's own doubles
""")
rep(L / "net/native_mode_text.h", """                              "twin_extra=94FEA6AE", "twin_extra_chart=3"}) {
            line(k);
        }
""", """                              "twin_extra=94FEA6AE", "twin_extra_chart=3"}) {
            line(k);
        }
        // a11 (2026-12-02): with story scenes together, the host's story people standing beside this player's own
        // scenes' copies are hidden on this game (native story_double.h; the host hides the other copy on its own).
        if (s.story_together) line("story_double_hide=2");
""")
rep(T / "tests.cpp", """    CHECK(!has(native_mode_ini_text(gs), "story_gate=hold"));  // the host's keys only
""", """    CHECK(!has(native_mode_ini_text(gs), "story_gate=hold"));  // the host's keys only
    CHECK(has(hst, "story_double_hide=2") && has(native_mode_ini_text(gs), "story_double_hide=2"));  // a11, both games
    CHECK(!has(ht, "story_double_hide=2") && !has(gt, "story_double_hide=2"));  // only with story scenes together
""")
rep(L / "config.h", "    bool coop_story_together = false;",
    "    bool coop_story_together = true;  // 2026-12-02: on by default once the doubles fix passed (the owner)")
rep(L / "config.cpp", 'c.coop_story_together = read_uint(ini_path, L"coop", L"story_together", 0) != 0;',
    'c.coop_story_together = read_uint(ini_path, L"coop", L"story_together", 1) != 0;  // on by default (12-02)')
rep(L / "net/coop_lobby.cpp", "std::atomic<bool> g_story_together{false};  // [coop] story_together (experimental)",
    "std::atomic<bool> g_story_together{true};  // [coop] story_together (on by default since 2026-12-02)")
S = L / "settings_menu.cpp"
rep(S, """    {"Story scenes together (experimental)", "Saves & Story",
     "Experimental, the host's choice: each of you gets your own story scenes, and a scene waits until both of you "
     "are there; then both games play it together. Takes effect at the next co-op start."},""",
    """    {"Story scenes together", "Saves & Story",
     "The host's choice (on by default): each of you gets your own story scenes, and a scene waits until both of you "
     "are there; then both games play it together. Takes effect at the next co-op start."},""")
rep(S, 'g_items.push_back({"Story scenes together (experimental)", L"coop"',
    'g_items.push_back({"Story scenes together", L"coop"')
print("ok")
