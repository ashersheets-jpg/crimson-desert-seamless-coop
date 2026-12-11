# HANDOFF: Crimson Desert Seamless Co-op+

Final state of the project, written 2026-12-11 when the original developer, **Asher Sheets**, stopped working on it.
This file is for anyone who wants to keep the mod alive, port it to a newer game version, or take parts of it into
another co-op mod. It says what works, what does not, how everything is built and tested, and where every finding
is written down.

Repository: https://github.com/ashersheets-jpg/crimson-desert-seamless-coop (branch `phase-a/local-pc-setup`; `main`
is old).

---

## 0. Credit is required (read this first)

You may use everything here under the GPL-3.0 (`LICENSE`). One condition is added under section 7(b) of that
licence, and it is the owner's explicit wish:

> **If you use, copy, modify, merge or redistribute anything this project added (code, tools, tests, research notes,
> documentation, this handoff), you must credit "Asher Sheets and his Discord playtester team"**, by that name, where
> your users will see it (your mod's page or README and its credits), and keep `NOTICE.md` with the source.

The exact terms are in [`NOTICE.md`](NOTICE.md). The project itself stands on other people's work, and they must be
credited too (`CREDITS.md`):

- **ByJunter**: Crimson Desert Multiplayer (cdmp) and above all its **native server**, the shared-world base
  (`native-base/` is his code with this project's changes on top; GPL-3.0).
- **nouzert1**: cd-coop-3446, the port of cdmp that the Co-op+ layer began from (GPL-3.0).
- The libraries: Ultimate ASI Loader (ThirteenAG), SafetyHook (cursey), Dear ImGui (Omar Cornut), Zydis, toml++.

Nothing in this repository is a game file, and the project is not affiliated with Pearl Abyss.

---

## 1. What this is, in one page

**Co-op+ lets two Steam friends play Crimson Desert (PC) in ONE shared world.** The friend joins the host's actual
world with their own character: the same townsfolk, merchants, enemies, weather and time of day for both.

How it works, in three sentences. Crimson Desert is built as a client and a server inside one program, talking to
each other through internal messages (the game's "Troc" messages), even in single player. ByJunter's native server
makes the **host's game run that server for two clients**: the host's own, and the friend's, whose game sends its
client messages through a tunnel (Steam networking, or direct UDP) to the host instead of to its own server.
Everything else in this project is what it takes to make that playable: joining from the title screen, each player
keeping their own save and story, NPCs and enemies that behave near either player, per-player loot, revive, shops,
minigames, crash guards, an installer, and a test system.

A shared-world build is **two DLLs** loaded by Ultimate ASI Loader (`winmm.dll`) from the game's `bin64` folder:

| File | What it is | Source | Size (rough) |
|---|---|---|---|
| `cdmp.asi` | the **native base**: the shared world itself (server for two, the guest's tunnel, NPC control, AI hand-over, shops, story routing, crash guards) | `native-base/` (working tree during development: `upstream/cdmp-native/`, its own git repository, git-ignored here and copied in by `tools/sync-native-base.sh`) | ~280 files in `src/mod/session2/`, ~90,000 lines of .cpp there |
| `coopplus.asi` | the **Co-op+ layer**: the title Co-op menu, Steam invites, direct play, the overlay and the pause-menu Co-op tab, loot rules, revive, challenges, trading, voice chat, settings | `upstream/cd-coop-3446/` built with `-DCDMP_NATIVE_LAYER=ON` | see section "The Co-op+ layer" |

**It is tied to one exact game build: 1.0.0.3850** (Steam build 27031466, exe timestamp 0x6B0D18E9). On any other
build both DLLs switch themselves off and the game runs normally, solo. A game update therefore turns the mod off
for everyone until someone ports it (section 5: the last port, 3840 to 3850, took under a day with the tools here).

**State in one paragraph.** The core works and was played by testers on two PCs: join from the title screen (Steam
invite or direct IP), three ways to start (continue the co-op save, start from the host's solo progress, new co-op
save), one world with shared NPCs and enemies, each player's own story and quests with optional shared credit, story
scenes that wait for both, per-player loot that survives sessions, revive, shops and arm wrestling for the joined
player, mounts, challenges (duel, arm wrestling against each other, races and more), trading, text chat and voice
chat. Not done or not proven: boss fights with two players (never tested), world events and sieges, 3-4 players,
fishing and hand-drill mining as the joined player, some cosmetic sync (armour dye, a felled tree shown twice), and
a rare crash of the joined player's game whose cause was not found (the final build guards it). The full list with
evidence is in the sections "Status by feature" and "Open problems".

**How it was made.** One developer directing an AI coding agent (Claude) on one PC, 31 October to 11 December 2026:
about 1,700 commits, more than 40 playtest builds, five ports of the shared world to new game builds. That explains the style of the notes:
`PROGRESS.md` is the agent's running log (1.4 MB, unedited, every test and finding with its date), `docs/LESSONS.md`
is the list of mistakes made and the rules drawn from them, `ROADMAP.md` is the task list with each task's state.

---

## 2. The final build

- **0.1.0-alpha+bb7b02f9-shared-world**, for game **1.0.0.3850** (the game's patch 2.06.01 of 30 Nov 2026). Native
  base commit 81ca55c, layer / kit at outer commit bb7b02f. The zip holds the full GPL source of exactly that build
  (`source.zip`, `source-native.zip`).
- What is new against the last posted build (2f9dfe01, 4 Dec): the guard for the rare allocator crash (section "Open
  problems"), the readme's FINAL BUILD notes, `NOTICE.md`. Nothing else changed in the code.
- **How far it was tested.** The last build with a complete pass of the release checklist is 2f9dfe01 (pp84: 32
  steps, 1,865 checks, none failed). The final build's code passed every game step that was run on it on 4 Dec (pp85:
  25 steps; the last seven, `nosave retry stuck mismatch u2revive hostrevive lagrun`, were not reached), and the
  final package passes the checklist's package checks (pp86 `static`: 12 of 12). **A complete pass on the final
  package could not be run:** see the next point.
- **The game moved on the day this was written.** Pearl Abyss released patch 2.07.00 on 10 Dec 2026. On that game
  version every Co-op+ build, this one included, switches itself off (the game runs normally, solo). The mod works
  again only after a port (section 5). PORTSTATUS
- Never tested by the developer: two different PCs over Steam (the playtesters did that), AMD / Intel graphics
  cards, a controller in a player's hands, sessions longer than about 50 minutes.
- Every posted build and what it fixed: `CHANGELOG.md`. The player's manual, with the known issues players are told
  about: `kit/coopplus/README-shared-world.txt` (it becomes `README.txt` in the zip).

---

## 3. Where everything is

```
HANDOFF.md            this file
NOTICE.md             the credit term            CREDITS.md   who this builds on
README.md             short front page           CHANGELOG.md every posted build
ROADMAP.md            the task list with each task's state (T.. = first roadmap, B.. = "the big update", M.., P1)
PROGRESS.md           the running log: every test, finding and decision with its date (grep it, never read it whole)
docs/LESSONS.md       mistakes made and the rules drawn from them (read before you test anything)
docs/                 design, research, test plans, release texts (indexed in section "Research index")
docs/handoff/         the parts this file was put together from
native-base/          cdmp.asi: ByJunter's native server + this project's changes (C++20, CMake, its own docs/)
upstream/cd-coop-3446/  coopplus.asi: the Co-op+ layer (and the older "two-worlds" mod it grew out of)
src/sim/, config/     party scaling (enemy health with a guest) and its settings file
kit/coopplus/         what the player gets: installer, uninstaller, vanilla switch, report tool, both READMEs
tools/                packaging, the release checklist (prepost.sh), the report reader (triage-report.py),
                      port tools (tools/port, tools/native-port), Ghidra scripts (tools/ghidra),
                      the two-copy test harness (tools/harness)
tests/                unit tests of the pure layers at the repo root
NOTES/, BLOCKED.md, FINAL-REPORT.md, README_FOR_CLAUDE.md   early project notes, kept for history
```

Three things to know about the layout:

1. `upstream/cdmp-native/` does not exist in a clone. During development the native base was its own git repository
   there; `native-base/` is the same tree, copied in commit by commit. Section 4 says what a fresh clone has to do.
2. `build/` and `dist/` are git-ignored: build output, the game exes of each version, test saves, logs, tester
   reports and packages live there on the developer's PC only.
3. `upstream/cd-coop-3446/` holds two generations of code: the old design (each player in their own world, the other
   player simulated) and the layer on the native base. The section "The Co-op+ layer" says which files are which.

---

## 4. Quick start for a developer

You need: Windows 10/11 x64, Crimson Desert on Steam at build 1.0.0.3850, Visual Studio 2022 Build Tools with the
C++ x64 toolset (its bundled CMake is used; nothing has to be on the PATH), git, PowerShell 5.1, Git Bash (the test
scripts are bash), Python 3 (the port tools want `capstone` and `pefile`). The first configure downloads Dear ImGui
and SafetyHook (CMake FetchContent), so it needs the internet once.

```powershell
# 1. the native base (cdmp.asi) and its unit tests (98 tests, about a minute)
native-base\scripts\build.ps1
#    -> native-base\build\bin\RelWithDebInfo\cdmp.asi

# 2. the Co-op+ layer (coopplus.asi)
cmake -S upstream\cd-coop-3446 -B upstream\cd-coop-3446\build-native-layer -G "Visual Studio 17 2022" -A x64 -DCDMP_NATIVE_LAYER=ON
cmake --build upstream\cd-coop-3446\build-native-layer --config RelWithDebInfo --target cdmp_mod
#    -> upstream\cd-coop-3446\build-native-layer\bin\RelWithDebInfo\coopplus.asi
```

(`cmake` here is the one inside Visual Studio: run these from a "Developer PowerShell for VS 2022", or use the full
path as `native-base\scripts\build.ps1` does.)

To make the player zip, `tools\package-native.ps1` builds both DLLs and stages installer, READMEs, licences and the
source zips into `dist\`. It expects the native tree as its own git repository in `upstream\cdmp-native` (the build
id of `cdmp.asi` is that repository's commit). In a fresh clone, create it once:

```powershell
Copy-Item native-base upstream\cdmp-native -Recurse
git -C upstream\cdmp-native init
git -C upstream\cdmp-native add -A
git -C upstream\cdmp-native commit -m "native base from the Co-op+ repository"
upstream\cdmp-native\scripts\build.ps1
tools\package-native.ps1        # -> dist\CrimsonDesert-SeamlessCoop-<version>-shared-world.zip (+ mod-manager, + symbols)
```

FRESHCLONE

Rules that will save you a day each:

- **Both players need the same zip.** Each DLL carries a build id made from its git commit; the title menu refuses a
  friend with another id ("... has another Co-op+ build"). Commit before you package: the script refuses uncommitted
  source.
- **Build nothing between packaging and testing.** The checklist's game steps run the DLLs from the build trees and
  its first step compares them, by hash, with the zip's. A rebuild in between makes the pass worthless.
- **Run the release checklist before you give a build to anyone** (`docs/tests/RELEASE-CHECKLIST.md`, section "The
  test harness"). It exists because builds that passed ad-hoc tests failed on real players' PCs three times in one
  morning.
- Installing by hand: the zip's `Install Co-op+.cmd` (or copy `mod\*` into `<game>\bin64`). Logs: `bin64\cdmp.log`
  (native base) and `bin64\coopplus.log` (layer). `Diagnose Co-op+.cmd` zips both with names and ids removed;
  `python -I tools/triage-report.py <zip>` reads such a zip.
- The game ignores a polite close while at the title screen; scripts end it with `Stop-Process`. Its saves are in
  `%LOCALAPPDATA%\Pearl Abyss\CD\save`: back them up before any test (the mod plays co-op in its own save folders and
  never writes there, but your tests might).

---

## 5. When the game updates: porting to a new build

This is the job that decides whether the mod lives. Both DLLs check the exe at start (file version, PE timestamp,
image size) and stay off on any build they were not made for: the log says "Game reader DISABLED: unsupported game
build" and the game plays solo. Nothing breaks for players; nothing works either, until the port.

What a port is: every address of game code and data the two DLLs use (for the last port: 680 address literals in 66
files of the native base, 66 in 11 files of the layer and 39 in the unit tests, plus the byte arrays that prove each
hook site is the expected code, the message numbers, and a few structure offsets) has to be found again in the new
exe. Five ports of the shared world were done in this project (3576, 3663, 3732, 3840, 3850, after the first
bring-up on 3549 from ByJunter's 2976), each written up:

| Port | Write-up | How big it was |
|---|---|---|
| 2976 -> 3549 (first bring-up of the native base) | `docs/research/native-port-plan.md`, `native-port-3549.json`, `tools/native-port/README.md` | the biggest: no 2976 exe was at hand, so every address was re-found in 3549 from the recorded byte arrays, RTTI class names and ByJunter's name list |
| -> 3576 (6 Nov), 3663 (13 Nov), 3732 (19 Nov) | `docs/research/port-3576.md`, `port-3663.md`, `port-3732.md`, `port-gaps-3732.md` | about a day each (3663: started 03:25, a tested build posted 16:53 the same day); an audit after 3732 found ten groups of constants the ports had left at 2976's or 3576's values: mostly silent no-ops ("REFUSED, not hooked"), some live; several are still refused on 3850 (the log's start-up ERR lines for User2Stages D / S / F, GuestXVeto and "Game errors: logger not recognised" are these) |
| 3732 -> 3840 (26 Nov) | `docs/research/port-3840.md` | the hard one: a message layout changed (DoFrameEventReq's target entries), and the game itself began to crash in its mesh update lists with two clients; it was not finished when the next update came |
| 3840 -> 3850 (30 Nov) | `docs/research/port-3850.md` | small: no message number or structure field changed; a tested build was posted the next afternoon |

The older ports of the layer alone (3460, 3479, 3527, 3549) are in `docs/research/port-3460.md` and its siblings.
**The game was updated nine times in the six weeks of this project** (3446, 3460, 3479, 3527, 3549, 3576, 3663,
3732, 3840, 3850): whoever continues should expect to port about once a week.

The recipe, as it stood for the last port (details and the order of the scripts in `docs/research/port-3850.md`):

1. **Keep the old exe.** Copy `CrimsonDesert.exe` to `build/exe-archive/CrimsonDesert-<version>.exe` before Steam
   updates it (turn off automatic updates for the game, or copy the exe after every update). The tools map old to new
   by comparing the two files; with only the new exe a port is many times harder.
2. **Map the functions.** The working tools of each port are kept in `tools/native-port/port<build>/` (3663, 3732,
   3840, 3850); they expect to run from `build/port<build>/`, so copy the newest folder there first.
   `tools/native-port/make_port<NN>.py` then creates the tool set for the next build from it, and `fmap.py` pairs
   the functions of the two exes by their `.pdata` entries and masked code (98.8% paired automatically for 3850,
   92.3% for the large 3840 update).
3. **Check the message numbers** (`troc63.py`: the game's own name-to-number table; they changed in some updates
   and not in others) and the structure fields used (`structdiff`).
4. **Scan, judge, apply** (`p<NN>.py scan / judge / apply`): every address literal in both source trees is
   translated; "weak" rows are listed for a human to check (jump stubs of the game's code protection, data used
   only by diagnostics).
5. **Re-read every byte array** that guards a hook (`heads`, `stubbytes`, `pins`, body checksums). The code refuses
   to hook a site whose bytes differ ("REFUSED, not hooked" in the log), so a missed one shows up as a missing
   feature, not a crash.
6. **Unit tests** (they contain addresses too: `tests<NN>.py`), then build.
7. **Run the checklist's `fresh` step and read the log for refusals**, fix, repeat; then the full checklist.
8. Update the version texts (`README-shared-world.txt`, the build check's "made for game version"), package, post.

The older layer-only playbook (`docs/post-patch-playbook.md`, written for the two-worlds mod on 3460 / 3479) still
describes the basic methods (search a recorded head, RTTI for vtables, signatures for globals) and is worth reading
first. What tends to go wrong: template copies of a function (several identical bodies: map them through their
caller), a hook site whose bytes match but whose RIP-relative operand moved, arrays declared before their address in
the source (the scan missed them once), and constants in files that are off by default and so never fail a test.

---

## 6. What is not in the repository

- **The decompilation of the game.** A full Ghidra decompilation of build 1.0.0.3576 was made on the developer's PC
  and used for most of the research. It is the game's code, so it is **not published and will not be**. The scripts
  to make your own are in `tools/ghidra/` (Ghidra 12.2, JDK 25, a 24 GB heap; the exe's sections need the renaming
  `RttiFix.java` does before Ghidra finds the RTTI); the method is in `docs/research/reverse-engineering-3576.md`.
  The developer's topic notes written from the decompilation are private for the same reason; what they found is in
  the public research documents and in the comments of the code that uses it.
- **Game files**: no exe, no assets, no saves. The port tools need your own copies of the old and new exe.
- **Debug symbols** (`.pdb`) of the posted builds, tester report zips, test saves, logs: on the developer's PC only.
  A crash address inside `cdmp.asi` / `coopplus.asi` in a tester's log can be named only with that build's symbols
  (`tools/symaddr.py`); build your own package and keep its `-symbols-KEEP-PRIVATE.zip`.

---

## 7. If you want parts of this for another co-op mod

What is most likely to be useful on its own, and where it lives. (Credit applies to all of it: section 0.)

| Part | Why it may be worth taking | Where |
|---|---|---|
| ByJunter's native server on game builds 3549 to 3850 | his public code is for build 2976; here it runs on the current game, with every address re-found and each hook guarded by a byte check | `native-base/src/mod/game/` (offsets per build), all of `session2/` |
| The port toolchain | maps a whole code base of address literals from one exe to the next, with a judge that lists what a human must check | `tools/native-port/`, `tools/port/`, `docs/research/port-*.md` |
| Join from the title screen | a Co-op menu in place of the title screen, Steam lobby and invites, a build-id check, both games restarting into the shared world, direct play by IP (Radmin / LAN) with a per-invite secret | the layer's `render/` and `net/` (section "The Co-op+ layer") |
| A save model for co-op | co-op never writes the player's own saves; one co-op save per friend; the joined player keeps their own character and story | `docs/design/native-join-and-saves.md`, `docs/design/coop-worlds.md` |
| The far-from-host problem | NPCs, shops and minigames working for the joined player when the host is hundreds of metres away: user 2's own stages, per-NPC containment, AI hand-over between the two games, "ShopTwin" (a twin of the host's scene that the joined player's game runs for itself) | `native-base/src/mod/session2/` (section "The native base") |
| Per-player loot ("Lootr") | every world item takeable once per player, kept across sessions | `docs/research/lootr-across-sessions.md`, the layer's loot files |
| Story for two | each player's own quest progress, optional shared credit for a step both are on, a ready check so story scenes wait for both, hiding doubled story NPCs | `docs/research/shared-cutscenes.md`, `docs/progression-sync.md`, `ROADMAP.md` B09 / B10 |
| Crash guards for builds 3840+ | the game's own races that only show with two clients (mesh update lists, a released request, the allocator's free list), each guarded at the faulting instruction with byte checks | `native-base/src/mod/session2/guest_s3.cpp` |
| The player kit | installer / uninstaller that touch only `bin64` and back up saves, a vanilla switch, a one-click report zip with names and ids removed, a reader for those zips | `kit/coopplus/`, `tools/triage-report.py` |
| The test system | two copies of the game on one PC driven by scripts, a 32-step release checklist with about 1,900 checks, save and install safety checks after every run | `tools/harness/`, `tools/prepost.sh`, `docs/tests/RELEASE-CHECKLIST.md` |
| The research | how the game's client and server talk, message tables per build, stages and sequencers, schedules, saves, mounts, doors, minigames | `docs/research/`, `native-base/docs/` (ByJunter's, mostly Spanish), section "Research index" |

---

## 8. Timeline

| When (2026) | What |
|---|---|
| 31 Oct | Project starts on cd-coop-3446 (ByJunter's cdmp as ported by nouzert1): each player in their own world, the other one simulated. Game 1.0.0.3446 to 3479. |
| 1-6 Nov | First roadmap (T01-T48): Steam join, party scaling, loot, revive, duel and challenges, trading, the installer and report tool. First playtest (5 Nov), frame-rate fix (8 Nov). |
| 7 Nov | Full decompilation of 1.0.0.3576. The owner picks "the big update" (B01-B22): move onto ByJunter's native server, one shared world. |
| 10 Nov | First shared-world playtest build (377f2c97): the first two-PC test of the native base on a current game build. |
| 11-15 Nov | Five builds in one morning fail on testers' PCs in ways no test had shown; the release checklist is written. Ports to 3663. |
| 16-25 Nov | Port to 3732. Far-from-host NPCs, shops, arm wrestling, quest credit, Lootr across sessions, the 15-second host freeze fixed, two-PC sessions by Borque, Brycecco and Arcticwolf. |
| 26 Nov - 1 Dec | Game updates to 3840, then 3850 four days later; both ported; crash guards for the game's new mesh-list races. |
| 1-4 Dec | Arm wrestling against each other, voice chat, story scenes together on by default, objects no longer rebuilt by both games, a 50-minute travel session as a test. Last posted build 2f9dfe01 (4 Dec). |
| 10-11 Dec | The owner ends development. Final build bb7b02f9, this handoff, the credit term. |

---

## 9. The sections that follow

1. **Status by feature**: every roadmap item, what works, what is partly done, what was never started, the testers'
   findings, the owner's design decisions.
2. **The native base**: how a session works end to end, a map of `session2/`, the game facts the code relies on,
   settings, conventions, unit tests.
3. **The Co-op+ layer**: the join flow, a map from each player-facing feature to its source files and settings.
4. **Open problems**: each unsolved problem with its evidence, what was tried and the best next step.
5. **The test harness**: two copies on one PC, the checklist, writing a test, the safety rules.
6. **Research index**: every document and tool, by topic.

If you only have an hour: read section 1 above, "Open problems", and `docs/LESSONS.md`. If you want to build it:
section 4, then "The test harness". If the game just updated: section 5 and `docs/research/port-3850.md`.
