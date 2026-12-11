"""The docs for story_on_default.py (apply both only after cs151g1 / cs151g2 pass): "Story scenes together" on by
default (the owner's 2026-12-02 call), the doubled story people hidden on each game (a11)."""
import pathlib
R = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop")


def rep(path, old, new):
    s = path.read_text(encoding="utf-8")
    assert s.count(old) == 1, (path.name, old)
    path.write_text(s.replace(old, new), encoding="utf-8")


K = R / "kit/coopplus/README-shared-world.txt"
rep(K, """  does it. Optional: "Story scenes together (experimental)" (a story scene
  waits until both of you are there and both press, then each game plays it).""",
    """  does it. "Story scenes together" (on by default): a story scene waits until both
  of you are there and both press, then each game plays it.""")
rep(K, "- Saves & Story: Shared quest credit; Story scenes together (experimental); My",
    "- Saves & Story: Shared quest credit; Story scenes together; My")

F = R / "docs/release/FEATURES.md"
rep(F, "| Story scenes together: a story scene waits for both, then each game plays it | Experimental option: the first "
       "scene of a step works; scenes that start from a talk do not wait yet |",
    "| Story scenes together: a story scene waits for both, then each game plays it | On by default (2026-12-02): the "
    "first scene of a step works and each story person stands once on each screen (cs151g); scenes that start from a "
    "talk do not wait yet |")

C = R / "CHANGELOG.md"
rep(C, """- **Story scenes together: the doubled story people** (a11; off until proven, then the story mode on by default):""",
    """- **Story scenes together is on by default, without the doubled story people** (a11, the owner's call):""")

D = R / "docs/release/shared-world-playtest/download-next-draft.txt"
rep(D, "- **Shared quest credit is now on by default**",
    "- **Story scenes together is now on by default**: a story scene waits until both of you are there and both press, "
    "and each story person now stands once on each screen (before, some showed twice). Co-op Settings > Saves & Story "
    "to turn it off.\n- **Shared quest credit is now on by default**")
rep(D, "; story scenes together (experimental, off by default) shows some story people twice: being fixed.", ".")
print("ok")
