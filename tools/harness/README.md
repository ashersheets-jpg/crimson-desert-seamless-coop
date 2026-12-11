# The two-copy test harness (reference copies)

These are the scripts every test of the shared world was run with: two copies of Crimson Desert on one PC, a host and
a guest, driven through the title menu into the shared world, with keys, pad input and dev scripts, screenshots, the
four logs collected, and the player's real saves and real install checked afterwards.

**How to use them: read section "The test harness" of [`HANDOFF.md`](../../HANDOFF.md)** (its source is
`docs/handoff/50-test-harness.md`). It explains every switch, the release checklist and the safety rules.

What you must know before running anything here:

- They are **copies**. During development they lived in the git-ignored `build/` folder, and they still expect to:
  `tools/prepost.sh` looks for them in `<repo>/build/native/` (`run_keep.sh`, `twocopy.sh`, `twocopy.ps1`,
  `actpid.ps1`, the Python helpers, `camwalk/`), `build/port3479/` (`test_guard.sh`, `savecheck.sh`),
  `build/port3460/shot.ps1` and `build/scratch-keep/run_pp.sh`. Copy each folder here back to that place, or change
  the paths.
- They carry **absolute paths of the developer's PC** (the repository under `C:\Users\...`, the game under
  `D:\SteamLibrary\...`) and the text `STEAM_ACCOUNT_ID` where the developer's Steam account folder number stood
  (the folder name under `%LOCALAPPDATA%\Pearl Abyss\CD\save`). Replace all three with your own.
- They need **test saves** (`build/test-saves/slot103-<variant>/`) and a **test co-op world**, which are copies of
  the developer's own saves and are not published. Make your own; several checklist steps assume places and quests
  of those saves (the handoff section says which).
- `examples/` holds three real test scripts: `cs168.sh` (a 50-minute travel session), `cs169.sh` and a chain.
- Safety: the harness sets the player's installed mod files aside and puts them back, redirects every save the test
  copies write, and compares the real save folder afterwards ("SAVES OK", "user install restored: 5/5 OK"). Do not
  remove those steps.

Credit is required if you use these tools: "Asher Sheets and his Discord playtester team" (`NOTICE.md`).
