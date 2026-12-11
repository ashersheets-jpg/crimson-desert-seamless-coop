# 50 - The test harness: two copies of the game on one PC

How this project is tested, written from the scripts themselves (December 2026, game build 1.0.0.3850).
Deductions are marked "(inferred)"; things the files do not say are listed at the end.

Words used here: `<repo>` = the repository root, `<game>\bin64` = the game's folder with `CrimsonDesert.exe`,
`<CD>` = `%LOCALAPPDATA%\Pearl Abyss\CD` (the game's save area), `<steam account id>` = the numbered folder
under `<CD>\save`.

**Where the scripts are.** `tools/prepost.sh` and the other `tools/` files are in the repository. The harness
itself was written under `<repo>/build/` (git-ignored): `build/native/` (most of it), `build/port3479/`
(`test_guard.sh`, `savecheck.sh`), `build/port3460/shot.ps1`, `build/scratch-keep/run_pp.sh`. The core ones are
to be copied to `tools/harness/`. They are named by file name below. Note that `tools/prepost.sh` looks for the
harness in `$ROOT/build/native` (its variable `N`) and every script has absolute paths (section 2): after a copy,
either change those or keep a working copy in `build/native/`.

## 1. What the harness does

Two copies of the game run on one PC with one Steam account: a **host** and a **guest**. Each copy gets a role
through the environment variable `CDMP_ROLE` (`host` / `guest`); the native base then reads `cdmp.<role>.ini`,
writes `cdmp.<role>.log`, and the layer reads `coopplus.<role>.ini` and writes `coopplus.<role>.log`
(`native-base/src/mod/role_logic.h`). A hand-started exe relaunches itself through Steam, and Steam refuses a
second copy, so each copy is started the way Steam starts it: `SteamAppId=3321460`, `SteamGameId=3321460` in the
environment and the argument `PlatformServiceType=Steam` (`native-base/CLAUDE.md`, `twocopy.ps1`).

The life of one run, `PSARGS="<switches>" bash run_keep.sh NAME`:

1. **`run_keep.sh`** refuses to start if `CrimsonDesert.exe` runs. It copies the player's five installed mod files
   (`cdmp.asi coopplus.asi cdmp.ini coopplus.ini winmm.dll`) from `<game>\bin64` to `user-install-keep/` with
   SHA-256 sums, writes the switches to `NAME.args`, and runs `twocopy.sh NAME > NAME.out`.
2. **`twocopy.sh`** sources `test_guard.sh` (refuses if the game runs; `savecheck.sh --snapshot` copies the
   player's save slots to a reference folder outside the repo and keeps the player's `cdmp.ini`), notes the start
   time `T0`, and runs `twocopy.ps1 -Name NAME $PSARGS`.
3. **`twocopy.ps1`** (throws if the game runs or Steam does not):
   - copies the BUILD TREE's `cdmp.asi` (and with `-CoopPlus` `coopplus.asi`) into `<game>\bin64` and writes the
     per-role ini files (UTF-16);
   - makes a windowed, lowest-quality settings file from the player's own (read only) and fills the guest's save
     folder `<CD>\save_cdmp_guest` with a test slot;
   - starts the host (`Start-Copy`: sets `CDMP_ROLE`, `CDMP_SANDBOX_ADD`, `CDMP_SANDBOX_ONLY`, waits up to 150 s
     for `Late init: game is up` in `cdmp.<role>.log`, then 20 s), then the guest; pids go to `NAME.pids`;
   - with `-Lobby` drives the title Co-op menu: Start Co-op on the host, the choice (`-HostChoice`), waits for
     both games to restart into co-op and for `-> REMOTE` in the guest's native log, then keeps each window in
     front until its layer log says `in the shared world`. It prints `host in the shared world: True at ...`
     and the same for the guest. If the guest never connects it stops there (no keys at the title menus);
   - confirms the game's "Extra Rewards List" (Space held 2 s on both), starts the dev scripts (Ctrl+Shift+F6),
     plays `-GuestKeys`, `-HostKeys`, the walks, `-GuestAfterWalkKeys`, `-AfterWalkKeys` (in that order), holds
     `-Hold` seconds, and ends with `host alive=True guest alive=True` (exit codes if one has ended).
   Keys go through **`actpid.ps1`** / **`keyspid.ps1`** (by process id, only while that window is in front);
   whole-screen shots through `shot.ps1`; walking through `camwalk/walkto.py`.
4. Back in **`twocopy.sh`**: the four logs are copied to `NAME.host.log`, `NAME.guest.log`,
   `NAME.coopplus.host.log`, `NAME.coopplus.guest.log`; every game it started (the pids, their children, and any
   `CrimsonDesert.exe` started after `T0`, watched 20 s more for a copy that was restarting itself) is closed; the
   test DLL, the role inis, flags and layer files are removed from `<game>\bin64`; `savecheck.sh --restore-ini`
   and `savecheck.sh --fix` run. The second prints **`SAVES OK`**, or each differing file (and restores it from
   the snapshot). Then the ERR / WRN / login lines of both native logs are printed.
5. **`run_keep.sh`** copies the five kept files back and appends **`user install restored: 5/5 OK`**.

Other files a run leaves in the harness folder: `NAME.coopplus.<role>.before.log` (the layer's log of the title
phase, before the co-op restart), `NAME.cdmp.<role>.ini` (the native ini the layer wrote), `shots/NAME-*.png`,
`scan/steps.log` (what `py:` helpers and actpid's focus recoveries printed). `summary.sh NAME` prints one run's
essentials (guest crash sites, the host's join lines, errors).

Where saves go during a test (why the real saves stay untouched):

| Copy | Its saves |
| --- | --- |
| host, native co-op mode without a co-op folder | `<CD>\cdmp_save_sandbox`, a copy rebuilt at every start (`save_guard=redirect`, `host_save=sandbox`) |
| host after Start Co-op (`-Lobby`) | the TEST co-op world `<CD>\coop_worlds\with_127_0_0_1` |
| guest | `<CD>\save_cdmp_guest` (every guest-role process, from the start); made only by `twocopy.ps1`, marked with a file `.coopplus-test`; the script refuses to touch such a folder without the mark |

`CDMP_SANDBOX_ADD="<source>|<path under the save folder>;..."` makes the native base copy a test slot (as
`<steam account id>\slot103`) and the windowed settings file into the redirect target only;
`CDMP_SANDBOX_ONLY="<steam account id>\slot103"` removes the other slots there, so the title's Continue takes
the test slot (`native-base/src/mod/session2/save_hooks.cpp`).

## 2. Requirements and setup

What must exist on the PC:

- **The game on Steam** (app 3321460), Steam running and signed in. One Steam account is enough: both copies use
  it (`native-base/CLAUDE.md` checked that on build 2976; the harness uses one account folder for both).
- **The mod installed in the real game folder**: `run_keep.sh` and `realtitle.sh` stop with `no <file>` unless
  all five files are in `<game>\bin64`. The harness only swaps the two `.asi` files and inis; the loader
  `winmm.dll` stays the installed one (inferred).
- **The game started normally once**: `twocopy.ps1` reads `<CD>\save\user_engine_option_save.xml` and
  `initialize_input.save` as templates (read only) (inferred).
- **Both build trees**: `<repo>\upstream\cdmp-native\build\bin\RelWithDebInfo\cdmp.asi` (+ `cdmp.pdb`,
  `cdmp_tests*.exe`) and `<repo>\upstream\cd-coop-3446\build-native-layer\bin\RelWithDebInfo\coopplus.asi`
  (+ `coopplus.pdb`, `cdmp_tests.exe`). For the checklist also a package: `tools\package-native.ps1` makes
  `dist\CrimsonDesert-SeamlessCoop-<version>-shared-world\mod\` and the `.zip` beside it.
- **Git Bash and Windows PowerShell**: the `.sh` scripts use `cygpath`, `sha256sum`, `iconv`, `awk`, `unzip`,
  `tasklist`, `taskkill` and call `powershell -File ...`.
- **Python on PATH** (`python`). Most helpers use only the standard library and `ctypes`. `numpy` and Pillow
  (`PIL.Image`, `PIL.ImageGrab`) are imported by `invpick.py`, `rodaim.py`, `tabbars.py`, `tabscan.py`, `kgh.py`,
  `kgs.py` and by one function of `camwalk/walkto.py`. `tools/triage-report.py` and `tools/symaddr.py` need
  nothing extra (`symaddr.py` uses Windows' `dbghelp.dll`).
- **Test saves** in `<repo>\build\test-saves\slot103-<variant>\` (each holds `save.save` and `lobby.save`).
  `-HostVariant` / `-GuestVariant` pick one. The checklist uses `coop-test-bandits` (the host default; its Bleed
  Bandits are at the Rodbel Fishing Dock, near -10238, -3958), `rps` (the guest default), `newgame` (1 mission
  done, saved 1.3 km from the host) and `usercopy` (a sandbox copy of the owner's own save of 2026-11-07).
  These are copies of the owner's saves and are not in the repository: make your own. The steps' teleport points
  and several checks assume these saves (the dock's bandits are the HOST's quest, `docs/LESSONS.md`).
- **The test co-op world** `<CD>\coop_worlds\with_127_0_0_1` (and `with_127_0_0_1_guest_prev`). Most steps take
  the first card, "Continue Our Co-op Save", so this world persists between runs. `bash coopworld.sh backup`
  copies both folders to `keep-coop-world/` with checksums (`keep-coop-world.sums`; it says `backup is current`
  when nothing changed and refuses to overwrite a different backup). `bash coopworld.sh restore NAME` moves a
  world a test made to `NAME-new-world/`, renames the mod's own `with_127_0_0_1_old_<date>` back and compares it
  with the checksums (`TEST CO-OP WORLD BACK, identical to the backup`).
- Folders in the harness folder: `shots/` (made by `twocopy.ps1`) and `scan/` (dev scripts, `steps.log`,
  `pad.txt`; made by `prepost.sh`, create it yourself for single tests) (inferred).

Hard-coded values a newcomer must change (line numbers are those of the files as they stand):

| File | Where | What |
| --- | --- | --- |
| `twocopy.ps1` | l.70 `$bin` | the game folder |
| | l.71 `$saves`, l.72 `$shot` | `<repo>\build\test-saves`, `<repo>\build\port3460\shot.ps1` |
| | l.73 `$acct` | the Steam account folder name |
| | l.76, l.205 `$layer` | the two build-tree DLL paths |
| | l.212 | `<repo>\build\port3479\scripts\selfkill.txt` (only for `-Kill`) |
| `twocopy.sh` | l.4-7 | path of `test_guard.sh`, `N`, `H`, `BIN`, and `REL` (a "release" `cdmp.asi` of an old package in `dist/`, copied into the game folder after the run; `run_keep.sh` then puts the kept one back) |
| `run_keep.sh` | l.3-5 | the `cd`, `BIN`, `KEEP` |
| `test_guard.sh`, `savecheck.sh` | `H`, `BK`, `S`, `BIN`, l.46 | harness folder, the backup folder outside the repo, the real save folder, the game folder, the account id |
| `coopworld.sh` | l.8 | the `cd` (the world path comes from `$LOCALAPPDATA`) |
| `realtitle.sh`, `reallaunch.ps1` | l.6-9, 23, 34; l.3 | harness folder, game folder |
| `dllswap.sh` | `R` | repo root; also the package name pattern `CrimsonDesert-SeamlessCoop-0.1.0-alpha+<id>-shared-world` |
| `tools/prepost.sh` | l.14 `ROOT`, l.21 `SCAN` | repo root (bash and Windows form) |
| `run_pp.sh` | l.4, l.6 | the `cd`, the package name pattern |
| `csNNN.sh` | `N`, `MODW`, `WN`, `TW`, line 2 | harness folder (both forms), package folder, the test world's account folder, `scan/chain.stop` |
| `facesweep.py`, `facesweep2.py`, `protactor.py`, `camwalk/walkto.py` l.162 | `BIN` / `log` | the game folder (grep the helpers for `SteamLibrary`) |

Also tied to this PC or game build:

- `camwalk/walkto.py` `_BUILDS`: two game globals (position, camera) per game build, keyed by the exe's PE
  timestamp; rows exist for 3576, 3663, 3732, 3840, 3850. A new game build needs a new row or every walk is blind.
- `prepost.sh` checks carry game message numbers (the `stall` step: `(2723|2156)`).
- Screen coordinates (`at:960:462` for the lobby menu, `at:956:790`, `invpick.py`'s bag box) fit the owner's
  screen; a layer log line in LESSONS shows 1920x1080 (inferred). Check them on another display.
- Ports: the native tunnel uses UDP 37015 on loopback, the layer UDP 37115.

## 3. twocopy.ps1 switches

`twocopy.sh` passes the environment variable **`PSARGS`** to `twocopy.ps1` unquoted, so bash splits it at
spaces: no value may contain a space. Key steps are therefore joined with `_` (turned back into spaces), names
with spaces are written with `_` (`Intel_XeSS_3.0`), points as `x_z`. `run_keep.sh` refuses to run without
`PSARGS`. `-Name` is set by `twocopy.sh` (its first argument); do not put it in `PSARGS`.

| Switch (default) | Meaning |
| --- | --- |
| `-Name` (`tc1`) | run name: prefix of logs, shots, `.pids` |
| `-HostVariant` (`coop-test-bandits`) | test save `slot103-<variant>` added to the host's save target; `keep` = add none (the co-op world as the last run left it) |
| `-GuestVariant` (`rps`) | test save copied into the guest's folder; `none` = a guest with no save at all |
| `-LoadWait` (80) | seconds after the host's load key (flow without `-Lobby`) |
| `-JoinWait` (120) | seconds after the guest's load key; in the `-Lobby` flow the wait after both are in the world |
| `-Hold` (60) | seconds held at the end before the last shot and the `alive=` line |
| `-CoopPlus` | also install `coopplus.asi` and write `coopplus.<role>.ini` (host layer on UDP 37115) |
| `-Lobby` | needs `-CoopPlus`: both start SOLO (native off), the host's Co-op menu starts co-op, both restart into co-op |
| `-HostChoice` (1) | the host's "How does your co-op journey begin?" card: 1 = the first (Continue Our Co-op Save when one exists), 2 = Start From My Solo Progress, 3 = New Co-op Save. 2 and 3 REPLACE the test co-op world: `coopworld.sh backup` first, `restore` after. With 3 the host gets no test slot and the harness answers the game's agreement and difficulty |
| `-PackageIni <mod folder>` | both layer inis = that package's `coopplus.ini`, with only `player_name`, `transport`, `role`, `peer_port` changed and the `[dev]` lines appended. Only the ini: the DLLs are still the build tree's |
| `-Fresh` | the generated layer ini has no `onboarded=1` / `experimental_asked=1` (a first-time player). Without `-PackageIni` only (inferred from the code: the package ini is used as it is) |
| `-HostTransport` (`udp`) | the host layer's transport; `steam` = a real Steam lobby, role `auto` |
| `-HostScript`, `-GuestScript` | path of a dev script file (`[dev] script=`), started with Ctrl+Shift+F6 after the join, then 20 s and a shot `NAME-38-<role>-after-script` |
| `-GuestKeys`, `-HostKeys` | actpid steps joined with `_`, the guest's first, then the host's; a shot `NAME-38b-guest-after-keys` / `NAME-38c-host-after-keys` after each. With `-TitleHold`, `-HostKeys` are played at the title |
| `-GuestWalkVia x_z` | a first point the guest walks to (stops 0.6 m short) |
| `-GuestWalkTo`, `-HostWalkTo` | `x_z`: walk there with `camwalk/walkto.py` (stop distance 1.5); `x_z_fx_fz` adds `--face=fx,fz`; nine or more values add `--sweep=` |
| `-GuestAfterWalkKeys`, `-AfterWalkKeys` | actpid steps after the guest's walk / after the host's walk (run even with no walk); shots `38e` / `38d` |
| `-HostDev`, `-GuestDev` | `k=v,k=v` written as lines of the layer's `[dev]` section (e.g. `pad_sim=1`). A `[section]` item starts another section, but Windows reads only the FIRST `[dev]`: put every dev key first. `fps_cap=40` is added unless given |
| `-HostNativeExtra` | `k=v,k=v` -> the host layer's `[dev] native_extra`, added to the native ini the lobby writes. For the guest: `-GuestDev native_extra=k=v+k=v` (as the `lagrun` step writes it) |
| `-HostSet`, `-GuestSet` | `k=v,k=v` replaced or appended in the role's native ini (`[session2]`). With `-Lobby` these inis are overwritten by solo ones, so use `-HostNativeExtra` there (inferred from the code) |
| `-HostCoop`, `-HostSeed` (`keep`), `-GuestCoop`, `-GuestSeed` (`keep`) | append `coop_save_dir=` / `coop_save_seed=` to the role's native ini |
| `-NoGuest` | the host alone: its script, walk and after-walk keys, then `-Hold` |
| `-GuestLeave` | after `-Hold` the guest's game is killed; the host plays on 60 s (`host running 60 s after the guest left: True`) |
| `-KeepSlots` | the host's co-op folder keeps its other slots and its Lootr shares folder (a second session of one world) |
| `-SecondRound` | follow a second round of restarts (with `[dev] lobby_recover=1` on the host) |
| `-WaitShots` | a shot about every 4 s while a copy is waited into the world (`NAME-W<role><n>`, at most 40) |
| `-ExpectNoSave` | the guest has no save: stop when its log says so, shots `NAME-nosave-guest` / `-host` |
| `-ExpectMismatch` | two different builds: shots of both title menus, nothing starts |
| `-TitleHold` (0) | the host alone at the title for N seconds, three shots, then exit |
| `-RefuseCoop host\|guest` | a flag file makes that role's co-op save redirect count as failed (co-op must be refused) |
| `-KeepDisplay` | the player's own display mode instead of Windowed |
| `-FrameGen`, `-FrameGenMode`, `-Upscale` | frame generation on in the test settings (and no forced lowest quality / 50 % scale); the method and upscaler by the game's own names with `_` for spaces |
| `-Walk`, `-Ride`, `-Fight`, `-Kill`, `-ReviveWithE` | the early built-in sequences (straight walks and Co-op+ overlay keys; the F1 horse wheel; a fight at the dock and a revive; the host's self-kill script; revive with E instead of Shift+F7). The checklist does not use them; LESSONS says the F1 wheel does not call the horse |

Without `-PackageIni` the test copies run at lowest quality, 50 % scale, windowed, and every copy is held to 40
frames a second (`fps_cap`): the owner's PC switched itself off twice under two-copy load.

## 4. Driving the games

### actpid.ps1 (and the key switches)

`actpid.ps1 -GamePid <pid> -Seq "<steps>"`: steps are separated by spaces, the fields of a step by `:`. In
`-GuestKeys`, `-HostKeys`, `-AfterWalkKeys`, `-GuestAfterWalkKeys` the steps are joined with `_` instead.

| Step | Does |
| --- | --- |
| `w:MS` | wait |
| `k:KEY:MS` | press KEY for MS milliseconds |
| `kd:KEY`, `ku:KEY` | key down / key up |
| `click:L\|R\|M:MS`, `md:L\|R\|M`, `mu:L\|R\|M` | mouse button press / down / up |
| `at:X:Y` | cursor to a screen position |
| `move:DX:DY:STEPS` | move the mouse by (DX, DY) in STEPS parts (turns the camera) |
| `circle:R:TURNS:MS` | mouse circles of radius R |
| `wheel:N:COUNT` | mouse wheel, N = +120 up / -120 down, COUNT times |
| `shot:NAME` | half-size screenshot of the primary screen to `shots/NAME.png` |
| `py:SCRIPT:ARG` | runs `python SCRIPT.py <pid> ARG` from the harness folder; its output goes to `scan/steps.log` |
| `pad:HEX:MS` | a simulated pad press: writes `pad HEX MS` to `scan\pad.txt` and presses Ctrl+Shift+F6 |
| `maxmain` | maximises the game's main window again if it is not |

Key names: `ENTER ESC SPACE UP DOWN LEFT RIGHT CTRL TAB ALT SHIFT F1`..`F10`, or one character (`W`, `E`, `1`).
A step with an unknown name is skipped without a message (the `switch` has no default).

Rules the code and LESSONS give:

- **No `_` (and no space or extra `:`) inside a step's argument** when it travels through the key switches:
  `py:protactor:cs169_guest.txt,60` reached the helper as `cs169`. This holds for file names, values and for
  the run NAME used in `shot:` steps (inferred for the name).
- Before the first step actpid brings that copy's window to the front (several fallbacks, the last a click on
  the game's own title bar) and puts the cursor in the middle of the window; before every step it checks again.
  It throws `game window is not in front` / `game lost focus before <step>` when it cannot.
- Only the window in front takes keys, mouse and pad. Every actpid call (a `shot:` too) moves the front to its
  copy, so the two copies act one after the other, never together. A dev script's `key` / `pad` presses go to
  whichever window is in front at that moment.
- `pad:` works only when the loaded dev script IS `scan\pad.txt` and `[dev] pad_sim=1` is set.
- `keyspid.ps1 -GamePid <pid> -Keys E,ESC,CTRL+F4` is the older, simpler sender (`+` for combinations).

`py:` helpers in the harness folder (read each docstring): `faceto` (aim the camera at a world point),
`facesweep` / `facesweep2` (aim, then hold a key at several angles until the host's server takes an interaction),
`retrytalk`, `protactor` (go beside the NPC the host's talk protected), `invpick` (use an inventory item found by
its icon), `winsize` (window states; the lobby flow calls `py:winsize:list` and `py:winsize:fixmain`).
Not `py:` steps: `capwin.py` (reads a packet capture after a run), `pos.py` / `walk_to.py` (the old walker).

### Dev scripts (inside the layer)

A text file named by `[dev] script=<path>` in the copy's layer ini (`-HostScript` / `-GuestScript`), run on a
worker thread each time Ctrl+Shift+F6 is pressed in that copy (`upstream/cd-coop-3446/src/mod/net/dev_script.h`).
One command per line, `#` starts a comment. The ones the tests use:

| Line | Does |
| --- | --- |
| `wait <ms>` | pause, at most 10000 per line (scripts write long waits as several lines) |
| `tp <x> <y> <z>`, `tprel <dx> <dy> <dz>` | move our player there / relative to where the script started |
| `npcs [radius] [from]` | log the loaded NPCs near us (log only; default 40 m) |
| `tpnear [radius] [n]` | 1 m beside the n-th nearest living person (0 = nearest) |
| `tpactor <hex key>`, `tpfriend`, `tphorse [far]` | 1 m beside that actor / the other player / our called horse |
| `killnear [radius]`, `lootlast` | KillCheatReq on the nearest living person (default 15 m); loot that body |
| `killfriend` | KillCheatReq on the other player's character |
| `key <hex vk> <ms>` | a key press from inside the game (`key 45 200` = E) |
| `pad <hex buttons> <ms> [rx ry]` | a simulated pad press (needs `[dev] pad_sim=1`) |
| `challenge <stage>`, `acceptch` | TEST ONLY: send / accept a challenge |

The header also lists research commands (`c2s` / `s2c` hand-written packets, `poke`, `time`, `day`, `watch`,
...). Timing in `twocopy.ps1`: the host's script starts first, 20 s later the guest's, 20 s later the guest's
keys, then the host's keys. The horse call for tests is `pad 0001 700`, `pad 0401 1300`, `pad 0400 400`, then
`tphorse`, `key 45 200`.

## 5. The release checklist

`docs/tests/RELEASE-CHECKLIST.md` says what each step proves and what it does not; `tools/prepost.sh` is the
runner and holds every check. One step per call:

```bash
bash tools/prepost.sh <tag> dist/CrimsonDesert-SeamlessCoop-<version>-shared-world <step>
bash tools/prepost.sh <tag> <package folder> summary          # the report and the totals
JUDGE_ONLY=1 bash tools/prepost.sh <tag> <package folder> <step>   # the checks again on the kept files, no game
bash build/scratch-keep/run_pp.sh <pass> <package id> <step> [step ...]   # steps one after another
```

`run_pp.sh` builds the package folder name from the id, writes each step's console output to
`prepost-<pass>-<step>.console.txt`, prints pass / fail counts and the `SAVES OK` / `user install restored`
lines per step, and stops before a step when a set-aside world `with_127_0_0_1_old_*` exists. A game step
takes 8 to 12 minutes. `chain_1202d.sh` is an example of build, unit tests, package, then a full pass (its
comment says about 4.5 hours).

Results: the report `build/native/prepost-<tag>.txt` (per step a `== <step> (<tag>-<step>) <date> : <title>`
head, the `args:` line, then `PASS` / `FAIL` / `INFO` lines); the run files `<tag>-<step>.out`, `.args`, the four
logs, the `.before.log` pair; the shots `build/native/shots/<tag>-<step>-*.png`. Every step lists "screenshots to
LOOK AT": a log line is not the same as the thing on screen.

The 32 steps in order (`prepost.sh`'s `case` is the authority; its header comment lists fewer):

| # | Step | One line |
| --- | --- | --- |
| 1 | `static` | no game: the package itself (below) |
| 2 | `real` | the package's five files in the REAL game folder, started as Steam starts it, held at the title, put back (`realtitle.sh`); real saves hashed before and after (`REAL SAVES UNCHANGED`) |
| 3 | `fresh` | two first-time players, the package's own settings, title -> Start Co-op -> shared world |
| 4 | `xess` | the same with Intel XeSS frame generation |
| 5 | `fsr` | the same with AMD FSR frame generation |
| 6 | `latehook` | Streamline's swap chain class left unhooked (dev switch): the overlay's late hook |
| 7 | `display` | the player's own display mode, frame generation on, Steam lobby, title only |
| 8 | `lowsave` | a guest on a new save 1.3 km away joins and is brought to the host's side |
| 9 | `stall` | the same join while the host's server sleeps 25 s (TEST-ONLY switch) |
| 10 | `fall` | a trip that ends in the air: the fall guard takes the guest back |
| 11 | `chest` | the host opens a chest, the guest comes back and gets its own share |
| 12 | `revive` | the guest goes down, death screen, Q revive |
| 13 | `loot` | the host's script kills bandits and loots the bodies (ten, each asked twice), the guest gets its share |
| 14 | `crime` | both fight at the bandit camp; the guest's hits count and are no crime |
| 15 | `leave` | the guest's game is killed mid-fight; the host plays on, its NPCs come back |
| 16 | `shop` | the guest opens a shop alone and with the host beside the shopkeeper |
| 17 | `armwrest` | arm wrestling at the inn table: the guest's own match, then the host's |
| 18 | `versus` | arm wrestling against each other: challenge, accept, one shared bar |
| 19 | `door` | the guest reaches the tavern door first and opens it |
| 20 | `farfight` | the guest fights 108 m from the host |
| 21 | `farfight2` | the same 484 m away in another direction |
| 22 | `newsave` | New Co-op Save, then a Continue of that world; the test world is backed up and put back |
| 23 | `solostart` | Start From My Solo Progress; the test world is backed up and put back |
| 24 | `mounts` | each player calls its horse (simulated pad), mounts, rides |
| 25 | `mountfight` | a mounted guest fights |
| 26 | `nosave` | a guest with no save at all: its game goes back to solo, the host is told |
| 27 | `retry` | a second Start Co-op in the same launch |
| 28 | `stuck` | a guest that is not let in; the host leaves the session and starts again |
| 29 | `mismatch` | two different builds: both menus say so, nothing starts |
| 30 | `u2revive` | the guest's checkpoint revive (U), then the host goes 430 m away |
| 31 | `hostrevive` | the host goes down beside the guest and revives at the checkpoint |
| 32 | `lagrun` | the guest runs with simulated internet lag (TEST `sim_lag`) |

`talkwhile` exists in `prepost.sh` but is out of the list (run it by hand). The passes ran the town steps first.

**What `static` verifies**: the zip exists; the package's `cdmp.asi` and `coopplus.asi` have the same SHA-256
as the build trees' (the game steps test the build trees); the package `coopplus.ini` has no `[dev]` section, no
first-launch marks and `transport=steam`; the layer unit tests end with `All tests passed`; every native
`cdmp_tests*.exe` runs with no failure outside `docs/tests/native-unit-baseline.txt` (an exe Windows Defender
quarantined is an INFO line, not a result); `tools/test-install-fake.ps1` (install / update / vanilla / uninstall
on a FAKE game folder) says `All steps passed`; `tools/test-diagnose-redact.ps1` finds no personal data in a
Diagnose bundle; the native source and the layer / `kit` / `tools` are committed.

**What every two-player step checks besides its own lines** (`two_player_checks`): both reached the world, both
alive at the end, `SAVES OK`, `5/5`; per role: overlay ready and drawing, no ERR in the layer log, linked to the
friend, no packets recorded to disk, slow network loops within a limit, log growth per minute within a limit, no
new warning kind, no native ERR outside a known set, first-chance exception sites named from the `.pdb` (the
base's own guarded reads are INFO, anything else FAIL); the host's on-demand owner rule.

**Known warning kinds.** `tools/wrn-kinds.sh <logs>` turns each `WRN` line into a kind: the text after the
thread tag with quoted names -> `Q`, hex -> `X`, numbers -> `N`, cut to 60 characters (so `Session2` reads
`SessionN`). `tools/known-warnings.txt` lists the kinds seen so far, one per line as `kind ## reason`. A kind
that is not listed fails the step: look at it, then add it with its reason. Lines with `[dev]` are never listed;
a step may allow its own TEST switch's warning (`WRN_ALLOW`, `ERR_ALLOW` inside `prepost.sh`).

**Build nothing between packaging and the pass.** The harness copies the build trees' DLLs at the start of
every run, whatever package `-PackageIni` names. A build in between (also during a queued chain) changes what
the remaining steps test; only `static`'s hash check would show it. To test an older package, put its DLLs and
`.pdb` files into the build trees: `bash dllswap.sh show | save <tag> | put <package id> | back <tag>`.

How a pass is run (RELEASE-CHECKLIST): a failing step does not stop the pass; fix everything, package once, run
one full pass on the final package. A fix that touches only test-kit code re-runs the affected steps plus
`static`, `fresh`, `solostart`. A resumed pass gets a new tag. Never covered on one PC: two PCs and two Steam
accounts, a real internet connection, AMD / Intel cards, a real controller, long sessions.

## 6. Writing a new test

A single test is a script `csNNN.sh` in the harness folder, run as `bash csNNN.sh <run name> <package id>`.
`cs168.sh` (a long travel session) as the worked example:

1. Line 2: skip if `scan/chain.stop` exists (a way to stop a chain of tests between runs) (inferred).
2. A comment block: the date, the question, what happens, what is expected, the usage line.
3. `N` (harness folder), `NAME=$1`, `ID=$2`, `HOLD`; `MODW` = the package's `mod` folder as a Windows path;
   `WN` and `BS='\'` to build Windows paths in bash.
4. `tasklist | grep -qi CrimsonDesert.exe && { echo "GAME RUNNING..."; exit 1; }`.
5. The dev scripts are generated into `scan/${NAME}_host.txt` and `scan/${NAME}_guest.txt` (function `mk`: ten
   rounds of `tp` points, waits cut into 10 s lines, `npcs 30` each round; the guest 3 s later and 1.5 m beside).
6. Old shots of this name are removed; the key strings `GK` / `HK` are built with `_`.
7. A background sampler writes both games' memory every 120 s to `NAME.mem.txt` (`MSYS_NO_PATHCONV=1` before
   `tasklist /FI`, or Git Bash rewrites the argument).
8. The run: `PSARGS="-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant usercopy -Hold $HOLD -HostScript ...
   -GuestScript ... -GuestKeys $GK -HostKeys $HK" bash run_keep.sh $NAME > /dev/null 2>&1`.
9. The result lines: `grep "SAVES\|user install restored\|alive=\|in the shared world\|keys at" NAME.out`.
10. The game's autosaves (`slot0`..`slot2`) are moved out of the test world, then `bash coopworld.sh backup`
    must say `backup is current`.
11. The judging greps: per log the counts of ` WRN `, ` ERR `, `Net: one loop took`; the newest warning kinds;
    first and last `Net: connected` (RTT) and `Overlay diag: frames` (fps) lines; the test's own lines (here
    `Dev script: teleport` counts, deaths / revives, the `OnDemandOwner` summary); crash words
    (`crash|exception|access violation|game fault`, minus known guard names); the number of shots; and a last
    `tasklist | grep -i crimson` to see that no game is left.

`cs169.sh` shows the other pattern: `py:` helpers inside the key strings, keys split over `-HostKeys`,
`-GuestAfterWalkKeys`, `-AfterWalkKeys` so two players act in turn, and a check that the helpers it needs exist.

Rules:

- **Names**: before writing `csNNNx.sh`, Glob `csNNN*.sh` and grep `PROGRESS.md` for the name; take the first
  letter neither has. The letters are reused and an existing script was overwritten once this way.
- A run is judged by what the logs AND the first screenshot show: confirm where the player is and what it does
  before reading anything else. A log line that marks a request is not the action done.
- A test must not pass or fail by luck: count that the test DID the thing; make the scene line up with script
  steps (`tpnear`, `tpactor`); use `npcs` first to see who is there.
- A switch that forces a rare failure is TEST ONLY: 0 by default, named so in its log line, set only through a
  harness switch, and its step checks the line that says it fired.
- Every run keeps its switches in `NAME.args`. The package id in a script's arguments says nothing about the
  binaries a run tested: those are the build trees' DLLs at that moment (`bash dllswap.sh show`).
- Once a test matters for releases, make it a `prepost.sh` step: `head_step`, `run2 "<PSARGS>"`,
  `two_player_checks`, then `has` / `hasnot` / `atleast` lines; see the message in that step's own log before
  adding a check that waits for it.

## 7. Safety rules

From the scripts and `docs/LESSONS.md`:

1. **No test starts while the game runs**, and a test closes only games it started (pids, or started after `T0`).
2. **The player's saves**: snapshot before, compare after. Every `.out` must have `SAVES OK`. The test slot is
   `slot103`; `savecheck.sh` reports it if it ever shows up in the player's folder. The game's own settings files
   directly in `save\` are only read.
3. **The real install** is kept aside and put back: `user install restored: 5/5 OK` after every run. The player's
   game must never load the test DLLs or inis. After any aborted run check: no game running, 5/5, `SAVES OK`.
4. **Never load a game in a solo test copy.** In the `-Lobby` flow both copies start solo with the native session
   off; the checklist notes that "a solo test copy would load the real save". Keys belong only where their
   precondition holds: `twocopy.ps1` ends the flow when the guest never connected, after a failed join once
   pressed menu items at the title for 15 minutes and started a new co-op world.
5. **Tests may save only into the test world** (and the sandbox / guest folder). Back it up before a run that
   replaces it (`-HostChoice 2` or `3`) and restore after. After runs that can save (minigames, shops, long
   holds) move new `slotN` folders out and check `coopworld.sh backup`. After a stop inside `newsave` /
   `solostart`: `bash coopworld.sh restore <name>` before anything else.
6. **Never kill a step in the middle.** To stop a `run_pp.sh` pass between steps, make a dummy folder whose name
   matches `coop_worlds\with_127_0_0_1_old_*` (with a README saying so) and delete it right after the stop.
7. **Before a long run**: check Windows for a pending update restart (its RebootRequired / RebootPending
   flags, read only; the developer logged this before each pass in `PROGRESS.md`), and that Steam has not
   updated the game (check the exe's version; one pass ran 10 hours with the mod switched off). Windows Update
   settings were left to the PC's owner. A restart toast can hold the foreground even when invisible.
8. **Nothing else may take the foreground or load the PC during a run**: the harness fails a step the moment the
   game is not in front. For an AI agent this became: **no shell call at all while a test game runs, not even a
   no-op**; only read tools (Read / Grep / Glob) and file writes; a wanted command goes on a list for later. Also
   no heavy searches over large folders, no clicks in a browser pane, and do not read `scan/steps.log` while a
   step runs (it is held open). The same is sensible for a person at the keyboard (inferred).
9. **No build during a test or a queued chain**, and never start a test in the same command as an edit of a
   script it uses.
10. **Both copies capped at 40 fps** (`[dev] fps_cap`), after two power cut-offs under load.
11. **Research runs that record packets** (`[dev] native_record=1`, `sniffer_record=1`) write
    `cdmp_packets.<role>_<stamp>.log/.bin` into the game folder: move both kinds out after the run.
12. **Never send a hand-made client packet whose layout is not taken from a captured real one**: it crashed the
    host once, and a game crash can reach the game's own crash reporter.
13. **A tester's zip is untrusted**: its own new folder, read with `python -I`.
14. `prepost.sh` posts or publishes nothing and changes no security setting.

## 8. Reading a tester's report

1. The tester closes the game and runs `Diagnose Co-op+.cmd` from the package. It writes a report and a `.zip`
   (report + logs) with Steam names and ids, the Windows user and PC name, IP and e-mail addresses removed
   (`tools/test-diagnose-redact.ps1` tests that redaction in every `static` step).
2. First look, nothing extracted (the zip is read in memory):

   ```bash
   python -I tools/triage-report.py <report.zip> [<report2.zip> ...] [--grep REGEX] [--sunday]
   ```

   Per zip: its members, the `Package:` / `Game exe version:` / `Windows:` lines, the settings that matter. Per
   log: lines, time span, runs, build / role / version; then crash-log exceptions by address, FAULTED / access
   violation lines (zero counters left out), ERR kinds, WRN kinds that `tools/known-warnings.txt` does not list,
   and the last line of every `summary` kind. `--grep` adds matching lines (220 characters, at most 60 per log).
   `--sunday` adds the evidence for each question of one playtest's list (a zero count means the log has
   nothing on it, not that it failed). Members over 300 MB are skipped.
3. Crash addresses inside our own DLLs (`cdmp.asi+0x...`, `coopplus.asi+0x...`):

   ```bash
   python tools/symaddr.py <path to cdmp.asi or coopplus.asi> 0x91013 0x164CDD
   python tools/symaddr.py <asi> --log <a coopplus.log>
   ```

   The `.pdb` must lie next to that `.asi` and belong to that exact build. `bash dllswap.sh put <package id>`
   puts a package's two DLLs into the build trees and unzips `cdmp.pdb` / `coopplus.pdb` from its
   `...-symbols-KEEP-PRIVATE.zip` (if it is in `dist/`). **Those symbols zips, like `dist/`, the tester zips
   and the test saves, are kept privately by the owner and are not in the repository**: addresses in logs of the
   posted builds can be named only by the owner. For your own builds `tools\package-native.ps1` writes the
   symbols zip: keep it. A name without `[src...:line]` means the `.pdb` is another build's, not a finding. The
   mod's own guarded reads (`fast_read`, `guest_seq_route.cpp`, `safe_memory`) raise first-chance exceptions on
   purpose: name each site before calling it a bug.

## Not determined from the files

- How the test saves were made, and what state `rps` holds (LESSONS only says it happens to be saved on the
  host's spot).
- How the test co-op world was first created. `-HostChoice 2` makes a co-op world from the host's save
  (the `solostart` step), which would be one way (inferred).
- Whether `-HostVariant` changes the host's save once the co-op world exists: LESSONS (2026-11-11) says it did
  not; later steps (`door`, `shop` with `usercopy`) rely on it. Check `Session2 save redirect: test slot ...
  copied` in the host's native log.
- The Python version used, and the contents of `build/port3479/scripts/selfkill.txt`, `scan/b13_aim.txt` and
  `build/scratch-keep/next_batch_build.sh` (the chains' build script); none was read for this page.
