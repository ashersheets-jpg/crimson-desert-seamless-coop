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
  again only after a port (section 5). The port to 2.07.00 (exe 1.0.0.4014) was measured on the last day and not done: it is a large one (message numbers
renumbered again, 96.5% of functions paired) with a new obstacle (the game's class names are gone from the exe).
The measurements, a tool that follows the messages by their code instead of their names, and the steps are in
`docs/research/port-2.07.md`.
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

(Checked on 2026-12-11: a fresh `git clone` of `main` into an empty folder on the developer's PC, then exactly these
steps: the native base built and its 98 unit tests passed, the layer configured and built, both `.asi` files came
out. Not checked on a second machine.)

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

The parts, in the order they follow below:

- **10. Status by feature** (`docs/handoff/10-status-by-feature.md`)
- **20. The native base (`cdmp.asi`): a map for newcomers** (`docs/handoff/20-native-base-map.md`)
- **30. The Co-op+ layer (`coopplus.asi`): a map of the code** (`docs/handoff/30-coopplus-layer-map.md`)
- **40. Open problems: what is still broken or unproven, and what is already known** (`docs/handoff/40-open-problems.md`)
- **50 - The test harness: two copies of the game on one PC** (`docs/handoff/50-test-harness.md`)
- **60. Research index: every document and tool, by topic** (`docs/handoff/60-research-index.md`)

---

<!-- from docs/handoff/10-status-by-feature.md -->

# 10. Status by feature

Snapshot of 2026-12-10. Written from `ROADMAP.md`, `BLOCKED.md`, the KNOWN ISSUES part of
`kit/coopplus/README-shared-world.txt`, `docs/tests/RELEASE-CHECKLIST.md` and targeted reads of `PROGRESS.md`
(plus one source comment in `upstream/cd-coop-3446/src/mod/net/native_mode_text.h`). Where these files disagree,
section 7 says so. Deductions of mine are marked "(inferred)".

Build state when this was written (from `PROGRESS.md`):

- Last build posted to testers: `0.1.0-alpha+2f9dfe01`, game 1.0.0.3850, posted 2026-12-04 after checklist pass
  pp84: all 32 steps, 1865 checks passed, 0 failed.
- `7534cee8` (it carries an allocator crash guard, native a80206a) was packaged but NOT posted. Its pass pp85 was
  cut off after 26 of 32 steps: the 25 game steps that ran passed; `nosave retry stuck mismatch u2revive hostrevive
  lagrun` never ran; `static` failed one check because the native DLL was relinked after packaging.
- The final build `bb7b02f9` (the same code as 7534cee8 plus the credit notice and README texts) passed the package
  checks of its pass pp86 (`static`: 12 of 12). Its game steps could not be run: Steam was closed on the development
  PC that evening, and the game was patched to 2.07.00 the same day (10 Dec 2026), which switches every build for
  1.0.0.3850 off. So "passed in pp84" below is a statement about 2f9dfe01, the last build with a complete pass.

## 1. How to read this

Status key (the roadmap's own, plus `[-]` which the roadmap uses without listing it in its key):

| Mark | Meaning |
| --- | --- |
| `[x]` | done |
| `[~]` | built, but only partly tested, or it needs two PCs / a hands-on test |
| `[ ]` | not started (for a P1 sub-item: still open) |
| `[-]` | dropped by the owner |
| `[!]` | blocked (see `BLOCKED.md`) |

What "tested" means here:

- Unless a line says "testers, two PCs", a test is TWO COPIES OF THE GAME ON ONE PC, driven by scripts (keys, dev
  commands, a simulated pad). No internet between them, the same hardware, the same frame rate.
- `csNNN` / `tcBNNN` are single scripted two-copy runs. `ppNN` is a full release-checklist pass. A name in
  backticks such as `shop` is a checklist step; it passed in pp84 on 2f9dfe01. `docs/tests/RELEASE-CHECKLIST.md`
  has a table of what each step proves and what it does NOT cover: read it before trusting a step name.
- Never covered on the development PC (the checklist's own list): two different PCs and Steam accounts, a real
  internet link, AMD / Intel graphics cards, a real controller in a player's hands, sessions longer than about ten
  minutes (the only long runs are the four cs168 runs, see M02).
- A test named with an older game build (3576, 3663, 3732) was run before later ports. Not all were repeated on 3850.
- "Host" = the player whose game runs the world. "Guest", "joined player", "friend" and "user 2" = the other player.

Two designs, one roadmap:

- T01-T48 were written for the first design, "two worlds": each game ran its own world, the friend was a copy
  ("puppet") and enemies were relayed. Almost all of them were built and tested on 2026-11-03 on game 1.0.0.3479
  with a stand-in "echo peer" on one PC (`PROGRESS.md`, sections "## T01" to "## T48").
- On 2026-11-07 the owner picked "the big update": the native shared world (B01-B22), where the host's game runs
  the one world on ByJunter's server code. Testers got shared-world builds from 2026-11-10; the README describes
  that build. So a `[x]` on a T-task does not by itself mean "tested in the shared world". The tables below say
  which evidence is which.

## 2. What works today

Shared-world build. "Works" always means "under the test named in the second column".

| Feature | How it was tested | Id |
| --- | --- | --- |
| Install, update, uninstall, Vanilla on/off; the zip's files are the tested files | `static` (fake game folder, hashes, unit tests), `real` (real game folder, held at the title) | T27 (part), B22a |
| Co-op refuses to start (solo stays usable, reason shown) when the save redirect fails | tcB188 (3576), cs90 (3732) | B22a |
| Title Co-op menu, Steam party, Start Co-op, both games restart into the shared world ("Continue Our Co-op Save") | `fresh`; with frame generation `xess`, `fsr`, `latehook`, `display`. Testers, two PCs (Borque over Steam 2026-11-24; Brycecco + Arcticwolf 2026-11-25) | B01 |
| New Co-op Save (both start fresh) and Start From My Solo Progress | `newsave`, `solostart`. Testers, two PCs: a New Co-op Save through the prologue (2026-11-25, build 614591d0) | B01 |
| A friend on an early save joins and is moved beside the host; a friend with no save goes back to solo with a message | `lowsave`, `nosave` | B01 |
| Different Co-op+ builds are refused at the title | `mismatch` | T03 |
| Recovery: a second Start Co-op; a guest that never answers; the guest's game dying mid-fight (the host plays on) | `retry`, `stuck`, `leave` | T04, T07 |
| The join trip waits in the world while the host's server does not answer; fall guard for places only the host's game has | `stall` (a forced stall), `fall` | T19 |
| The same townsfolk for both players | cs67a Hernand (116-120 of 120 matched by key), cs27e Fort Windridge | B02 |
| The friend's own shop, alone with the host 330-440 m away and with the host beside the shopkeeper; greeting townsfolk | `shop`; buy and sell tcB166 / 167 / 170 (3576); greeting cs80c (3732) | B02a, B02b |
| Shared enemies: both hit and kill them, also 108 m and 484 m from the host; the friend's hits are no crime | `farfight`, `farfight2`, `crime` | B18 (part), T16 (part) |
| Enemies fight the player who fights them (AI hand-over); enemies no longer ~1 s behind on the friend's screen | cs40f, cs45a-e (3663) | B18 (part) |
| Loot "each their own" (Lootr): chests, bodies, gathered items; a chest share kept for the friend across sessions | `chest`, `loot`; tcB329 / 332; cs152 | B19 (Lootr part), T10 (loot part) |
| Give an item, trade a stack each, stake an item on a challenge | cs21a, cs34a / b, cs35b, cs36e (3663, one PC only) | B11, T18, B15 |
| Going down: death screen, Q instant revive, U checkpoint revive, for either player | `revive`, `u2revive`, `hostrevive` | T15 / B17 (part) |
| Silver lost when you get up by yourself (10 % seen; 25 / 50 / 100 are the same path, unit-tested); respawn at checkpoint or back to the friend | Penalty: cs97b, cs97c, pp46. Respawn option: respawn1 on the old two-worlds build; the roadmap calls it done | T26 |
| Map, inventory and pause menu do not pause the shared world | cs104b | T09 |
| No ~15 s host freeze when the friend loads in or teleports | csfz2; pp48 and its re-runs | T09b |
| Each player's own horse: call, mount, ride, seen by the other; the friend fighting from the saddle | `mounts`, `mountfight`. Testers, two PCs: riding "a solid 95 %" (Borque, 2026-11-26, a03a63b9; from `PROGRESS.md`) | B06, T25 (part) |
| Blackstar (the flying mount), both ways | cs18i; cs32e / f (by log) | B05 (part) |
| A door in a level the friend loaded first; breakable scenery shared both ways | `door`; cs165b / c | T23 (part) |
| Arm wrestling against the table's NPC, for each player (fee, grip, win, loss, Play Again, prize) | `armwrest`; cs103 | B14, T21 |
| Arm wrestling against each other at one table, sitting down one at a time, the friend first | `versus`; cs150e / h / m | B13 (part) |
| Rock-paper-scissors, race to the waypoint, hide and seek, hunting contest (the host's kills scored) | cs100, cs101c, cs102b, cs105 to cs105h | T41 (part) |
| Duel on a marked ground; 10 s outside it loses the round | cs43b | B15, T42 |
| Hold Interact on the friend: a menu with the challenges, give / trade and Leave (keyboard, simulated pad) | tcB209, tcB275 (3576), cs89 (3732) | B16b |
| "Go to my friend" and "Bring my friend to me", landing on the friend's recent path | cs106, cs106c, cs109 | T19 (part) |
| Each player's own quest progress in the shared world | tcB198 (3576); op6 / op7 (2026-11-12, `PROGRESS.md`: the guest advanced the story's first steps by itself) | B10 (part) |
| Shared quest credit for a step both players are on | cs93 against cs93b (one PC). Testers, two PCs: "worked on every step" of the prologue (2026-11-25) | B10 (part) |
| "Story scenes together": the FIRST scene of a story step waits for both; doubled story people hidden | Testers, two PCs: the cabin scene (2026-11-16). cs151g2; `newsave` | B09 (part) |
| The friend's map shows the host's explored land (fog share) | cs50d against cs50e | B04 (part) |
| The game's Photo Mode shows both players; no Co-op+ UI in the shot | cs38l; cs149 on 3850 | B16, T44 |
| NPCs bound by a host scene are un-hidden for the friend ("hide mirror") | pp50c. Testers, two PCs (2026-11-24, 2451dff5). Not yet seen on a boss | P1 |
| The remote player's run no longer freezes under lag | cs74b-d and `lagrun` (simulated lag only) | P1 |
| 45-50 minute active sessions, saves safe | cs168, cs168b, cs168d (cs168c: one guest crash, see M02) | M02 |

Maintenance items that are done: **M01** (constants the ports had left at older builds: fixed in 677c87bb, which
passed pp44, posted 2026-11-22; audit in `docs/research/port-gaps-3732.md`). **M03** (native unit tests green
again, 98 of 98 on 2026-12-04; five parsers still at 2976's layouts were each shown inert or diagnostic on 3850.
If one is ever switched on, port its layout first: the list is in ROADMAP.md under M03).

Roadmap `[x]` items whose evidence in the sources is from the OLD two-worlds build (2026-11-03, game 3479, echo
stand-in). The last column is what the sources say about the shared world:

| Id | Item | Evidence then | Shared world |
| --- | --- | --- | --- |
| T01 | Two-PC playtest pack | `docs/tests/PLAYTEST-1.md`, 60 numbered steps | Written for the old design; the shared world is tested with `docs/tests/RELEASE-CHECKLIST.md` (inferred) |
| T02 | Anti-cheat check and launch guard | a forced guard trip; `docs/research/online-integrity.md` | README "IS IT SAFE?" describes the same guard |
| T06 | Desync detection and resync | desync2, desync3 | The Co-op tab has "Resynchronise" (tcB339 names it); no shared-world drift test is named in the roadmap |
| T08 | Guest-return state diff | audit3 | Different in the shared world: co-op never writes a player's own saves; every checklist game step checks the saves (inferred) |
| T11 | Network stress | `docs/tests/stress-report.md` | Only `lagrun` |
| T12 | NPC / wildlife consistency | huntkill3 | Replaced by B02 (one world) and the hunting contest run cs105 |
| T14 | Partner party frame | frame3 | Listed in the README; hidden in Photo Mode (cs38l) |
| T20 | World-state rules | `docs/world-state-rules.md` | Written for two worlds; the README's SAVES section is the shared-world rule |
| T24 | Chat, quick messages, pings | chat7 | Quick message from the Co-op tab: tcB283 / tcB284 (3576) |
| T29 | Error messages | errors_test; `docs/error-messages.md` | Not re-audited in the sources read |
| T30, T40 | Settings, hotkeys, difficulty | settings_test | Settings are in the pause menu's Co-op tab; hotkeys are opt-in (`[keys]` in `coopplus.ini`) |
| T31 | First-run card | guide_test | The in-world key banner was removed (owner, 2026-11-10); the card's state there is not stated in the sources read |
| T32 | Ping / packet loss display | netq2 | A Display setting in the README |
| T34 | Player colours | colours_test | A Display setting in the README |
| T37 | Diagnose report zip, personal data removed | `tools/test-diagnose-redact.ps1` (9 of 9) | The testers' report zips are made with it |
| T38 | Post-patch playbook | `docs/post-patch-playbook.md`, `tools/port/post_patch_check.ps1` | The mod was ported to later game builds after it (3576, 3663, 3732, 3840, 3850 are named); whether the playbook itself was used is not stated |
| T39 | Spoiler guard | spoiler_test | A Saves & Story setting in the README |

Also in the README but not a roadmap item: Direct Play (Radmin VPN / LAN). `PROGRESS.md` (2026-11-07) says it was
not tested on two real PCs when it was built; later evidence was not looked up for this page.

## 3. Partly done

| Id | Feature | What exists | Missing or untested | What would finish it | Pointers |
| --- | --- | --- | --- | --- | --- |
| T10 | Loot and XP for the guest from shared kills | Loot shares (`chest`, `loot`). XP sharing was solved for two worlds on 2026-11-07 (`xp_share`) | No shared-world XP test is named in the sources read; a kill by weapon; what each player sees at a body | "Verified with the stand-in; needs two PCs for the real guest" | `BLOCKED.md` T10; `xp_share.h`, `guest_hits.cpp` |
| T13 | Boss mechanics audit | An audit table of 12 mechanics, revised for the shared world 2026-11-21 | No boss fight tested with two players | "The first five bosses encountered are verified" (two PCs) | `docs/research/boss-audit.md`; see B07 |
| T15, B17 | Teammate revive | Hold Interact by the downed friend revives (tcB208, 3576); bleed-out timer, progress line, credit; Q / U kept | A user check; a revive in a boss fight; the checklist's `revive` does not cover the friend's hold | "Revive works in a normal fight and a boss fight" (two PCs) | `net/coop_revive.*` |
| T16 | Crime, guards, bounty | Crimes are per player: the friend's vandalism and a murder made only the friend wanted (cs165); `crime` step | Theft (no script can take an owned item); a shared-bounty option was never possible | "Tested with theft and assault" | `BLOCKED.md` T16; AntiGrief |
| T17, B19 | Anti-grief | Lootr done (see section 2). Protected-person rule (a person the host talked to is safe from the friend's blows) seen in tcB356 (2026-11-11) | The protected-person drop not seen on 3850 (cs169b / c: protection set, but no blow reached the protected NPC) | "Each protection is tested": a tester swings at a person the host talked to | `docs/research/lootr-across-sessions.md`; `anti_grief_drop_user2_req` |
| T19 | Party travel and summon | Summon, Go to friend, landing on the friend's path, the stall wait, the fall guard | Cliffs, water, more regions; the root cause of one tester's host stall is unknown | "Tested from several regions including cliffs and water" | `net/landing_spot.h`; `stall`, `fall` |
| T22, B03 | World events and sieges | The Rodbel dock's "Reinforcements" event runs for both in ~25 checklist runs; Fort Windridge's soldiers fight both (cs27e) | A siege. Lead: forts re-occupied since patch 1.05 need a save with a liberated fort | "At least the most common event types are verified" | ROADMAP B03 note |
| T23 | Object sync | Doors (`scene_level_share`), breakable scenery, no more object "tug of war" (`ondemand_owner`, checked in every two-player step) | Gates, levers; loose pieces the friend knocks over stay put for the host (cosmetic, a fix design exists, judged risky); many breakables may be each game's own | "Each is tested with both players nearby" | ROADMAP T23 note (long); `ai_handoff`, `gimmick_event_dedup`, `docked_gimmicks` |
| T25 | Mount edge cases | Riding synced both ways; a ridden NPC horse handed to its rider's game | A horse killed under its rider (cannot be scripted); swapping; taming's last step is refused by the host's server (the friend is freed after 6 s, the horse most likely not tamed) | "Each case is tested"; a tester's taming | `docs/research/taming-refusal-3732.md`; `mount_sync` |
| T27 | Nexus release package | README, credits, changelog, bug-report form, mod-manager zip, install test on a fake game folder (13 of 13) | The Nexus upload itself, screenshots, a real Vortex install | "A clean-machine install-and-uninstall walkthrough passes" | `tools/test-install-fake.ps1`, `docs/release/nexus-page.md` |
| T28 | Mod compatibility | A table by kind of mod, the top 20 Nexus mods classified on paper, a launch notice | No run with a real third-party mod (downloads needed a signed-in Nexus account) | One two-copy run per popular mod | `docs/compatibility.md` |
| T33, B20 | Partner audio | The friend's swings and footsteps are played and heard on the host's game (cs42a, cs47 to cs48c) | Voices (effort / hurt sounds): the hook used could not answer it | A loudness measurement as in cs42a, or a tester's ear | ROADMAP B20 note |
| T35 | Resting together | No emotes (owner). Sitting / resting are each player's own actions | One check of a bench or campfire Wait with both players; open question: does the friend's Wait move the host's clock | A tester's check (the scripts never reached the pot's menu, cs157a-d) | ROADMAP T35 note |
| T36, B18 | Combat feedback | Kill feed; same damage for both on the same save (cs40c / d); AI hand-over; combat stream | Knockback, status effects and lock-on only "by eye", never checked | A hands-on look | `net/kill_feed.cpp`; `combat_follow`, `ai_handoff_fight` |
| T41 | More challenges | RPS, race, hide and seek, hunting contest work (section 2) | Fishing contest (blocked by the friend's fishing bug); the friend's own kills in the hunt (needs a bow, hands-on) | Fix fishing first (P1) | `net/coop_race.cpp` |
| T42, T43, B15 | Duel extras, scoreboard | Ring size setting, rematch memory, scoreboard and titles (two-worlds tests), wagers (cs36e), ring rule (cs43b) | Spectator camera (needs a third player, B21); co-op bounties not built; named arenas left for later | Not stated beyond the list | `net/scoreboard.cpp` |
| T45, B12 | Shared stash | Built on the host's own warehouse (owner, 2026-11-10); page and card in the Co-op tab | Never tested with an unlocked warehouse: no save has one | A save with the warehouse unlocked, or a tester | ROADMAP B12; `PROGRESS.md` 2026-11-10 |
| T47 | Voice chat (Steam) | Code written, off by default, push-to-talk unbound; one-PC tone test passed (cs158a) | Two PCs: nobody has said whether they hear each other | "The testers' two-PC answer" | `docs/research/t47-voice-chat.md`; `net/coop_voice.cpp` |
| M02 | A long active session | cs168 found three faults. (1) StoryDouble fault and (2) schedule-load cap: fixed in native 686eaba, clean in cs168b. (3) a respawn loop that stops all NPC hand-over: a per-slot quarantine was built (native d884cf9, in 2f9dfe01) | The quarantine is proven by unit tests only: the loop never came back. A separate rare guest crash in the game's allocator (1 in 4 long runs, cause not found) is only caught by a guard (native a80206a, not in a posted build as of this page) | "A second cs168 clean of (1) and (2) and, if the loop comes again, shows the quarantine" | ROADMAP M02; `PROGRESS.md` 2026-12-04 |
| B01 | Native shared world | Join from the title, restart into the world, a co-op save per friend, the package | Everything on the checklist's "never covered" list | No "done when" in the roadmap | `docs/research/native-coopplus-layer.md`; `native-base/` |
| B02, B02a, B02b | Same NPCs; the friend talks, buys, sells | Same people by key in two towns; own shop near and far; greeting | More towns; merchants' quests (none in the test saves); shop twins lost after a far teleport into a town whose shops the host already runs (a fix is in a worktree) | A hand check in more towns | `shop_twin`, `user2_shops`, `interaction_share`, `merchant_unhide` |
| B04 | Shared map and knowledge | Fog share on; `knowledge_grant` on for the host, passed by log with a test switch (cs154a) and ran clean in pp80-pp84 | A real learn in play | "A tester's real learn" (their host log shows GRANTED lines) | ROADMAP B04 |
| B05 | Other mounts and vehicles | Blackstar both ways | Bear, wolf, raptor, wagon, skiff, mech: no test save has one | Hands-on | `mount_sync` |
| B09 | Shared story scenes | The ready check for the first scene of a step; doubles hidden on both games; ON by default | Scenes that start from a TALK do not wait for both (design picked 2026-11-17, not built). While the host is in any talk, the friend's talks are refused: the fix (a per-player focus slot) is switched off again | Build the talk wait; make the focus slot safe for the host's story | `docs/research/shared-cutscenes.md`; `session2/story_double.cpp`; "BUG 2" in `docs/research/taming-refusal-3732.md` |
| B10 | Quest sharing | Own progress per player; shared credit on by default | A place of the HOST's story (the prologue's Abyss island, the castle's "shining gate") is not in the friend's game. `level_state_share` is on but never proven on a real story change | A tester session whose host log shows "COPIED to user 2" at such a place, and whether the place then exists | `docs/research/two-pc-cecco-arctic-1125.md`; `quest_route`, `quest_shared_credit`, `level_state_share` |
| B13 | PvP minigames | Versus arm wrestling (one shared bar) when the friend sits first | If the second player sits within ~15 s the first one's match can hang (one chair per table); a "seat hold" fix is written, no test result recorded. Shot contest, boxing, spear, cards: not built | A second table per match, or hold the second Participate until the first bar is up | `docs/research/b13-pvp-armwrestling.md`, `docs/research/b13-other-minigames.md` |
| B16b | Player interaction menu | Works on keyboard and a simulated pad; the README lists arm wrestling in it (so the roadmap's last "left" item looks done, inferred) | A real controller | Not stated | ROADMAP B16b |
| B22a | Save protection and installer | Installer reuses an existing ASI loader, backs up and hash-checks saves; the refusal path works (cs90) | The roadmap gives no "left" text but keeps `[~]` | Not stated | `kit/coopplus/install.ps1` |
| (no id) | Scene request handlers without a null test (found with a tester's host crash, 2026-11-18) | 2808, 2678 and 3141 guarded; the other seven traced as safe | The guard was never fired on demand | A crafted 2808 at the host's load | `scene_req_guard.cpp`; `build/port3732/nulltrace73.py` |
| P1 | Playtest findings | See section 5 | | | |

## 4. Not started, dropped, blocked

| Id | Item | State | Note |
| --- | --- | --- | --- |
| T05 | Drop-in mid-event | `[-]` dropped 2026-11-07 | Joining is from the title screen only |
| B08 | Join mid-fight / boss / cutscene / loading | `[-]` dropped 2026-11-07 | The same decision |
| B07 | Boss mechanics for two | `[ ]` | No boss save exists. Rematches exist since patch 1.05 (Journal, Memory Fragments, read with the lantern at the boss's arena) but no arena spot was found. A tester at a fragment gives the first two-player boss fight. First thing to check: which player's quest a kill credits, and whether the AI hand-over should leave bosses alone |
| T48, B21 | 3-4 players | `[ ]` | Sized only: the native base names ONE joined player in about 4150 places. The server side probably takes more users (unproven). `docs/research/b21-three-four-players.md` |
| B22 | Release (package, regression, GitHub, Discord) | `[ ]` | The parent task was never ticked; playtest builds were posted on Discord throughout. Whether the final build was posted is not in the sources read (see the top of this page) |
| T46 | Baby wyvern | `[!]` | The hatched wyvern is a pet only in this game version |
| T16 (part) | Shared bounty option | blocked | A crime cannot be put into the other player's record; shipped: bounty stays per player |
| T10 (part) | XP from shared kills | `BLOCKED.md` says solved 2026-11-07 | For the two-worlds build; see T10 in section 3 |

`BLOCKED.md` still lists T18, T21, T26 (penalty part) and T45 as blocked. Those entries describe the two-worlds
build and are out of date: the roadmap marks T18, T21 and T26 `[x]` and T45 `[~]` (section 7).

## 5. Playtest findings (P1)

The P1 list in ROADMAP.md, in its order. "Fixed" names the commit or build the sources name.

| # | Finding (who, when) | State | Detail |
| --- | --- | --- | --- |
| 1 | The friend saw a boss's health bar and effects but not the boss or its minions (Brycecco, 2026-11-23, two PCs) | Fix shipped, not confirmed on a boss | Hide mirror, native aa9bd2f / 6f90262. Reproduced on one PC, fixed in pp50c, seen working on two PCs for ordinary NPCs (2451dff5). Roadmap box still `[ ]` |
| 2 | The friend's progress was not kept (the host's PC had three Steam accounts' save folders) | Fixed, untested | Native af4cdfb. Never run with several folders |
| 3 | A failed horse taming left the friend with no input | Partly fixed, untested on a real taming | The scene end is copied to the friend and the friend is freed 6 s after the refusal (native c63f8b4). Why the last step is refused: see T25 |
| 4 | Horses: the host saw the friend's horse invisible; the friend saw the host's away from the host | Fixed | `horse_follow` and `mount_sync` ported to the current packet sizes (cs63c); the ride rule in 4394b014 and later. Borque on two PCs, 2026-11-26: riding "a solid 95 %" |
| 5 | City NPCs sitting on benches stand in a T-pose on the friend's screen | Open, not reproduced | Lead: `GuestSeqRestore` swaps a seat animation it cannot find for a wait; a scene "twin" may be the fix |
| 6 | The friend's name tag stood off to the side on the host's screen in the prologue | Fixed (layer 76a0fda, 2026-12-03) | The tag is not drawn while the camera matrix is odd; the cause of the odd matrix is unknown |
| 7 | The friend cannot interact with townsfolk | Fixed for shops and greetings (cfaa3a69) | Left: shop twins lost after a far teleport; talks that belong to a host scene (only the arm-wrestling table was seen, fixed with B14) |
| 8 | The NPC keeps walking while the friend talks to it | Fixed by log, not seen by hand | Talk rule, native 9b9bad7 (`ai_handoff_talk`); the `shop` step checks the hand-over |
| 9 | The friend cannot fish or mine | Open | Every world gimmick is controlled by the host's user, so the friend's game runs none of its events. A design ("GimmickHandoff") and a draft are in `docs/drafts/gimmick-handoff/`. Needs one real cast with `frame_probe` on |
| 10 | The host's armour dye is not seen by the friend | Open | Nothing broadcasts a dye; the planned fix re-sends the dyed item to the friend. Needs one capture of a real dye (scripts never opened the dye screen) |
| 11 | A tree the friend cuts down shows twice for the host | Open, not reproduced | A likely cause (both games rebuilding each other's objects) is fixed by `ondemand_owner`; no script could fell a tree on 3850, so it is unconfirmed |
| 12 | Carried animals are not synced | Fixed for partridges | `attach_follow=carry`, on by default (cs68f, cs69a). Not seen: a long carry on the other screen; kiwis, goats |
| 13 | The other player's running animation freezes, out of town | Fixed under simulated lag | `remote_interp_char` (native 6695412), `lagrun`. No two-PC confirmation in the roadmap |
| 14 | Borque's list of nine (2026-11-18) | Mixed | (1) dye vendor / goblin trader missing: fixed (7f58ad0). (2) talk greyed out: unanswered (wanted state?). (3) friend's horse invisible: fixed. (4) taming never ends: see 3. (5) hand drill, (6) fishing: open, see 9. (7) small animals not caught: a catch rule in 26bf2c71. (8) carried catches float: see 12. (9) the friend's cart invisible: ride rule built, a cart never seen |
| 15 | After "Enter the cabin" the host got no bear fight and the friend's NPCs went idle (JackyChan004 / D3vils, 2026-11-18) | Fixed (62f49d19 and later) | `user2_revive_manager=1` (cs44j). Later testers played past the cabin on two PCs (inferred from B10's 2026-11-25 note) |
| 16 | Small "desync hitches" in the other player's animation (Jay, 2026-11-17, an older build) | Open | Probably the same family as 13; never measured |
| 17 | On a new co-op game the friend cannot use the inventory or pick up items (Crusader, 2026-12-03) | Open, likely the game's own | In the story's opening the inventory opens on NEITHER game (cs166); zips were promised, not received |

Tester findings recorded elsewhere in the roadmap or in `PROGRESS.md`:

| Finding | State |
| --- | --- |
| Endless loading screen at the join when the host's server stopped answering (Borque, 2026-11-25) | Handled (`stall` step); why his host stalled is unknown |
| The host saw the friend's horse and rider frozen at the mount spot (Borque, 2026-11-24) | Fixed (native 15ba2ed, cs114c) |
| The friend cannot follow the host to the Abyss island or through the castle's "shining gate" | Open (B10); the fall guard stops the fall through the world |
| The host took no damage in the prologue's fights | Open, unverified; maybe the game's own prologue protection |
| Three host story steps stopped on build a03a63b9 (a pendant, a castle door, a mission) | The suspected cause (per-player focus slot) was switched off; not proven |
| The friend could not move after dyeing a cloak at the dye vendor (Borque, 2026-11-26) | Open; workaround: open and close a menu |
| Arm wrestling in SOLO with Co-op+ installed left the character jumping (Edward) | Not reproduced. True solo could not be run in the tests; the host alone in its co-op world could not open the table at all (cs167) |
| No Co-op menu at the title with frame generation (2026-11-11 / 12) | Fixed (3c46bec5; on a tester's AMD card the menu showed from 47135b83); `xess`, `fsr`, `latehook` guard it |

Other known issues from the README that have no roadmap line: the friend's time of day can differ from the host's
at the very start of a New Co-op Save (cosmetic); after any game update the mod switches itself off until ported.

## 6. Decisions the owner made

| Date | Decision | Where recorded |
| --- | --- | --- |
| 2026-11-07 | The "big update": build the native shared world first. Nothing of it ships until every picked task works; the guest must see and use every NPC the host does | ROADMAP section 5 |
| 2026-11-07 | Joining is from the title screen only; mid-game join dropped (T05, B08) | ROADMAP B08 |
| 2026-11-08 | Quests (after a Discord poll): each player keeps their OWN quests and story (option 3); optional shared credit when both are on the same step (option 2). Rejected: copying every completion; host-only missions | ROADMAP B10 |
| 2026-11-08 | The guest uses merchants with its own money and stock (B02b). Plitos's save protection and installer are required for the release (B22a) | ROADMAP B02b, B22a |
| 2026-11-09 | Challenges and player-to-player actions go in a hold-Interact menu on the other player (B16b) | ROADMAP B16b |
| 2026-11-10 | No in-game invite or join, no key banners in the world; challenges by hold-Interact; the co-op panel merges into the menu's Co-op settings | `PROGRESS.md` 2026-11-10 00:50 |
| 2026-11-10 | World items are per player ("Lootr": each can take each item once) instead of protecting quest items. The shared stash is the host's own warehouse | ROADMAP B19, B12 |
| 2026-11-12 | A New Co-op Save is a fresh save for BOTH players | `PROGRESS.md` "Decision 2026-11-12" |
| 2026-11-12 | ByJunter's native base with this project's changes is public in the repository (`native-base/`) | `PROGRESS.md` 2026-11-12 |
| 2026-11-13 | Shared story scenes use a READY CHECK: the trigger waits until both are there and both press, then each game plays it | `PROGRESS.md` 2026-11-13 (the roadmap dates the feature 2026-11-14 / 15) |
| 2026-11-14 | Checklist rules: finish a pass past failures; test-kit-only fixes re-run only affected steps; post less often | `docs/tests/RELEASE-CHECKLIST.md` |
| 2026-12-01 | PvP arm wrestling: each player in their own match at a table, one shared strength bar, the faster masher wins | ROADMAP B13 |
| 2026-12-01 | No emotes. Photo mode is done when both stand where they really are and no Co-op+ UI is in the shot | ROADMAP B16, T35 |
| 2026-12-02 | "Story scenes together" on by default once the doubles fix passed (it did, cs151g2). Shared quest credit on by default. Tests may save into the test co-op world only. No boss or warehouse save exists, so B07 and B12 wait for testers | ROADMAP B09; `PROGRESS.md` 2026-12-02 10:30 |
| 2026-12-10 | Development ends. Anyone using this work must credit "Asher Sheets and his Discord playtester team" (`NOTICE.md`) | `PROGRESS.md` last section |

Calls made during development WITHOUT the owner (`PROGRESS.md` marks them "DECIDED BY ME" or "mine"):

- 2026-11-17: B16 = group photo only. Talk scenes = "option 2" (the talk waits for both, the host talks first, then
  the friend talks to the same person): chosen, not built. Duel arenas = the duel ground.
- 2026-11-25: the per-player focus slot (`user2_focus_slot`) off again after three host story stops on a03a63b9.
- 2026-12-03: loose objects the friend knocks over stay a cosmetic known issue.

## 7. Where the sources disagree

- `BLOCKED.md` lists T18, T21, T26 (penalty) and T45 as blocked; ROADMAP.md has T18 / T21 / T26 `[x]` and T45 `[~]`
  (delivered in the shared world as B11, B14, the silver penalty, B12). `BLOCKED.md` was not updated.
- T10: `BLOCKED.md`'s heading says the XP part was SOLVED 2026-11-07, its body still says `shared_xp=0` by default,
  and `PROGRESS.md` has both "defaults to 0" and "=1 by default" notes. No shared-world XP test was found.
- M02: ROADMAP.md says the quarantine is "reviewed, not built yet"; `PROGRESS.md` (2026-12-04) says it was built
  (native d884cf9) and is in the posted 2f9dfe01.
- B01's heading says "Steam and two PCs untested"; the P1 and B10 notes record tester sessions on two PCs over Steam.
- B09: ROADMAP.md says the friend's talks during a host talk were FIXED 2026-11-25 (cs128). The README, the
  checklist doc and a source comment in `native_mode_text.h` say that fix was switched off again the same evening.
- Taming: the README says "this build has a new fix ... not yet tested". The fix it means is the per-player focus
  slot, which the source comment says is off; only the 6-second release is active (inferred).
- README: "Boss fights are not tested with two players yet". Testers did reach boss fights on two PCs (P1 item 1;
  the host-takes-no-damage report). True reading: never tested by the developer, tester reports only.
- T44's note still says posing / emotes come "after the release"; B16 records the owner's later "NO emotes".
- T47: `PROGRESS.md`'s "## T47" section says "not started"; ROADMAP.md says the code is written and cs158a passed.
- `docs/tests/RELEASE-CHECKLIST.md` (`static` row) speaks of 31 old-fixture unit test failures; M03 says all pass.
- P1 item 4 is `[~]` "not yet seen on screen" in ROADMAP.md; `PROGRESS.md` has Borque's two-PC "fixed" report.

## 8. Every roadmap id, by mark

- `[x]`: T01 T02 T03 T04 T06 T07 T08 T09 T09b T11 T12 T14 T18 T20 T21 T24 T26 T29 T30 T31 T32 T34 T37 T38 T39 T40
  T44, M01 M03, B06 B11 B14 B16.
- `[~]`: T10 T13 T15 T16 T17 T19 T22 T23 T25 T27 T28 T33 T35 T36 T41 T42 T43 T45 T47, M02, B01 B02 B02a B02b B03
  B04 B05 B09 B10 B12 B13 B15 B16b B17 B18 B19 B20 B22a, P1, and the scene-request-guard item without an id.
- `[ ]`: T48, B07 B21 B22.
- `[-]`: T05, B08.
- `[!]`: T46.

---

<!-- from docs/handoff/20-native-base-map.md -->

# 20. The native base (`cdmp.asi`): a map for newcomers

What this is: a guide to `native-base/` (ByJunter's "Crimson Desert Multiplayer native server", GPL-3.0, written for
game build 1.0.0.2976, ported by this project to 3549 -> 3576 -> 3663 -> 3732 -> 3840 -> 3850 and extended).
`native-base/` is the published copy of the working tree `upstream/cdmp-native/` (`tools/sync-native-base.sh`).
The Co-op+ layer (`coopplus.asi`) is described elsewhere; here only its interface as seen from this side (end of 1).

Everything below is taken from the files named. "(inferred)" marks a deduction nobody verified. Read these four
warnings first:

- **Numbers in comments are mostly build 2976's.** Header comments, log strings and ByJunter's documents quote
  2976's addresses (RVAs) and 2976's message numbers ("2661", "2322", "2005" ...). The constants in the code hold the
  current build's values. `docs/research/port-gaps-3732.md` calls the stale log strings "cosmetic, misleading".
- **The namespace `cdmp::game::build_2976` keeps its old name** but holds the ported (3850) values; the few
  leftovers at older values are listed in `docs/research/port-gaps-3732.md`.
- **`config.h` defaults are not what players run.** Almost every `[session2]` key defaults to off; the Co-op+ layer
  writes the whole `cdmp.ini` for each launch (section 4). "ON (layer)" below means "on in the ini the layer writes".
- **ByJunter's documents are Spanish** (`native-base/docs/`, about 600 files). Start with
  `native-base/docs/OPCION-D-EMULADOR.md` (the design hand-over; "option D" = this whole approach) and
  `native-base/docs/ROADMAP.md`. Glossary: anfitrion = host, invitado = guest, hilo = thread, partida/guardado = save,
  escena = scene, horario = NPC schedule, tendero = shopkeeper, montura = mount, pendientes = open items.

Labels you will meet everywhere: **user 2** = the joined player on the host's server; **session 2** = its server
session; **P1..P10** = the pieces of option D; **P8** = the guest's "thin client"; **E0..E4** = bring-up stages;
**C2** = identity, **C4** = leaving and re-entry; **D-53** = the child hold; **S1 / S2 / S3** = three root problems
on the guest (scenes, the loading milestone, an NPC's first action); **option U / U-1** = user 2's own stage manager
far from the host; **M / X** = on the guest, its own stage manager / another character's; **take_frame** = the mod's
replacement of session 2's Send; **subject** = "this server request is user 2's"; **S25..S46** = ByJunter's test
sessions; **tcB.. / cs.. / pp..** = this project's test runs; **B.. / T..** = this project's roadmap tasks.

---

## 1. The idea in one page

The game is an MMO client and an MMO server in one process, talking through an in-memory loopback with byte
messages ("Troc"), unencrypted. The server has full multi-user machinery but serves one fixed session. The native
base gives the host's server a second session and carries the guest client's messages to it.

**1. Load.** `src/mod/dllmain.cpp`: Ultimate ASI Loader (a `winmm.dll` proxy) loads the asi into every process in
`bin64` that imports winmm, the game's `crashpad_handler.exe` included, so `DllMain` runs the mod only when the exe is
`CrimsonDesert.exe` (or the test variable `CDMP_TEST_HOST` is set). `DllMain` does nothing but start one worker
thread (`cdmp::start`, `src/mod/mod.cpp`).

**2. The worker** (`mod.cpp`, `worker`), in order: read the role (`CDMP_ROLE`, below), open the log, pick the ini,
log the game's version / image base / PE timestamp; when co-op is on, read `[session2] coop_save_dir` straight from
the ini and install the save redirect **before anything else** (the game reads its save list early); compare
`config_layout_size()` with `sizeof(Config)` (a stale object file once read the config at wrong offsets: nothing is
installed on a mismatch); `load_config`; with `[session2] enabled=1`, call each module's `*_start` / `*_configure`
(many start their own thread that waits until the local player has been in the world for 3 s); start the late-init
thread; then become the network loop (`run_network`).
`late_init` waits for `WorldSystem` and a visible game window plus 5 s, then installs the sniffer, the overlay and
`session2::install` (hooks installed during the game's start-up hung it).

**3. Build check: there is no single gate.** Every module compares the image base (fixed `0x140000000`) and the PE
`TimeDateStamp` with `kPeTimestamp` (`src/mod/game/offsets.h` and `src/mod/session2/offsets_s2.h`: `0x6B0D18E9` =
1.0.0.3850), then the first bytes of every function it will hook or call. On another build each one logs and stays
off: "Game reader DISABLED: unsupported game build", "Sniffer: unsupported game build, not installed", "Session2:
unsupported game build; option D stays off", "Session2 guest: unsupported game build; P8 off". By design nothing in
the game's code is patched then and the game runs as a normal solo game (a few small guards rely on their byte
check alone, without the stamp). Modules that were never ported compare against
`kPeTimestampUnported` (`0x6AB28F00`, build 2976) and are therefore permanently off today (list in section 2, N).
(inferred) The save redirect hooks KernelBase, not game code, and is installed before any build check, so an ini
left in Host / Guest mode would still redirect saves on an unknown build; the layer writes Solo after a session.

**4. Roles.** Three separate things, easy to confuse:

- *The mode* is what the ini says: `[session2] enabled=0` = solo (nothing hooked); `enabled=1` with the host stages
  (`create_session`, `accept_tunnel`, `share_field`, `relay_fix` ...) = host; `enabled=1 guest=1 guest_mode=remote`
  = guest. Host stages and guest stages never run in one process (`mod.cpp` refuses the mix). `[net] role` and
  `transport` (steam | udp) set the link's direction. Option D also refuses to run with `[coop] enabled=1` (the old
  "copies" model in `src/mod/net/`: kept, off; only its sniffer and some crash guards are reused).
- *Who writes the ini:* the Co-op+ layer. `upstream/cd-coop-3446/src/mod/net/native_mode_text.h` holds the complete
  text for Solo / Host / Guest; the layer writes it at the title, restarts the game, and writes Solo again
  afterwards (`docs/design/native-join-and-saves.md`). The role is a process role because the guest's client
  connects to a server about 30 s after launch, before any menu. I found no separate "launch file" on the native
  side: the ini is it.
- *`CDMP_ROLE`* (environment variable, `host` | `guest`; `src/mod/role_logic.h`) exists only for two copies of the
  game on one PC (the test harness): it selects `cdmp.<role>.ini`, tags every file name (`cdmp.host.log` ...), forces
  the save redirect from the first instruction (the game is ended if it cannot be installed), and keeps the game's
  short-lived second `CrimsonDesert.exe` inert through a named mutex. A typo in the value keeps the mod off.

**5. The host's server** (`src/mod/session2/session2.cpp` `install()` switches the pieces on in order;
`src/mod/session2/server.h/.cpp` holds them):

- P1 *session 2*: a second `NwVirtualAsyncSession`, built like the game's own on the game's ServerRunThread, with a
  private copy of its vtable whose Send (vf9) is the mod's. Session 1 (the host's own client) never passes through
  mod code.
- P2 *input*: a guest request is laid out in a packet buffer like the client's own, tagged, and pushed to the
  server's input queue; a mid hook at the entry of `ServerNet::OnRecvPacket` swaps the session argument for session 2
  when it sees the tag.
- P3 *output*: what the server writes to session 2 is copied out by the mod's Send ("take_frame") into an outgoing
  queue. Many feature modules filter, hold or add packets at this point.
- P5 *relay fix*: the "to everyone near, except one" recipient finders are emptied in the shipped game; while user 2
  is logged in they collect the near sessions again, minus the one whose user controls the actor.

Threads, as the comments describe them: the game's **ServerRunThread** pops the input queue, calls OnRecvPacket
and runs the synchronous requests itself (move, start action ...); deferred requests (every login ...) and timers
run on **other server threads**; take_frame runs on whichever of them sends; the host's **client NetworkThread**
is hooked once per loop turn (<= 16 ms) and is where the mod allocates the packet buffer (with that thread's own
game heap) and pushes it, exactly as the native forwarder does there (`inject_logic.h` explains why: no game heap
work on a mod thread). The mod's own threads: the worker / network loop (`tunnel_on_packet`, `tunnel_tick`), the
sniffer's writer thread (feeds read-only "taps"), one thread per feature module, the log writer. Rule from
`OPCION-D-EMULADOR.md`: never run server code from a thread of the mod.

Every request of user 2 passes `offer()` in `session2.cpp` before the server sees it: a policy chain that drops
what a guest must never send (shutdown, set-time, cheats, save / new-game requests outside the own-save rules,
its fast-travel reload unless routed, weather writes when blocked) and lets story gate, anti-grief, Lootr, the
quest policy and the sequencer filter take or trim requests. Outcomes are Hold (offer again, in order), Drop, or
Stop (an exception inside game code: injection ends for the run, no logout by injection).

**6. The link.** `src/common/`: `client_session` (handshake, RTT, reconnect, both ends must be the same mod build),
`reliable` (ordered, exactly once), `transport.h` with `udp.cpp` and `src/mod/net/steam_transport.cpp`,
`troc_frame` + `troc_link` (Troc packets in batches as one reliable message; optional LZ compression; a capability
packet; "control states" 1-18 that are not game messages: host ready / dead, the host's character key, mount
events, the own-save transfer 6-11, weather 12, re-entry 13-14, tree bend 15, NPC categories 16, hide mirror 18).

**7. The guest's tunnel** (`src/mod/session2/guest.h/.cpp`, P8). An install thread waits up to 2 minutes for the
client's network functions to show the expected bytes (the game's code is decrypted in place after start) and for
`ClientNet`, then hooks: (out) the entry of `NwVirtualSyncSession::Send`, the only client -> server funnel: each
frame is copied to the tunnel and its buffer handed back as the server would; (in) one instruction of the client's
NetworkThread loop: `guest_pump` feeds the host's packets to `ClientNet::OnRecvPacket` on that thread, a bounded
number per turn (`guest_inbound_logic.h`). The mod's network thread (`guest_deliver`) only parses and queues. The
choice local / remote is made **per client connection**: when the client connects, the tunnel must be up and the
host must have said "ready", or that connection stays local (a normal solo game) for the whole run. If the client
connected before the hooks went in, the log says so and the game must be restarted. Before delivery `deliver_all`
runs the guest-side filters (schedule files loaded first, shop twins, docked gimmicks, the sequencer delivery gate,
private packets consumed).

**8. Login of user 2.** The guest client's own native login travels through the tunnel: cryptogram exchange
(encryption is present but off), `LoginUserToFieldServerReq`, `LoginCharacterToFieldServerReq`, field move,
loading complete. The host changes only what a second user breaks: the account number in the login (never the
host's 0: the server would take it for a relogin); `identity_fix` (every character gets the same characterNo from
the server, user 2 gets its own); `guest_save_host` (user 2's slot loads are remapped to slot 204); `field_share`
(the server refuses a second user per field: two entry hooks put user 2 into the host's field); `clock_gate`
(user 2's travels and loads never publish the world clock; before it, its login froze the host's world at
midnight); the holds of `child_hold` (who is told about which actor, and when); `observer_milestone` (the
"all pre-load sequencers played" message an observer of a field never gets natively, without which its loading
never ends); on the guest `slot_refresh` rebuilds the title's Play / Load slot table, since its own server never
ran a login.

**9. Saves.** Three layers, all fail-closed:
- `save_hooks.*` + `src/common/save_guard.*`: inline hooks at the entry of the KernelBase file functions.
  `save_guard=redirect` rewrites every path under `%LOCALAPPDATA%\Pearl Abyss\CD\save` to a stand-in folder; the
  real save folder is never written by either role. If the redirect cannot be installed, co-op is **refused** for
  the launch and the game stays solo (`refuse_coop` in `mod.cpp`).
- The co-op world: `coop_save_dir` / `coop_save_seed` (keep | copy | new) make the stand-in a folder kept between
  runs (one per friend); `coop_world_logic.h`: a world made with seed "new" carries a marker and the friend plays
  that world's own character instead of its uploaded solo save. `host_save_export.*` can archive sandboxes.
- The guest's own save (`guest_own_save`): the guest uploads its slot (`guest_save_guest.*`, wire format in
  `guest_save_wire.h`), the host stages it as slot 204 and loads / saves it there (`guest_save_host.*`), and each
  save result travels back (`guest_save_tunnel.*`) into a mailbox folder on the guest's PC.
`report_guard.*` cuts the game's error reporter while any of this runs (a failed save would send save files).

**10. Leaving.** The guest's client sends its native goodbye (`LogoutSessionToServerReq`; with the own save active
it first waits behind one manual-save request for the final save). `offer()` hands the server exactly one such
logout for session 2 (`server_logout_user2`); the server runs its own logout and the answers travel back. A lost
link makes the host do the same (with a final save first). On the guest, `guest_goodbye_logic.h` decides what to do
when the host cannot answer: at the title it answers locally; with a field of the host loaded it ends the process
(`guest_goodbye_end=1`: a local answer crashed the game). After a logout the tunnel stays dead for that run unless
`reconnect` / `rejoin` are on (`guest_lifecycle.*`: epochs and a read-only "barrier" that proves the native logout
finished; `rejoin_logic.h`); the layer's ini does not turn them on, it restarts the game into Solo instead.
`ai_handoff`'s departure sweep gives the NPCs the leaver's game was running back to the host.

**Interface to the Co-op+ layer, from this side.** (a) The ini the layer writes. (b) `[sniffer] enabled=1` (the
layer's packet bridge) and `[overlay] enabled=0` (only one Present hook: the layer's). (c) C exports the layer
finds with `GetProcAddress`: `cdmp_coop_refused_reason` (`mod.cpp`), `cdmp_inject_c2s` / `cdmp_inject_s2c` /
`cdmp_interaction_refused` (`net/troc_sniffer.cpp`), `cdmp_own_waypoint` (`net/local_capture.cpp`, not read by me),
`cdmp_field_info_key` (`session2/far_travel.cpp`), `cdmp_guest_own_save_state` (`guest_save_guest.cpp`),
`cdmp_chest_events` (`lootr.cpp`), `cdmp_server_stalled_ms` / `cdmp_user2_load_settled` (`server.cpp`),
`cdmp_story_gate_state` / `cdmp_story_gate_press` (`story_gate.cpp`), `cdmp_stash_slots` / `cdmp_stash_list`
(`trade_probe.cpp`), `cdmp_guest_travel_to` (`ui_pause.cpp`), `cdmp_shutdown` (`dllmain.cpp`, test host). (d) A
private call into the host's **server thread**: an item-move request (`MoveItemInventoryToOtherInventoryReq`) whose
"entry" is `0xC0DE0001`..`0xC0DE0009` is taken by `trade_probe.cpp`'s worker hook and means give, stash deposit /
withdraw / list, Lootr add, chest scan, chest shares, the AI hand-over's tick, the death penalty. This is why
`trade_probe` is on by default although it is named a probe.

---

## 2. Module map of `src/mod/session2/`

About 280 files. Convention: `x.h` (the header comment is the module's documentation: read it first) + `x.cpp`
(hooks, threads) + `x_logic.h` (pure decisions, no game, no Windows: unit-tested). Most keys take `0 | probe | 1`:
probe decides and logs "would ..." and writes nothing.

**A. Connection and tunnel** (core; ON for host / guest)
- `session2.h/.cpp`: host switchboard: `install()`, `offer()`, `tunnel_tick`, the sniffer tap fan-out, C4 driving.
- `server.h/.cpp`: session 2, injection, take_frame, relay fix, the logout, guest epochs.
- `inject_logic.h`: the queue between the mod's network thread and the game's NetworkThread; Hold / Drop / Stop.
- `guest.h/.cpp`, `guest_inbound_logic.h`: the guest's Send hook, pump, per-connection decision, delivery.
- `guest_goodbye_logic.h`, `guest_lifecycle.h/.cpp`, `rejoin_logic.h`: leaving; re-entry (off in the layer's ini).
- `offsets_s2.h`: the core's addresses, struct offsets and byte heads. `report_guard.*`: the reporter cut.

**B. Login, identity, field** (ON)
- `identity_fix.*` (user 2's own characterNo; fail safe: its logins are refused if the fix cannot install),
  `identity_probe.*` (read-only; it owns two entry hooks other modules share), `field_share.*`, `clock_gate.*`,
  `slot_refresh.*`, `observer_milestone.*` + `observer_milestone_reload_logic.h` (the loading milestone, also for
  user 2's reloads and revives), `travel_probe.*` (the loading-owner alias, default on; the rest read-only).

**C. Saves** (ON): `save_hooks.*`, `host_save_export.*` + `host_save_logic.h` (default `host_save=sandbox`: no
archive), `guest_save_host.*` + `guest_save_logic.h`, `guest_save_tunnel.*`, `guest_save_guest.*`,
`guest_save_wire.h`, `coop_world_logic.h`.

**D. Who is told about an actor, and when** (ON, host). An actor announced to a client before its controller gave
it a first action ("restore byte 0") crashed native readers; a record must never arrive before its parent's; an
NPC's per-actor packets must not arrive before the NPC.
- `child_hold.h/.cpp`: one wrapper on the server's `NotifyAppear` and a release after `StartActionReq`. Keys:
  `child_hold` (users' pets, horses, companions), `observer_hold` (NPCs a user controls), `character_hold` (a main
  character), `observer_load_defer`, `observer_hold_family` (parents first), `child_settle_ms`,
  `publication_gate`. Helpers: `child_settle_logic.h`, `family_order_logic.h`, `publication_gate_logic.h`.
- `observer_hold_acks.*`: keeps a withheld NPC's packets and queues them right behind its announcement.
- `observer_hold_scene_order.*` + `hold_scene_order_logic.h`: user 2's trade scenes wait for their NPCs.
- `reannounce_logic.h`: the guest asks for a child its client failed to create (see the note under N).

**E. User 2's surroundings far from the host ("option U")** (ON, host; the largest and most delicate group).
Natively only the field owner's stage manager spawns schedule NPCs, and the NPC collector keeps actors only near
the owner, so the world died about 250 m from the host.
- `user2_funnels.*`: sets the thread-local *subject* at the server's `ExecuteTroc`; detours of `ServerField` vf40 /
  vf48 answer user 2's own quest / stage manager for chosen callers; also the fast-travel route (F3), the revive
  manager (F4), and the off-by-default `rank_permit`, `quest_per_user`, `kill_loot_per_user`, `quest_policy`.
- `user2_stages.*` (+ `user2_stages_logic.h`, `fast_rearm_logic.h`): arms user 2's own manager when it is >= 10
  cells from the host for 10 s, drains it at <= 7 cells for 5 s, at its loads and logout; `user2_timer_route`;
  `user2_npc_control` (NPCs born for its stages get user 2 as controller).
- `world_anchor.*`: user 2's character in the field's second "world observer" slot of the NPC collector.
- NPC containment (ported from ByJunter's S33-S35): `npc_activation_logic.h`, `npc_retirement_logic.h`,
  `npc_action_probe.*`; keys `npc_activation`, `npc_action_evidence`, `npc_containment_guard`, `npc_degradation`.
  Families and road travellers (`npc_family_logic.h`, `npc_family_vehicles_logic.h`, `user2_road_logic.h`) are OFF:
  the layer's comment says their descriptor offsets were not verified after the port.
- Guest side: `guest_sched_load.*` (loads the NPC schedule files a host packet names before it is delivered; ON),
  `guest_sched_bind.*` and the `guest_sched_route` key (OFF).

**F. AI hand-over between the two games** (default ON rules; host decides). An NPC's AI runs on the client of its
*controller*; the server accepts its AI and movement only from that client.
- `ai_handoff.*`: the rules fight, catch, talk and minigame (keys, default 1), the ride rule (fed by `mount_sync`)
  and the departure sweep; the plain distance rule (`ai_handoff=1`) and the gimmick rules are off. The new
  controller's client is told with a private form of an AI-control message its receive hook consumes.
- `damage_range.*` (default on): the game zeroes damage 80 m or more from the field owner's character; any
  player's character counts. `catch_seq.*`: the other player's grabs (unported: off on 3850).

**G. The other player and remote actors on screen** (ON)
- `remote_interp.*`: per-actor interpolation delay instead of the global one (four mid hooks); `_char` and
  `_combat` variants. `combat_follow.*`: synthetic 30 Hz movement of enemies in combat for user 2.
- `remote_motion.*`: the other player's wall climb, ledge climb-up, dismount probe. `attach_follow.*` (default
  "carry": an animal the host carries), `horse_follow.*` (a ridden horse follows its rider's samples, both ways).
- `src/mod/net/horse_diag.*`, `src/mod/net/remote_puppet.*`: crash containment taken over from the copies model
  (layer guards, the `guest_remote_update_guard`).

**H. Mounts** (ON, both): `mount_sync.*` (the controller publishes its rider <-> horse commit and retirement through
control state 5; the observer replays them natively; `mount_seat`, `mount_relink`), `ride_filter.*` (rewrites the
other player's mount / dismount action so the client never enters a state that froze it; `ride_dismount=native`).

**I. Shops, dialogs, interactions**
- ON: `shop_twin.*` (the guest's own copy of a host shop scene, answered locally; also the arm-wrestling table via
  `twin_extra`), `shop_guest.*` (the store check for the guest's character), `merchant_unhide.*` (shopkeepers hidden
  in co-op; the hide mirror), `npc_category.*` (the host's quest-dialog categories, default on), `shop_probe.*`
  (named a probe, but `user2_shops.*` and option U hang their routes on its hook points), `user2_shops.*`,
  `interaction_share.*`, `guest_x_interaction.*` + `stage_lookup_logic.h` (the prompt check looks in X too).
- OFF / research: `shop_trade_probe.*` (unported), `funcnpc_trade_policy.h`, `shop_troc_logic.h`,
  `focus_slot_logic.h` (`user2_focus_slot`, switched off again after testers' story stops), `twin_watch`.

**J. Sequencers and story scenes.** A scene ("sequencer", a "stage") lives in one character's stage manager and
its messages go to the field owner's client only.
- ON host: `observer_seq_copy.*` (copies the host client's scene messages to user 2 after the announcement of the
  actors they bind, drops user 2's requests about the host's scenes), `observer_stage.*` (measure only; it owns the
  field-entry hook the milestone uses).
- ON guest: `guest_seq_route.*` (a scene message naming another character goes to that character's manager X, not
  M; also the delivery gate, always active), `guest_seq_restore.*` (`seq_actor_restore`).
- Player's choice "story together": `story_gate.*` (the ready check; the layer shows the prompt through two
  exports), `story_double.*` (hides the second copy of a story person), `user2_stages_quest` keys.
- `quest_route.*` (ON): each player's game events reach its own quest manager; optional shared credit.
- OFF on 3850 (unported, see N): `guest_seq_play.*`, `guest_seq_foreign.*`, `guest_seq_present.*`,
  `guest_x_veto.*`. `observer_scene_copy.*`: off.

**K. Loot, crime, economy, knowledge**
- `lootr.*` + `lootr_logic.h`, `lootr_persist_logic.h` ("Lootr": every world item, chest and body can be taken
  once by each player; shares kept with the co-op world's saves). ON by the player's choice (default on).
- `anti_grief.*` (ON): the guest's hits on people the host talks to never reach the server; its blow tally also
  feeds the fight rule. `trade_probe.*` (default ON): the server-thread worker of section 1, give, shared stash,
  `death_penalty_logic.h`. `knowledge_grant.*`, `fog_share.*` (ON).

**L. World state**
- ON: `clock_push.*` (the host's world clock to user 2 after each of its loads and on a change), `weather_sync.*`
  (the host samples its weather; the guest shows it in the game's own weather-viewer mode within
  `weather_sync_radius_m`), `level_state_share.*`, `scene_level_share.*` (doors: a scene level user 2 loads first is
  marked ready), `ondemand_owner.*` (only the game that spawned an on-demand object may unspawn it), `ui_pause.*`
  (menus do not pause the world), `fast_travel.*`, `far_travel.cpp`.
- OFF: `trigger_share.*`, `docked_gimmicks.*`, `gimmick_event_dedup_logic.h`, `block_guest_weather`.
  Unported: `remote_rope.*`, `tree_bend.*`, `door_trace.*`.

**M. Crash guards and containment**
- `guest_s3.h/.cpp`: on the guest "GuestS3": a crash capture (vectored handler + top-level filter, a minidump next
  to the asi; `guest_crash_dump`), the update guard (`guest_update_guard`), a read-only history (`guest_s3_diag`,
  off). On the host the same file is "**HostMoveGuard**" (started whenever `create_session=1`): one mid hook on the
  movement update's null action read, plus vectored handlers for five more sites (an actor update's component
  read, the mesh update job's object read, the mesh list's grow, a released request's virtual call, the
  allocator's free-list pops) and `mesh_list_check` (default on). Each comment gives the crash it answers.
- `guest_actor_diag.*` (`guest_layer_guard` ON; the diagnostics off), `guest_reload_wait.*`, `handle_guard.*`
  (always, both roles), `stage_candidate_guard.*` (default on), `scene_req_guard.*` (with `create_session`),
  `report_guard.*`, `freeze_watchdog.*` + `freeze_sample.h` (off; read-only stack samples of a frozen main loop),
  `src/mod/game/game_fault.*`, `src/mod/game/hook_prepare.*`.

**N. Diagnostics only** (read-only; off unless a key turns them on): `p8_probes.*`, `companion_probe.*`,
`guest_stage_diag.*`, `guest_scene_diag.*`, `host_scene_diag.*` + `scene_points.h`, `guest_bodyanim_diag.*`,
`owner_fanout.*`, `enemy_damage_probe.*`, `door_trace.*`, `rope_probe.*`, `voice_probe.*`, `frame_probe.*`,
`load_trip.*`, `npc_probe_client.*`, `guest_diag_worker.*` (the guest's low-priority diagnostics thread),
`eerrno_names.h`. `dismount_probe=1` is the one probe the layer's ini turns on.

**Not ported: off on 3850 whatever the ini says.** These still compare against `kPeTimestampUnported`:
`catch_seq`, `remote_rope`, `rope_probe`, `tree_bend`, `door_trace`, `npc_probe_client`, `p8_probes`,
`guest_scene_diag`, `guest_stage_diag`, `guest_bodyanim_diag`, `guest_seq_play`, `guest_seq_present`,
`guest_seq_foreign`, `guest_x_veto`, `shop_trade_probe`, `guest_sched_load`'s second installer, and
`src/mod/game/game_errors.cpp`. `docs/research/port-gaps-3732.md` (an audit on 3732, not repeated on 3850) also
lists code still on 2976's bytes that refuses itself: `owner_fanout`, `observer_scene_copy`, `guest_sched_bind`,
`enemy_damage_probe`, parts of `user2_stages`' diagnostics.

Mismatches I noticed between the layer's ini and the code (inferred from the files, not checked in a log):
`guest_reload_wait_fix=1` is written but `guest_reload_wait.cpp` keeps it off without `guest_actor_diag=1`;
`child_reannounce=1` needs the failure feed of `game_errors.cpp`, which is unported; the `guest_x_*_veto` keys have
defaults but their module is unported.

---

## 3. Game facts this code relies on

All as stated in the code's comments and ByJunter's documents. Offsets are 2976's unless a comment says otherwise;
several moved in later builds (each port note lists them).

- **Troc messages.** About 1,100-1,200 message types (1193 on 3850), each a static handler object (0x90 bytes) in a
  table: kind at +0x08 (4 = request, client -> server; 1 = Ack / Nak, server -> client; `0x7FFFFFFE` = internal /
  timer), u16 opcode at +0x0C. Wire packet: `u16 opcode | i8 slot | u16 payload_len | payload`; the deserializer
  must consume exactly `payload_len` bytes or the packet is dropped silently. Transport frame around it:
  `u16 len | u8 channel | packet | 28 bytes` (AES-GCM present, switched off). Internal session messages (the logout
  trio) have a 3-byte header.
- **Opcodes change between game builds.** In the code they are `kOp...` constants renumbered at each port by
  message name (the names come from RTTI; `tools/native-port/` has the scripts; 3840 -> 3850 changed none). At run
  time the sniffer reads the live table and the handlers' RTTI names ("N message types resolved from the game")
  and checks eight injection opcodes by name; a mismatch disables injection. Both PCs must run the same game
  build: opcodes travel as they are.
- **Queues and threads.** Client `PostPacket` -> the client's NetworkThread -> `NwVirtualSyncSession::Send` ->
  the server's input queue -> ServerRunThread -> `ServerNet::OnRecvPacket`; back through
  `NwVirtualAsyncSession::Send` -> the client's queue -> `ClientNet::OnRecvPacket`. A TLS byte marks a thread as
  server-realm or client (it selects which copy of globals and which clock a function uses; its offset moved with
  the builds). Packet buffers are allocated from per-thread heaps: the reason for the NetworkThread rule.
- **Keys.** Every actor has a u32 key at actor +0x60; the top nibble is its class: `0x9...` a user (the host's is
  `0x90100000`), `0xA...` a player's main character (the host's is `0xA0100001` in every two-copy run), `0xB...`
  everything else in the world (NPCs, animals, gimmicks, pets, horses, companions). The low 20 bits index the
  server's actor map and are reused, so only an exact key match counts. **Never keep an actor pointer or compare
  addresses across PCs: look up by key again.**
- **Controller, owner, parent.** `[actor+0x90]` = the user key of the client that *controls* the actor (runs its
  AI and movement), written once at creation. `[actor+0xA0]` = the owner user of a user's child. The parent's key
  is at actor +0xAC (and ends each announcement record). A user's main character is `[user+0xD0]`; components hang
  off `[actor+0x68]`. The "restore byte" says whether an actor already has a current action when it is announced.
- **One owner per field.** A `ServerField` has one owner user. Much server logic answers "the field owner" only:
  the quest manager (vf40), the stage manager (vf48), kill loot, game-level states, trigger states, the damage
  range, the NPC collector, the world clock. Most of section 2 exists to answer "user 2" in exactly the calls
  that are user 2's.
- **Stages and sequencers.** Each character has a sequencer stage manager (server and client). Scenes, shop
  scenes (`cd_seq_funcnpc_*`), story scenes (`cd_seq_quest_*`) and NPC schedule stages are prepared in a manager,
  driven by timers, and reported to that character's client (prepare, branch state, delete, the pre-load
  milestone). The server shows a user only the actors in the 3x3 block of 64 m sectors around its character.
- **The exe.** Fixed image base, no ASLR. A large part is a protected, mutated section (Denuvo; `.xtls` on 2976,
  `.sxdata` on 3850): read it, never hook it. Section names are decoys and change per build; the code finds the
  real code section by its `VirtualAddress 0x1000`. Short 5-byte `jmp` stubs in normal code that lead into the
  protected section may be hooked. A game crash is reported to the publisher (Sentry / crashpad).
- **How a constant is tied to a build.** `src/mod/game/offsets.h` and `src/mod/session2/offsets_s2.h` hold the
  shared tables; every other module keeps its own RVAs beside the bytes expected there (`constexpr uint8_t k...[]`,
  in the `.cpp` or the `_logic.h`). Before a hook is enabled the installer checks the stamp, that the range lies in
  the real code section, the bytes, and that the bytes safetyhook relocated are exactly the verified whole
  instructions; otherwise it logs "... REFUSED, not hooked" (or "unsupported game build", "does not start with the
  expected bytes") and writes nothing. The shared checked installer is `p8_install_mid` (`p8_probes.h`).
- **Every read of game memory is guarded.** `src/mod/game/safe_memory.h`: `safe_read` (VirtualQuery + SEH) from
  mod threads; `fast_read` (SEH only) on hot paths and game threads, because VirtualQuery on the game's huge heap
  regions costs up to milliseconds a call. Every hop of a pointer chain is validated (vtable, back pointer).

---

## 4. Config

`cdmp.ini` sits next to the asi (`cdmp.<role>.ini` with `CDMP_ROLE`); a default file is written if none exists. The
full list is `struct Config` in `native-base/src/mod/config.h` (the comment on each field is the key's
documentation) with the reads in `config.cpp` (244 `[session2]` reads). Sections: `[general]`, `[net]`, `[steam]`,
`[overlay]`, `[sniffer]`, `[coop]` (old model), `[dev]`, `[session2]`. The ini reader takes the first copy of a key.
What players get is `native_mode_text.h` in the layer. Example inis: `native-base/kit/`,
`native-base/docs/research/ini/`.

| Key (`[session2]` unless noted) | Default | Layer writes | Meaning |
|---|---|---|---|
| `enabled` | 0 | 1 (host, guest) | master switch of option D |
| `[net] enabled` / `transport` / `role` | 1 / udp / guest | steam or udp; host or guest | the mod's link |
| `[net] peer_host`, `peer_port`; `[steam] peer_steamid` | 127.0.0.1, 37015; empty | the partner | whom to connect to / accept |
| `[overlay] enabled` | 1 | 0 | the native overlay (the layer draws its own) |
| `[sniffer] enabled` / `record` | 1 / 0 | 1 / 0 | packet hooks (needed); `record` writes every packet to disk |
| `guest`, `guest_mode` | 0, observe | guest: 1, remote | this process is the guest's thin client |
| `create_session`, `accept_tunnel`, `relay_fix`, `share_field` | 0 | host: 1 | the host stages P1-P5, E3b |
| `probe` | 1 | host: 1 | read-only snapshot of the server's fields in the log |
| `save_guard` | 1 (block) | redirect | 0, 1, trace (lab), redirect |
| `coop_save_dir`, `coop_save_seed` | empty, keep | per friend; keep, copy or new | the kept co-op save folder |
| `coop_world_character` | 1 | - | a "new" world has its own character for the friend |
| `guest_own_save` | 0 | 1 (both) | user 2's own slot (204) and its transfer |
| `host_save` | sandbox | sandbox | export / probe archive old sandboxes |
| `clock_gate` | 1 | host: 1 | user 2 never publishes the world clock |
| `identity_fix` | = `create_session` | host: 1 | user 2's own characterNo |
| `child_hold` | = `share_field` | host: 1 | children published after their first action |
| `observer_hold`, `observer_load_defer`, `observer_hold_family`, `observer_hold_acks`, `character_hold` | 0 | host: 1 | the holds of group D |
| `child_settle_ms` | 0 | host: 4000 | a child is announced after its owner's character settled |
| `publication_gate`, `npc_activation`, `npc_action_evidence`, `npc_containment_guard`, `npc_degradation` | 0 | host: 1 | NPC containment |
| `observer_milestone`, `_send`, `_reload`, `_reload_any` | 0 | host: 1 | the loading milestone for user 2 |
| `observer_seq_copy` (`_2322` default 1) | 0 | host: 1 | the host's scenes copied to user 2 |
| `guest_seq_route` | 0 | guest: 1 | scene messages into the right manager |
| `seq_actor_restore`, `guest_schedule_load`, `guest_x_interaction_stage` | 0 | guest: 1 | NPCs in scenes, schedule files, shop prompts |
| `user2_stages`, `user2_timer_route`, `user2_world_anchor`, `user2_npc_control` | 0 | host: 1 | option U |
| `user2_stages_elements` | schedule | schedule+funcnpc | user 2's manager also prepares shop scenes |
| `user2_fast_travel`, `user2_revive_manager` | 0 | host: 1 | user 2's fast travel and revive use its own manager |
| `guest_fast_travel_veto` | 0 | guest: probe | (1 would block the guest's fast travel) |
| `user2_clock_push`, `weather_sync` | 0 | 1 | the host's hour and weather |
| `ui_pause_block` | 0 | 1 (both) | menus do not pause the world |
| `remote_interp`, `remote_interp_char`; `remote_interp_combat` | 0 | 1 (both); guest: 1 | interpolation delays |
| `combat_follow`, `combat_follow_v2`, `horse_follow`, `horse_follow_reverse` | 0 | host: 1 | synthetic movement streams |
| `mount_sync`, `mount_seat`, `mount_relink`, `ride_filter` | 0 | 1 (both) | mounts |
| `ride_dismount` | rewrite | native | how the other player's dismount is shown |
| `remote_climb`, `wallup_send`, `dismount_probe` | 0 | 1 (both) | the other player's climbing |
| `shop_twin`, `merchant_unhide`, `guest_shop_check` | 0 | 1 (both) | shops |
| `shop_probe`, `user2_shop_route`, `interaction_share`, `observer_hold_scene_order`, `observer_hold_scene_conflict` | 0 | host: 1 | far shops |
| `twin_extra`, `twin_extra_chart` | empty, 0 | guest: 94FEA6AE, 3 | the arm-wrestling table |
| `quest_own_progress`; `quest_shared_credit` | 0 | host: 1; player's choice | quests per player |
| `story_gate`, `story_double_hide`, `user2_stages_quest`, `user2_stages_own_quest` | 0 | "story together" only | shared story scenes |
| `lootr`, `lootr_persist` (`lootr_chests`, `lootr_body_share` default 1) | 0 | host: 1 (player's choice) | per-player loot |
| `anti_grief`, `fog_share`, `knowledge_grant` | 0 | host: 1 | protection of townsfolk, shared map, shared knowledge |
| `level_state_share`, `scene_level_share`, `ondemand_owner` | 0 | host: 1 | world state |
| `death_penalty`, `death_penalty_item` | 0 | player's choice | silver lost when a player gets up alone |
| `ai_handoff` | 0 | - | the plain distance rule (off in the release) |
| `ai_handoff_fight`, `_catch`, `_talk`, `_minigame` | 1 | - | the hand-over rules that ship |
| `damage_range_players`, `stage_candidate_guard`, `npc_category_share`, `hide_mirror`, `mesh_list_check`, `trade_probe` | 1 | - | on by default |
| `guest_goodbye_end` | 1 | - | end the guest's game when the host cannot answer its goodbye |
| `guest_crash_dump`, `guest_layer_guard`, `guest_update_guard`, `guest_remote_update_guard` | 0 | guest: 1 | guest crash capture and guards |
| `tunnel_compress` | 0 | 1 (both) | compressed batches (without it a town broke a Steam relay link) |
| `reconnect`, `rejoin` | 0 | - | leave and come back in one run |
| `sim_lag_*`, `dev_server_stall_*`, `knowledge_grant_test`, `lootr_kill_hits`, `where_probe` | off | - | TEST ONLY |

The layer can append research keys (`extra`, written first so they win).

---

## 5. Hooking rules and conventions

From `native-base/CLAUDE.md` (Spanish, translated) and the code:

- **No work in `DllMain`**: everything on the worker thread. The loader also loads in `crashpad_handler.exe`.
- **Inline hooks only at function entries. For a point inside a function use a safetyhook mid hook.** Never hook
  the protected section. Never patch vtables for the overlay (Streamline calls Present directly); install the
  overlay late.
- **Verify, then hook; refuse on any doubt** (section 3). safetyhook's 14-byte fallback is always refused;
  `hook_prepare.*` retries a failed preparation. safetyhook v0.7.0 is built with two patched files
  (`third_party/safetyhook-patch/`, pinned by SHA-256 in `CMakeLists.txt`).
- **One hook per address.** When two modules need the same point, one owns the hook and calls the other (the
  headers say who: e.g. `identity_probe` for the load functions, `shop_probe` for option U's gate).
- **On a game thread:** no allocation, no blocking lock (a try-lock at most), no logging. Copy registers and
  guarded reads into a lock-free ring; a mod thread formats the lines.
- **Calling a game function:** only on the game thread that makes the same call natively, with the function's bytes
  verified, inside SEH. An exception in game code that may hold a lock is *not swallowed*: the filter switches the
  feature off, writes one line (`log::emergency`) and continues the search (`game_fault.h`).
- **"FAULTED is a bug."** `docs/LESSONS.md` (2026-12-04): any "FAULTED" line from a call into game code is a bug to
  fix before the next release, the first time it is seen; the `__try` stays only as the last guard.
- **Vectored handlers for crash guards** (`guest_s3.cpp`): armed once, only after the site's bytes (and the code
  before and after it) match; the handler acts only on the exact fault (code, RIP, the null register, the fault
  address) and resumes at the function's own skip or exit path; anything else is passed on. The code is not patched.
- **Modes and defaults:** new behaviour is off by default and gets `probe` before `1`; a feature that cannot
  install leaves the game native ("fail safe") or refuses user 2's login ("fail closed") and says so in the log.
- **Logging** (`src/mod/log.h`): asynchronous; a caller never waits for the disk; a full ring drops and counts.
  One file per run (`cdmp_<date-time>.log`, `cdmp.log` is a link to the newest). Each module has a fixed tag
  (`User2Stages [...]`, `GuestSeqRoute [...]`), event lines every 1-5 s with caps and a summary every 60 s; the
  network loop prints `session2::describe()` (one status line built from the modules' counters) every 5 s.
  Ctrl+F12 writes a numbered MARK in both players' logs to line them up.
- **Notes:** write the game build next to every finding; mark Co-op+ changes with "Co-op+" in the comment
  (`native-base/NOTICE-COOPPLUS.md`); always build from a clean folder after `config.h` changes; bump
  `proto::kVersion` when the mod's own wire protocol changes (tunnel control states need no bump).
- **A port to a new game build** (`docs/research/port-3850.md` is the worked example; tools in
  `tools/native-port/`; notes per build in `docs/research/port-*.md`): the two `kPeTimestamp` constants; every
  address literal re-found (680 literals in 66 files for 3850: scan, judge, apply); every byte array re-read;
  mid-hook patch points; "pins" (return addresses compared in detours, the protected section's range, stub
  targets); body checksums; opcodes by name; struct offsets and the TLS offsets; the literals in the unit tests;
  then a fresh two-copy run, reading both logs for every "REFUSED" / "unsupported" / "NOT as expected" line.
  Modules left behind are pinned to `kPeTimestampUnported` so they stay cleanly off.

---

## 6. Unit tests

- Build and run: `native-base/scripts/build.ps1` (finds the VS 2022 Build Tools itself; configures, builds
  RelWithDebInfo, runs `ctest`; `-SkipTests` to skip). CMake fetches Dear ImGui and safetyhook from GitHub. Output:
  `build/bin/<Config>/`. `CMakeLists.txt` registers 98 tests; the comment above each says what it covers. The
  working tree during development was `upstream/cdmp-native/`.
- Kinds: pure logic (`tests/optd_*_tests.cpp` against the `_logic.h` headers: parsers, state machines, decisions);
  real module code on **fake game memory** (`field_share`, `clock_gate`, `identity_fix`, `child_hold`,
  `guest_lifecycle` compiled into the test, with injectable game functions or test seams); the real KernelBase save
  hooks on a fake save folder in `%TEMP%` (`optd_hooks*`, `optd_guest_role`); the patched safetyhook; the PowerShell
  scripts; a replay over loopback UDP; `tests/tests.cpp` (the `unit` test, linked against `src/common/` only).
- Fixtures: `tests/data/*.bin` and `native-base/docs/research/data/*.troc` are packets captured on build 2976.
  `tests/opmap_2976.h` (generated) renumbers their opcodes to today's **by message name**. `tests/fixture_2976.h`
  first upgrades the two payloads whose *layout* changed since (the prepare-sequencer message grew one byte at
  +68; the move-field record grew from 0x30 to 0x38 bytes), then renumbers; a port that changes those sizes
  changes the upgrade through the logic's own constants.
- Not covered, as the test comments say themselves: the hooks on the real game, the ABI of game calls, thread
  behaviour inside the game, and whether the game does what a decision assumes. That is tested only by running two
  copies of the game (the outer repository's test kit) and by players.

---

## 7. Where to start reading

1. `native-base/README.md`, then `native-base/docs/OPCION-D-EMULADOR.md` sections 0-2 (the idea, the game's net
   architecture; Spanish).
2. `docs/research/native-port-plan.md` and `docs/design/native-join-and-saves.md` (why and how Co-op+ sits on it).
3. `native-base/src/mod/mod.cpp`: `worker`, `late_init`, `run_network` (the whole life cycle in one file).
4. `native-base/src/mod/role_logic.h` and `native-base/src/mod/config.h` (skim the comments: a feature index).
5. `upstream/cd-coop-3446/src/mod/net/native_mode_text.h` (what is really on, with the reason for each key).
6. `native-base/src/common/troc_frame.h`, `troc_link.h` (the tunnel and its control states).
7. `native-base/src/mod/session2/session2.h`, `server.h`, `inject_logic.h`, `offsets_s2.h` (the host).
8. `native-base/src/mod/session2/guest.h`, `guest_inbound_logic.h`, `guest_goodbye_logic.h` (the guest).
9. `native-base/src/mod/session2/session2.cpp`: `offer()` and `install()` (policy chain and install order).
10. `native-base/src/mod/game/safe_memory.h`, `game_fault.h`, `hook_prepare.h`, and `p8_install_mid` in
    `session2/p8_probes.h` (the safety rules as code).
11. `native-base/src/mod/session2/child_hold.h` (the longest header; the publication rules).
12. `native-base/src/mod/session2/user2_funnels.h`, `user2_stages.h`, `ai_handoff.h` (the field-owner problem).
13. `native-base/src/mod/session2/save_hooks.h`, `guest_save_host.h`, `coop_world_logic.h` (saves).
14. `native-base/src/mod/session2/guest_s3.h` and the comments above each `Site` in `guest_s3.cpp` (crash guards).
15. `docs/research/port-3850.md`, `docs/research/port-gaps-3732.md`, `docs/LESSONS.md` (porting and its traps).

---

<!-- from docs/handoff/30-coopplus-layer-map.md -->

# 30. The Co-op+ layer (`coopplus.asi`): a map of the code

Scope: the DLL built from `upstream/cd-coop-3446/` with `-DCDMP_NATIVE_LAYER=ON`. The other DLL of a shared-world
build, the native base `cdmp.asi`, is described elsewhere in this handoff. Game build: 1.0.0.3850 (x64, MSVC, C++20).

- Everything here comes from the files named (header comments, code, scripts, docs), read on 2026-12-10 at `bb7b02f`.
- "(inferred)" marks a deduction of mine that no file states in so many words.
- "LEGACY" marks code of the old two-worlds mode. The CMake file compiles every source file in BOTH modes, so LEGACY
  code is inside `coopplus.asi` too: it is switched off at run time (section 1.2), not left out of the build.
- Paths without a prefix are relative to `upstream/cd-coop-3446/`. "Host" = the player whose game runs the world;
  "guest" / "joined player" = the friend.

## 1. What the layer is

### 1.1 One source tree, two build modes

| | Old two-worlds mod | Native layer (the shipped shared-world build) |
|---|---|---|
| CMake option | `CDMP_NATIVE_LAYER` OFF (default) | `-DCDMP_NATIVE_LAYER=ON` |
| Output of target `cdmp_mod` | `cdmp.asi` | `coopplus.asi` |
| Compile definition | none | `CDMP_NATIVE_LAYER=1` (`kNativeLayer` in `src/mod/native_layer.h`) |
| Own files next to the DLL | `cdmp.ini`, `cdmp.log`, `cdmp_scores.ini` | `coopplus.ini`, `coopplus.log`, `coopplus_scores.ini` |
| World model | each player keeps their own world; the other player and the host's enemies are simulated copies | one real shared world, run by the native base; the layer only adds to it |
| Build tree used by the scripts | `build/` | `build-native-layer/` |

History (`upstream/README.md`, `docs/research/native-coopplus-layer.md`): the tree is nouzert1's port of ByJunter's
"cdmp" (commit b7ae133) with the Co-op+ features added inside it. On 2026-11-06 the project moved onto ByJunter's
native server and this tree became a second DLL beside it, so each feature could be switched on and tested one by
one. A merge into one DLL "stays possible" (same doc) and was never done. The Co-op+ changes are also kept as
`upstream/patches/0002-coopplus.patch`; I did not check that the patch file is current.

### 1.2 What is forced off in layer mode

`apply_native_layer()` (`src/mod/native_layer.h`) runs right after the ini is read and overrides it "whatever the
ini says"; the log names what it changed. Off: the packet sniffer, enemy copies, the enemy relay (and its dev
switch), the horse copy, the equipment relay, the damage mirror, guest hits, co-op worlds, live quests, story sync,
the slow-motion block, the stage cinema, the layer's save guard, the other player's puppet (`dev_no_copy = true`),
the enemy zone (`coop_suppress = 0`) and the time sync. It also moves the Steam channel from 67 to 68, because the
native base's tunnel uses 67.

With the sniffer off, `late_init()` in `src/mod/mod.cpp` never installs the old co-op block (puppet hooks, crash
guards, horse containment, learnt combat values). It calls `net::coop_set_ready()` at once, so the layer's link
carries only what the layer adds: activities, chat, waypoints, the party frame's state.

Other `kNativeLayer` branches: the co-op hotkeys start unbound except Chat (`input/actions.cpp`, `load_bindings`);
the first-launch opt-in card is never asked (`mod.cpp`, `optin::init`); the solo prologue hold is disabled
(`net/prologue_hold.cpp`); six settings rows are hidden (section 5).

### 1.3 What the layer does that the native base does not

From `docs/research/native-coopplus-layer.md` ("What moves") and the code:
- All UI: the title Co-op menu, the pause menu's Co-op tab, the overlay (name tag, party frame, notices, prompts).
- Finding the friend: Steam lobby, invites, "Join Game", rich presence, the Radmin VPN / LAN invite.
- Deciding the launch mode: it writes the native base's `cdmp.ini` and restarts both games (section 2).
- Its own link between the two games (handshake, build check, state, chat, challenge traffic, voice).
- Features on top of the world: challenges, revive rules and prompts, giving / trading / wagers, the shared stash's
  list, go-to / summon, party scaling, kill feed, scoreboard, session summary, voice chat, the story ready-check prompt.
- Safety checks at start: the game build check, the online guard, the other-mods notice, the crash log.

The world itself (the guest in the host's world, NPCs, combat, loot, saves, mounts, time, weather) is the native base's.

### 1.4 How the two DLLs talk

There is no shared header. Four mechanisms:

1. **The launch-mode file `bin64\cdmp.ini`.** The native base reads its role once at start. The layer writes the
   whole file for Solo, Host or Guest: `src/mod/net/native_mode_text.h` has the text, `native_mode.cpp` writes it
   (UTF-16 with BOM, through a `.tmp` file and a rename). Its first lines mark it as Co-op+'s
   (`; coopplus_mode=...`); a `cdmp.ini` Co-op+ did not write is kept once as `cdmp.ini.before-coopplus`. The file
   sets `[overlay] enabled=0` for the base (one Present hook only: the layer's) and `[sniffer] enabled=1` (the packet
   bridge). Every `[session2]` key a release turns on is listed there, most with a dated comment: read that file to
   learn which native features a shipped session uses.
2. **Exports of the layer, called by the base's sniffer** (the end of `src/mod/net/local_capture.cpp`, inside
   `#ifdef CDMP_NATIVE_LAYER`):
   - `coopplus_observe(int c2s, const uint8_t* packet, size_t size)`: every client packet (5-byte header + payload).
     Client-to-server ones go to the activity, duel and weather observers; server-to-client ones go through
     `capture_observe_s2c` as the old sniffer's did. Nothing in it sends or injects.
   - `coopplus_filter_s2c(packet, size)`: returns 1 to drop the one packet the layer holds back, the player's own
     death notice while a friend is present (`revive_filter_s2c`).
3. **Exports of the base, looked up by the layer** with `GetModuleHandleW(L"cdmp.asi")` + `GetProcAddress`
   (the purposes are from the comments at each call):

   | Export | Looked up in | Used for |
   |---|---|---|
   | `cdmp_inject_c2s` | `net/troc_sniffer.cpp` (`sniffer_inject_c2s`) | client packets the layer sends |
   | `cdmp_inject_s2c` | `net/remote_puppet.cpp` (`puppet_inject_s2c`) | server packets the layer injects |
   | `cdmp_coop_refused_reason`, `cdmp_guest_own_save_state` | `net/coop_lobby.cpp` | co-op refused on this PC; the guest has no save |
   | `cdmp_story_gate_state`, `cdmp_story_gate_press` | `net/coop_story.cpp` | the story ready check |
   | `cdmp_stash_slots`, `cdmp_stash_list`, `cdmp_chest_events` | `net/coop_stash.cpp` | shared stash; a Lootr share waiting at a chest |
   | `cdmp_own_waypoint` | `net/coop_race.cpp` | the race's finish |
   | `cdmp_server_stalled_ms`, `cdmp_field_info_key`, `cdmp_user2_load_settled` | `net/revive_prompt.cpp` | far travel and the join trip |
   | `cdmp_interaction_refused` | `mod.cpp` (`run_network`) | the "your friend is talking" notice |

   The lookups I read check for null, so a missing export turns off only that feature (inferred for the rest).
4. **The build handshake covers both files**: `mod_build()` in `mod.cpp` hashes the installed `coopplus.asi` and
   the `cdmp.asi` next to it (section 7.4).

Logs: `bin64\coopplus.log` (the layer; every line flushed) and `bin64\cdmp.log` (the base); the restart helper
writes `bin64\coopplus.restart.log`. With the test variable `CDMP_ROLE=host|guest` the names become
`coopplus.<role>.ini / .log` and `cdmp.<role>.ini` (`native_layer.h` `own_file`, `native_mode.cpp`).

## 2. From title screen to shared world

Design: `docs/design/native-join-and-saves.md`. Joining works only from the title screen: an invite accepted inside
a world is ignored with a note (`mod.cpp`, `run_network`: "join from the title screen").

| # | Step | Where |
|---|---|---|
| 1 | Both start the game. `cdmp.ini` says Solo, so the base hooks nothing. `worker()` checks the game build (`game_build_supported`: image base and PE timestamp of `build_3850`), reads `coopplus.ini`, runs `apply_native_layer`, the online guard, then `lobby_native_init` (or `lobby_native_reset_stale` when co-op is off or the build is refused) | `src/mod/mod.cpp` `worker()`; `src/mod/online_guard.*`; `net/coop_lobby.cpp` |
| 2 | The title Co-op menu covers the game's title; the game takes no input under it. Host cards: Start Solo, Invite Friends (Copy Invite when hosting direct), Radmin VPN / Direct IP, Start Co-op, Co-op Settings. Guest cards: Start Solo, Leave the Party, Radmin VPN / Direct IP, Co-op Settings | state and messages: `net/coop_lobby.{h,cpp}`; drawing and input: `render/coop_page.cpp`; the input hold: `input/game_input_block.*`, `input/pad_input.*` |
| 3 | Invite: the host's Steam lobby (friends-only, or private with `[net] join=invite`) and the overlay's invite dialog. The friend's accept or "Join Game" arrives as a Steam callback, or as `+connect_lobby <id>` when Steam starts the game | `net/room_code.*` (lobby), `net/steam_join.*` (invite, callbacks, presence), `net/join_args.h`; handled in `run_network` / `run_coop` (`SessionEnd::Kind::Join`) |
| 4 | The layer link comes up: Steam networking messages on channel 68, or UDP for direct play. The host locks onto the first valid Hello | `net/steam_transport.*`, `src/common/udp.*`, `src/common/transport.h`, `src/common/client_session.*` |
| 5 | Build check: Hello / Welcome carry the protocol version (`kVersion` 12), the mod build and the game version. Another build is refused by both sides: "Can't play together: NAME has another Co-op+ build (X, yours Y). Both install the same zip, the newest one." The text becomes the title menu's status line and a notice | `src/common/client_session.cpp` (`versions_match`, `other_version`), `src/common/protocol.h`; `lobby_set_peer_problem` |
| 6 | The host picks Start Co-op and one of three plans (`LobbyPlan`): Continue Our Co-op Save (greyed until this friend's co-op folder exists), Start From My Solo Progress, New Co-op Save | `lobby_start_coop`, `lobby_choose`, `native_coop_exists` in `net/coop_lobby.cpp` |
| 7 | Host restart: `host_restart_into` writes the Host `cdmp.ini` (`native_write`), stores the plan and the partner in `coopplus.ini` `[native_resume]`, sends `kMsgNative` stage 1 and restarts after 1.5 s. The restart is a hidden PowerShell helper that waits for the process to end, then starts the game through Steam (with `CDMP_ROLE`: the exe itself) | `net/coop_lobby.cpp`; `net/native_mode.cpp` (`native_restart_game`, `native_resume_*`) |
| 8 | Back up, the host's layer finds a fresh `[native_resume]` (15 minutes), reconnects to the same partner in the same role and sends `kMsgNative` stage 2. The guest's layer then writes the Guest `cdmp.ini` and restarts the same way | `mod.cpp` `run_coop`; `lobby_native_init`, `lobby_on_message` |
| 9 | The guest, back in guest mode, asks the base whether it has a save of its own. No save: it tells the host (`kMsgGuestNoSave`), returns to solo and shows what to do. Else it sends `kMsgNativeReady` and shows "Waiting for <host>" | `lobby_tick` in `net/coop_lobby.cpp` |
| 10 | The host's game loads first: the layer presses New Game (new save) or Play at the title. When the host's run is in the world it sends `kMsgGo`; the guest's layer presses Play and its character joins | `lobby_tick` phases `HostPrepare`, `HostSetup`, `GuestWait`; the key presses are `worlds_lobby_press` in `net/coop_worlds.cpp` |
| 11 | In the world both layers write Solo back into `cdmp.ini` and clear `[native_resume]`: the next launch is the player's own game. The guest sends `kMsgGuestIn` | `lobby_tick` ("in the shared world; the next launch is solo again") |
| 12 | A guest whose save is more than 30 m from the host is moved beside the host, once: after both stood in the world 12 s and the host said the guest's own load is done (at most 90 s more) | `mod.cpp` `run_network` (`join_beside_host` block); `net/landing_spot.h`; `net/revive_prompt.*` |
| 13 | Leave (Co-op tab): the host says goodbye first, the guest returns to its title, then the host does. The title then offers Start Solo, which restarts into solo while the process is still in a co-op role | `mod.cpp` (`activity_send_bye`, `lobby_session_ended`, `game::main_menu_return_to_title`); `lobby_start_solo` |

Recovery paths in `coop_lobby.cpp`: a guest that pressed Play and is not in the world after 150 s shows a hint and
after 240 s tells the host (`kMsgGuestStuck`); a second Start Co-op in the same launch restarts both games; a co-op
role with no fresh restart, or a partner who does not come back in 5 minutes, is set to Solo for the next launch.

**Co-op saves** (`native_mode_text.h` `native_coop_dir`; `native_write` in `coop_lobby.cpp`). Folders, relative to
`%LOCALAPPDATA%\Pearl Abyss\CD`: the host's is `coop_worlds\with_<friend>`, the guest's
`coop_worlds\guest_of_<host>`; the name is the SteamID, or for direct play the address with `.` and `:` turned into
`_`. For the host the layer writes `coop_save_seed` = `keep` (Continue), `copy` (From My Solo Progress) or `new`
(New Co-op Save); for the guest always `keep`. The base does the redirect (`save_guard=redirect`). Two warnings:
the design doc names the guest folder `coop_guest\<host>`, the code does not; and I did not find in the layer how
the joined player starts fresh on a New Co-op Save (the readme says both begin the story): look in the base.

**Direct play** (`docs/direct-play.md`, `net/direct_ip.*`, `net/direct_invite.h`). The menu's Host binds the Radmin
VPN address (26.x, else another VPN / LAN adapter) on UDP 37015 and copies an invite
`coopplus1/<address>:<port>/<16 hex digits>`; the hex part is a random 64-bit secret, new on every Host press. Join
reads the clipboard. The guest's transport knocks with the secret until the host answers (`src/common/transport.h`,
`UdpTransport::open_direct`). Token and port survive the restart in `[native_resume]`; the base's own tunnel gets
the next port (link port + 1, `native_write`).

## 3. Feature map

The list follows `kit/coopplus/README-shared-world.txt`. "Base" = done by `cdmp.asi`; the layer only writes the
`[session2]` key named. Paths are under `src/mod/`.

| Player-facing feature | Source files | Ini keys / setting | Notes |
|---|---|---|---|
| Title Co-op menu | `net/coop_lobby.*`, `render/coop_page.cpp`, `input/game_input_block.*` | `[coop] enabled` | The code default is 0; the shipped `coopplus.ini` has 1 |
| Steam invite, Join Game, party list | `net/steam_join.*`, `net/room_code.*`, `net/room_codec.h`, `net/steam_transport.*` | `[net] transport`, `role`, `join`; `[steam] channel` | "Who can join" applies from the next start |
| Same-zip check | `src/common/client_session.cpp`, `mod.cpp` `mod_build()` | `[dev] build_id`, `fake_peer_build` (tests) | Refused on both sides |
| Start Co-op, restart, co-op save per friend | `net/coop_lobby.*`, `net/native_mode.*`, `net/native_mode_text.h` | `[native_resume]` (written by the layer) | Section 2 |
| Radmin VPN / LAN | `net/direct_ip.*`, `net/direct_invite.h`, `src/common/transport.h`, `udp.*` | `[net] transport=direct`, `peer_host`, `peer_port`, `bind_host` | The menu's choice is not written to the ini |
| Switches itself off after a game update; anti-cheat guard; other-mods notice | `mod.cpp` `game_build_supported`, `game/offsets.h`; `online_guard.*` | `[dev] online_guard_test` | Wrong build: the network does not start, the overlay says why. Anti-cheat found: nothing is hooked, a Windows message box says why |
| Shared NPCs, merchants, enemies, mounts, knowledge, map fog, no pause in menus | Base | fixed keys in `native_mode_text.h` (`shop_twin`, `combat_follow`, `mount_sync`, `knowledge_grant`, `fog_share`, `ui_pause_block`, ...) | Not layer code, no layer setting |
| Tougher enemies with a friend | `net/party_scaling.*`, `src/common/party_scaling.h`, repo-root `src/sim/`, `config/scaling.toml` | `[scaling] enabled`, `health_2p`, `panel_health_2p`, `panel_boss_health_2p` | On by default. Host's values. `scaling.toml` gives x1.5 regular and x1.7 bosses for 2 players; the Co-op tab's values win. It gives HP back after each blow |
| Items in the world: each their own (Lootr) | Base; chest notice and map pin: `net/coop_stash.cpp` `chest_notices` | `[coop] world_items=lootr\|first_come` -> `lootr=1`, `lootr_persist=1` | Default lootr. Host's choice, from the next Start Co-op. `docs/research/lootr-across-sessions.md` |
| Own story each, shared quest credit | Base; quest notices: `net/party_quests.*` | `[coop] shared_quest_credit` -> `quest_shared_credit=1`; `[coop] spoiler_guard` | Credit on by default, host's choice, next Start Co-op. `quest_own_progress=1` is always written |
| Story scenes together (ready check) | `net/coop_story.*` (prompt, press), hold in `render/hud.cpp`; the gate is the base's | `[coop] story_together` -> `user2_stages_quest`, `user2_stages_own_quest`, `story_gate=hold`, `story_double_hide=2` | On by default since 2026-12-02. Scenes that start from a talk do not wait (readme). `docs/research/shared-cutscenes.md` |
| Time and weather follow the host | Base (`user2_clock_push=1`, `weather_sync=1`); the layer still has `net/weather_sync.*` | `[coop] weather_sync` | The row "Weather follows the host" is shown and `weather_tick` still runs; what the layer's module does beside the base's I did not determine |
| Hold Interact on the friend: menu | `render/hud.cpp`, `net/coop_activity.*` (`activity_request_menu`, `activity_menu_snapshot`) | action `Interact` (not rebindable) | The 3 m range is the readme's figure |
| Co-op tab in the pause menu | `render/coop_page.*`, `game/main_menu.*`, `settings_menu.*` | all of section 5 | Drawn as a sixth tab; the game's tab switch is hooked |
| Name over the friend, party frame, colours | `render/hud.cpp`, `render/game_ui.*`, `net/local_capture.cpp` (`partner_actor_update`) | `[overlay] nameplates`, `colourblind`, `net_hud` | Hidden in photo mode (inferred: `game/ui_state.*` and the `kPhotoMode*` offsets) |
| Friend's map pin colour | `settings_menu.cpp` -> `puppet_map_pin_style` in `net/remote_puppet.cpp` | `[coop] map_pin_colour` | Not checked how the pin is made without a puppet |
| Chat and quick messages | `net/coop_chat.*` | `[keys] Chat` (Shift+F2) | The three "here" messages put a pin on the friend's map |
| Death screen, self revive, downed pose | `net/revive_prompt.*`, `input/game_input_block.*` | `[coop] downed_pose`, `respawn_at` | The client is not told of its death; the layer's prompt stands in |
| Revive each other | `net/coop_revive.*` | `[coop] teammate_revive` | On. Window and hold time: `kBleedOutMs`, `kHoldMs` |
| Wait at a boss | `net/revive_prompt.*`, `net/boss_safe.*`, `net/boss_rules.h` | `[coop] boss_death_wait` | On. The readme says boss fights are not tested with two players |
| Silver lost on a self revive | `net/revive_prompt.cpp` (the cost on screen), `net/coop_lobby.cpp` (`kMsgDeathPenalty`); the base takes it | `[coop] death_penalty` 0, 10, 25, 50, 100 -> `death_penalty`, `death_penalty_item` | Off by default. Host's choice for both, next Start Co-op |
| Go to my friend, Bring my friend to me | `net/coop_travel.*`, `net/landing_spot.h`, `net/revive_prompt.*` (hop, far travel, fall guard) | actions `GoToFriend`, `Summon` | Blocked during hide and seek |
| "Your friend is talking" notice | `mod.cpp` (`cdmp_interaction_refused`) | none | The fix (`user2_focus_slot`) is off; the reason is in `native_mode_text.h` |
| Challenges: invite, accept, series, result cards; rock paper scissors | `net/coop_activity.*`, drawn in `render/hud.cpp` | `[dev] challenge_test`, `rps_test` | An invite lapses after a minute (readme) |
| Duel | `net/coop_duel.*`, `net/player_hits.*` | `[coop] duel_ring_m` 12, 20, 35; `player_hit_react` | Hits are judged by the attacker's layer |
| Hunting contest, race to the waypoint, hide and seek | `net/coop_hunt.*`, `net/coop_race.*`, `net/coop_hideseek.*` (veil: `render/game_ui.*`) | none | The race's finish is the host's map waypoint |
| Fishing contest | `net/coop_fishing.*` | none | Not usable yet: the joined player's fishing does not work (readme) |
| Arm wrestling against each other | `net/coop_activity.cpp` (`versus_tick`), `input/game_input_block.*` (seat wait) | `[coop] minigame_gauge_start`, `minigame_seat_hold` | Each at a table, one shared bar. The guest's table needs the base's `twin_extra`. `docs/research/b13-pvp-armwrestling.md` |
| Give, trade, wager | `net/coop_give.*` | `[coop] item_sharing` | On. Hooks the game's discard handlers |
| Shared stash | `net/coop_stash.*`, page in `render/coop_page.cpp` | `[coop] item_sharing` | The stash is the host's warehouse; the base moves the items |
| Kill feed, scoreboard, session summary | `net/kill_feed.*`, `net/scoreboard.*`, `net/session_summary.*` | file `coopplus_scores.ini` | Not in the readme; called in layer mode |
| Resynchronise | `net/coop_sync.*`, `mod.cpp` | action `Resync` | Drops the session and joins again |
| Voice chat | `net/coop_voice.*` | `[coop] voice` 0, 1, 2; `voice_volume`; `[keys] PushToTalk` | Off by default. Not in the readme; its rows are in the Co-op tab's Session (inferred from `settings_menu.cpp`). `docs/research/t47-voice-chat.md` |
| Optional shortcuts | `input/actions.*` | `[keys] <Action>=...`, `<Action>_pad=...` | Of the co-op hotkeys only Chat keeps a key in layer mode |
| Anti-grief; crimes stay your own | Base | fixed `anti_grief=1` | A "wanted" notice exists in `net/coop_activity.*` (`activity_observe_s2c`) |

## 4. Module map (`src/mod/`)

One line per main file (`.h` + `.cpp` unless noted). LEGACY = two-worlds only: forced off by `native_layer.h`, or
never installed because the sniffer is off. "Mixed" = partly used by the layer.

**Top level**

| File | What it is |
|---|---|
| `dllmain.cpp` | Entry point; runs only in `CrimsonDesert.exe` (or a test host with `CDMP_TEST_HOST`); exports `cdmp_shutdown` |
| `mod.cpp` | Everything starts here: `worker()` (start-up), `late_init()` (hooks once the game is up), `run_coop()` (sessions back to back), `run_network()` (the loop that calls every feature each pass) |
| `native_layer.h` | `kNativeLayer`, the file stem, `CDMP_ROLE`, the forced-off list |
| `config` | The `Config` struct and the ini reader (section 5) |
| `settings_menu` | The settings rows: label, ini key, live or next start; the rows hidden in layer mode |
| `online_guard` | Anti-cheat guard, second-loader check, other-mods notice |
| `optin` | LEGACY: the first-launch card for co-op saves + live quests (never asked in layer mode) |
| `save_io` | LEGACY: file-call redirect for the two-worlds co-op saves. In layer mode only with `[dev] save_io_log` or `coop_world` |
| `two_copy` | Test only: two copies of the game on one PC (`CDMP_ROLE`) |
| `crash_log`, `log`, `hook_error.h` | Exception and exit trace; the flushed file logger; hook error text |

**`game/`** (reads of the game, all guarded)

| File | What it is |
|---|---|
| `offsets.h` | The switch: includes one `offsets_<build>.h`. Active: `offsets_3850.h` (namespace `build_3850`) |
| `offsets_3424.h` ... `offsets_3840.h` | Older builds' tables, kept because newer ones re-export unmoved values from them |
| `safe_memory`, `rtti`, `actor_lookup`, `info_row.h` | Guarded reads; RTTI lookups; find an actor by key; the info-table getter change of 3663 |
| `player_reader`, `camera_reader` | The local player's state; camera and world-to-screen projection |
| `ui_state` | Is a full-screen menu open; `[dev] watch_bytes` |
| `main_menu` | The pause menu's tab-switch hook, Return to Title, the UI-thread tick |
| `game_clock`, `game_errors` | The client clock; the game's internal error messages (installed only with the old sniffer) |

**`net/`, used by the layer**

| File | What it is |
|---|---|
| `coop` | `CoopLink`: glue between the session and the features; routes incoming events. Mixed: its puppet half is LEGACY |
| `coop_lobby` | The title menu's state machine and its `RelKind::World` messages (`kMsg*`) |
| `native_mode`, `native_mode_text.h` | Write `cdmp.ini` for a mode; restart the game; `[native_resume]` |
| `steam_transport`, `steam_join`, `room_code`, `room_codec.h`, `join_args.h` | Steam datagrams; invites and presence; the lobby; code and command-line parsing |
| `direct_ip`, `direct_invite.h` | Radmin VPN / LAN |
| `local_capture` | Mixed: in layer mode the packet observer (`capture_observe_s2c`), our own and the partner's actor keys, and the two exports |
| `coop_activity` | Cutscene and minigame notices, challenge plumbing, the friend menu, RPS, versus arm wrestling |
| `coop_duel`, `coop_hunt`, `coop_race`, `coop_hideseek`, `coop_fishing` | One challenge each |
| `player_hits` | Mixed: in layer mode the duel's hit reactions |
| `coop_revive`, `revive_prompt` | Reviving each other; death prompt, downed pose, teleport hops, far travel, fall guard |
| `coop_travel`, `landing_spot.h` | Summon and follow; where a hop lands |
| `coop_give`, `coop_stash` | Give, trade, wager; the shared stash's list and the chest notices |
| `coop_story` | The story ready check's prompt and press |
| `coop_chat`, `coop_voice` | Text and quick messages; voice |
| `party_scaling`, `boss_safe`, `boss_rules.h` | Scaling (host side); boss detection and rules |
| `kill_feed`, `scoreboard`, `session_summary`, `party_quests` | Feed, records and titles, the end card, quest notices |
| `coop_sync`, `state_audit` | Digests and resync; the "nothing left behind" audit. Written for enemy copies; still called from `run_network` |
| `weather_sync` | Still called in layer mode (see section 3) |
| `dev_script`, `dev_memscan`, `dev_watch`, `lag_probe`, `load_trace`, `quest_events` | Dev and research tools (section 6) |

**`net/`, LEGACY (two-worlds)**

| File | What it was |
|---|---|
| `troc_sniffer` | The packet hooks. In layer mode only `sniffer_inject_c2s` is used, forwarding to the base |
| `remote_puppet`, `puppet_minimap`, `puppet_visibility` | The other player as a copy. In layer mode `puppet_inject_s2c` forwards to the base |
| `enemy_relay`, `native_suppress`, `guest_hits`, `loot_twin`, `learnt_store` | Enemy copies, the guest's enemy zone, guest damage, guest loot, learnt combat values. Three lookups of `enemy_relay.h` (`enemy_variant_any`, `enemy_any_variants`, `enemy_is_hostile_kind`) are still called by the kill feed, the hunt and the scaling |
| `coop_worlds` | Save switching per friend. Still used: the title key presses (`worlds_lobby_press`, `worlds_lobby_guest_new`) |
| `quest_live`, `quest_advance`, `story_sync` | Live quest steps and the story copy. `quest_advance` is installed in layer mode only when `[dev] script` is set |
| `time_sync`, `stage_cinema`, `slowmo`, `save_guard`, `prologue_hold` | Time of day, cinematics for the guest, Focus block, save backup, solo prologue |
| `horse_diag`, `aggro_test`, `attack_probe`, `piece4_test`, `fast_lane`, `xp_share`, `wire_layout.h` | Crash containment for copies, old dev probes, the copy's low-latency lane, XP share, the relayed movement layout. For `fast_lane` and `xp_share` the layer-mode state is inferred, not checked |

**`render/`**: `dx12_hook` (the swap-chain hook and the ImGui frame), `hud` (name tag, party frame, notices, hold
prompts, cards), `game_ui` (game-style drawing helpers, fonts, button glyphs), `coop_page` (the title lobby and the
Co-op tab). **`input/`**: `actions` (every action with its keys and pad buttons, `[keys]`), `pad_input` (XInput hook,
PlayStation pads, input method), `game_input_block` (keeps input from the game under the title menu, while downed
and during the arm-wrestling seat wait). **`src/common/`** (shared with the tools): `protocol` (the link's wire
format, magic "CDMP"), `client_session` (handshake, ping, state), `reliable`, `transport.h` + `udp` (UDP and the
direct knock), `party_scaling.h` (the rules, unit-tested). Its enemy, equipment, playout and save files serve the
LEGACY systems (inferred from their names and users).

## 5. Settings (`coopplus.ini`)

Read by `load_config()` in `src/mod/config.cpp`; a few keys are read in `settings_menu.cpp`, `mod.cpp` and
`input/actions.cpp`. Defaults below are the code's. The shipped file is made by `tools/package-coopplus.ps1` from
`kit/public/cdmp.ini.anfitrion` and differs where noted.

INI rules stated in the files:
- The file must be UTF-16 LE with BOM and CRLF. The reader is the wide Windows INI API; "a UTF-8 file is silently
  ignored key by key" (`scripts/e2e-loopback.ps1`). A missing file is created with defaults.
- Windows reads only the FIRST section of a name: a second `[dev]` block is never read (`docs/LESSONS.md`).
- The base's own reader takes the first copy of a key (`native_mode_text.h`); that is why `[dev] native_extra` keys
  are written before the defaults.
- The Co-op tab writes a change at once (`WritePrivateProfileString`); rows marked "(next start)" apply later.
- Never edit `cdmp.ini`: the layer rewrites it.

| Section | Keys (default) |
|---|---|
| `[general]` | `player_name` (Player: replaced by the Steam name), `startup_delay_ms` (0), `onboarded` and `experimental_asked` (marks the mod writes) |
| `[net]` | `enabled` (1), `transport` udp \| steam \| direct (code: udp; shipped: steam), `role` guest \| host \| auto (code: guest; shipped: auto), `join` friends \| invite (friends), `peer_host` (127.0.0.1), `peer_port` (37015), `send_rate_hz` (20), `bind_host` (empty) |
| `[steam]`, `[room]` | `peer_steamid` (empty), `channel` (67; the layer uses 68); `code` (empty) |
| `[overlay]` | `enabled` (1), `self_marker` (1; shipped 0), `language` (en), `nameplates` (1), `net_hud` (0), `colourblind` (0) |
| `[coop]`, used by the layer | `enabled` (0; shipped 1), `shared_quest_credit` (1), `story_together` (1), `world_items` (lootr), `death_penalty` (0), `item_sharing` (1), `teammate_revive` (1), `downed_pose` (1), `respawn_at` (checkpoint), `boss_death_wait` (1), `join_beside_host` (1), `weather_sync` (1), `voice` (0), `voice_volume` (100), `spoiler_guard` (0), `duel_ring_m` (20), `map_pin_colour` (14), `player_hit_react` (1), `minigame_gauge_start` (1), `minigame_seat_hold` (1) |
| `[coop]`, two-worlds only | `enemy_copies`, `enemy_auto`, `horse`, `equip`, `damage`, `guest_hits`, `guest_hit_stagger`, `guest_loot`, `loot_mode`, `guest_finishes`, `coop_worlds`, `live_quests`, `share_story`, `block_slowmo`, `stage_cinema`, `save_guard`, `suppress*`, `time_sync`, `buffer_ms`, `solo_prologue`, `shared_xp`, `boss_safe` and more: forced off or without effect in layer mode |
| `[scaling]` | `enabled` (1), `health_2p` (1.7, used when there is no `scaling.toml`), `panel_health_2p` and `panel_boss_health_2p` (written by the Co-op tab, 1.0 to 4.0) |
| `[keys]` | `<Action>=Ctrl+F4`, `<Action>_pad=Left`. Action names: `input/actions.cpp` `kBindings` |
| `[native_resume]` | Written by the layer across the co-op restart; dropped after 15 minutes |
| `[dev]` | Test switches, below |

Rows hidden in layer mode (`settings_menu.cpp`): co-op saves + live quests, Loot of shared kills, Guest finishes
the host's enemies, Slow motion (Focus), and both story-copy rows. The host's choices that go into the native ini
(`lobby_set_*` in `coop_lobby.h`) apply at the next Start Co-op. A trap (inferred from `worker()`): `late_init` is
started only when the overlay or the sniffer is on, so with `[overlay] enabled=0` in layer mode
`coop_set_ready()` is never called.

**`[dev]` switches.** They exist for the test harness and for research and never ship set: the profile the package
is built from has no `[dev]` section, and the comments say "tests only", "research runs only", "players never have
one". The ones used with the layer (the other `[dev]` keys in `config.cpp` belong to the two-worlds systems):

| Key | Effect |
|---|---|
| `script=<path>` | The dev script file (section 6) |
| `kill_key=1`, `tp_to=x,y,z`, `tp_offset_m` | Ctrl+Shift+F9 kills our player; Ctrl+Shift+F4 teleports |
| `build_id=<hex>`, `fake_peer_build` | Pretend to be another build (the mismatch test) |
| `fps_cap=N` | Frame cap; the harness sets 40 for every test copy |
| `lobby_skip_play`, `lobby_retry`, `lobby_recover` | Break or replay steps of the join flow; each clears itself in the ini when used |
| `native_extra=k=v,k=v`, `native_record=1` | Extra `[session2]` keys in the native ini; the base records every packet |
| `pad_sim`, `title_pad`, `title_hold_mode`, `rb_test` | Simulated pads and the title's input hold |
| `lobby_see_through`, `wait_see_through`, `ui_preview` | Draw the covers see-through, or show the death screen, for a test screenshot |
| `direct_loopback=1` | The menu's direct Host on 127.0.0.1 (two copies on one PC) |
| `challenge_test`, `duel_test`, `rps_test`, `hunt_test`, `fishing_test`, `hideseek_test`, `versus_test`, `seat_test`, `summary_test` | One-PC stand-ins for the other player |
| `revive_test`, `partner_alive`, `no_revive_prompt`, `fall_guard_test` | Revive and fall-guard tests |
| `voice_test_tone`, `voice_mode`, `watch_bytes`, `minigame_probe`, `stat_log`, `trace_op`, `online_guard_test`, `overlay_no_streamline`, `boss_hp` | Single probes; each has a comment in `config.h` |

## 6. Dev script and test hooks

**Where.** `src/mod/net/dev_script.{h,cpp}`. With `[dev] script=<path>` set, Ctrl+Shift+F6 (game window in front)
runs the file: `run_network` in `mod.cpp` calls `dev_script_run(path, own player key, x, y, z)`. The file is parsed
at once and the steps run on a worker thread. Every step logs a line that starts with `Dev script:` in
`coopplus.log`, which is what a test can look for (inferred). Packets go through the injection bridge of section 1.4.

**File format.** One step per line; `#` starts a comment. In `c2s` / `s2c` payloads `{P}` = our player key,
`{U}` = our user key, `{POS}` = our position; spaces in the hex are ignored; opcodes are decimal.

| Group | Commands as the parser defines them |
|---|---|
| Packets | `c2s <opcode> <hex>`, `s2c <opcode> <hex>` |
| Timing | `wait <ms>` (at most 10 s), `waitfile <path>` (waits up to 5 min for a file a test driver creates, then deletes it) |
| Input | `key <hex vk> <hold ms>`, `pad <hex buttons> <ms> [rx ry]` |
| Teleport | `tp <x> <y> <z>`, `tprel <dx> <dy> <dz>`, `tpfriend`, `tphorse [far]`, `tpwp [dx dz]`, `tpnear [radius] [n]`, `tpanimal [radius] [hex variant] [min hp] [strict]`, `tpvehicle [radius] [n] [type] [min key]`, `tpactor <hex key>`, `tpkill` |
| Lists (log only) | `npcs [radius, default 40] [from]`, `vehicles [radius, default 300]`, `gimmicks [radius, default 60] [x y z]` |
| Kills, loot | `killall`, `killnear [radius, default 15]`, `lootlast`, `killgame [animal name]`, `killfriend`, `killhorse` |
| Co-op tests | `challenge <stage, decimal>`, `acceptch`, `duelhit`, `guesthit <hex attack hash> <frame>`, `ridehorse [timeout s] [hex mount vk]`, `prologuedone`, `trade3111 ...`, `dumpitemmove` |
| Quests, time | `advance <hex mission key>`, `grantxp <sub-level key> <amount>`, `time <hh:mm>`, `day <+N>` |
| Memory research | `poke <hex address> <hex bytes>`, `watch <hex addr> [len] [hits]`, `watchstatus <hex offset> <len> <hits>`, `memscan <hex>`, `memdiff`, `memwatch <rel> <hex> <len> <hits> [nth]`, `fscan`, `ffilter`, `fwatch`, `dscan`, `dfilter`, `dwatch`, `ptrscan <hex actor key>`, `vtscan <hex vtable rva>`, `clockscan`, `gsnap`, `gdiff` (`net/dev_memscan.*`, `net/dev_watch.*`) |

The comment block in `dev_script.h` lists fewer commands than the parser accepts: trust `dev_script.cpp`.

**Other harness-facing features**
- `CDMP_ROLE=host|guest` (environment): per-role file names, the game's short-lived second process of a role is
  left alone, the copy without focus keeps full speed (`two_copy.*`, `native_layer.h`). The restart helper then
  starts the exe directly, not through Steam.
- The harness is `tools/native-port/test/twocopy.ps1` (repo root): `-CoopPlus` copies `coopplus.asi` and writes
  `coopplus.host.ini` / `coopplus.guest.ini`; `-Lobby` drives the title flow; `-HostScript` / `-GuestScript` set
  `[dev] script`; `-HostDev` / `-GuestDev` add `[dev]` keys; `-PackageIni` uses a package's `coopplus.ini`. It has
  machine-specific paths at its top.
- Screenshots: the layer has no screenshot code (searched `src/mod`). The harness takes them from outside
  (`-WaitShots`); the layer only offers the see-through and preview switches above.
- Without the game: `cdmp_host.exe` loads the mod in a bare process, `cdmp_peer.exe` is an echo / relay peer,
  `cdmp_dx12_test.exe` tests the overlay hook (`CDMP_TEST_HOST`, `CDMP_TEST_OVERLAY`).
- `scripts/e2e-loopback.ps1`: two real mod instances over UDP, no game; checks the handshake, the state stream and
  the disconnect from the two logs, then patches one side's build id to prove the mismatch check can fail. It uses
  the normal build's `cdmp.asi`. Its comment says a mismatch only warns; `versions_match` refuses: trust the code.
- `scripts/verify-port.ps1`: offline check of the active `offsets_<build>.h` against the game exe on disk (PE
  timestamp, image size, re-decoded globals, prologue bytes, vtables through RTTI). It finds `offsets.h` from the
  current directory unless `CDMP_ROOT` is set (inferred: the script never sets `$root`). Its literal addresses
  carry comments for builds 3424 to 3549; I did not check that they fit 3850.
- `scripts/check-all.ps1` runs build + unit tests, the room-codec check, verify-port and e2e-loopback in order.
  The unit tests (`tests/tests.cpp`, `cdmp_tests`) also cover the Windows-free headers of `src/mod/net`: room codec,
  direct invite, native mode text, boss rules (per their header comments).

## 7. Build, package, install

### 7.1 Build

Needs Visual Studio 2022 or its Build Tools with the C++ x64 toolset (CMake comes with it). CMake fetches Dear
ImGui v1.92.9b and safetyhook v0.7.0 (with Zydis). Static CRT; `/W4` on the project's own code;
`/PDBALTPATH:cdmp.pdb`. When `src/sim/config.cpp` and `third_party/tomlplusplus/toml.hpp` exist at the repo root,
`coopplus_sim` is linked in (`CDMP_COOPPLUS_SIM=1`): the unit-tested scaling curves and the TOML reader.

```powershell
# Normal tree (the old cdmp.asi, the tools, the tests), from upstream\cd-coop-3446:
.\scripts\build.ps1                    # RelWithDebInfo + unit tests; also -Config Debug, -SkipTests
# Layer tree, from the repo root. First time only (inferred from build.ps1 and the CMake option; no script does it):
cmake -S upstream\cd-coop-3446 -B upstream\cd-coop-3446\build-native-layer -G "Visual Studio 17 2022" -A x64 -DCDMP_NATIVE_LAYER=ON
# Then, as tools\package-native.ps1 does:
cmake --build upstream\cd-coop-3446\build-native-layer --config RelWithDebInfo --target cdmp_mod -- -m /v:minimal
```

`build.ps1` deletes `build\generated\build_id.h`, configures into `build\` (`-G "Visual Studio 17 2022" -A x64`),
builds and runs ctest; output in `build\bin\<Config>\`. The layer's output is
`build-native-layer\bin\RelWithDebInfo\coopplus.asi` and `coopplus.pdb`.

### 7.2 Package

Both scripts are at the repo root and write to `dist\`.

`tools/package-coopplus.ps1` (`-SkipBuild`, `-AllowDirty`, `-Config`) makes the normal (two-worlds) package, which
is also the stage the shared-world package starts from. It refuses uncommitted changes under
`upstream/cd-coop-3446/src` and its `CMakeLists.txt`, runs `build.ps1`, and checks that `build_id.h` names HEAD.
Version = `<VERSION of the root CMakeLists.txt>-alpha+<8 hex of HEAD>`. In `CrimsonDesert-SeamlessCoop-<version>.zip`:
`mod\winmm.dll` (Ultimate ASI Loader v9.7.4, fetched and hash-checked by `tools/fetch-asi-loader.ps1`),
`mod\cdmp.asi`, `mod\cdmp.ini` (one profile for both players, UTF-16), `mod\cdcoop\config\scaling.toml`, the kit
(`install.ps1`, `uninstall.ps1`, `diagnose.ps1`, `vanilla.ps1`, `coopplus-common.ps1`, the four `.cmd` files),
`README.txt`, `CREDITS.md`, `NOTICE.md`, `BUG-REPORT.txt`, `OTHER-MODS.md` (= `docs/compatibility.md`),
`CHANGELOG.md`, `LICENSE.txt`, `THIRD-PARTY-NOTICES.txt`, `source.zip` (a `git archive` of what builds this package)
and `SHA256.txt`. It also makes a `-mod-manager.zip` (the same mod files under `bin64\`) and a
`-symbols-KEEP-PRIVATE.zip`.

`tools/package-native.ps1` (`-SkipNormal`, `-Config`) makes the shared-world package. It runs the script above
unless `-SkipNormal`, refuses uncommitted changes in the base's `src`, builds both DLLs, copies the normal stage, then:
- renames `mod\cdmp.ini` to `mod\coopplus.ini` (the player's settings) and writes a Solo `mod\cdmp.ini`, the same
  text as `native_mode_text.h`;
- replaces `mod\cdmp.asi` with the native base and adds `mod\coopplus.asi`;
- adds `source-native.zip` (a `git archive` of the base at its HEAD) and replaces `README.txt` with
  `kit/coopplus/README-shared-world.txt` (`@VERSION@` and `@NATIVE@` filled in);
- rewrites `SHA256.txt` and makes `...-shared-world.zip`, `...-shared-world-mod-manager.zip` and
  `...-shared-world-symbols-KEEP-PRIVATE.zip` (both DLLs with their PDBs).

Two things to know: the script builds the base from `upstream/cdmp-native` (its own git repository; `native-base/`
is the published copy, made by `tools/sync-native-base.sh`), and the path of `cmake.exe` is hard-coded to the
VS 2022 Build Tools location.

### 7.3 Install (`kit/coopplus/`)

`install.ps1` (started by `Install Co-op+.cmd`) stops at the first problem. In order: find the game through Steam
(or `-GameDir`); refuse while the game runs; compare the exe's version, PE stamp and image size with 1.0.0.3850 (a
mismatch is a note, not a stop); use an ASI loader that is already there, else install the bundled `winmm.dll`;
copy the solo and co-op saves to `Documents\CrimsonDesert-CoopPlus-SaveBackups\<date-time>` and check every file by
SHA-256; keep replaced files as `*.before-coopplus`; copy the files into `bin64` and list them in
`coopplus-installed.txt`. With `coopplus.asi` in the package, `coopplus.ini` is the player's file (an update keeps
it and writes `coopplus.ini.new`) and `cdmp.ini` is replaced; an earlier Co-op+'s `cdmp.ini` settings move to
`coopplus.ini` once. `uninstall.ps1` removes exactly the listed files and puts back `*.before-coopplus`.
`vanilla.ps1` renames `cdmp.asi` and `coopplus.asi` to `*.off` and back. `diagnose.ps1` writes a report and a zip
with both logs to the Desktop, with names, ids, the Windows user, the PC name and addresses taken out (`-NoRedact`
keeps them). `kit/coopplus/README.txt` is the two-worlds readme; the shared-world zip gets the other one.

### 7.4 The build id, and why both players need the same zip

There are two numbers. Do not mix them up.
- **`CDMP_BUILD_ID`**: the first 8 hex digits of the git commit plus a "local changes" flag, written into
  `build_id.h` when CMake CONFIGURES (`CMakeLists.txt`, `cmake/build_id.h.in`). It is in the first line of the log,
  and `package-coopplus.ps1` uses it to prove the binary comes from HEAD (the zip's name carries the same commit).
  It does not move when only the code moves: `build.ps1` deletes the header to force it, and no script does that
  for the layer tree.
- **The handshake build**: since 2026-11-12 `mod_build()` in `mod.cpp` is an FNV-1a hash of the installed
  `coopplus.asi` followed by the `cdmp.asi` beside it (never 0). The log says "Build for the handshake: XXXXXXXX".
  The code comment gives the reason: every package from 2026-11-10 on reported the same configure-time commit, so
  two different packages passed the "same build" test and two testers played a session with one build each.

So both players need byte-identical copies of both DLLs, which in practice means the same zip; half an update (one
file old) is refused too. Why so strict (inferred): the link's message formats change with the code, and apart
from `kVersion` this check is the only guard.

## 8. Where to start reading

1. `kit/coopplus/README-shared-world.txt`: what the player gets.
2. `docs/research/native-coopplus-layer.md`, then `docs/design/native-join-and-saves.md`: why two DLLs; the join design.
3. `src/mod/native_layer.h`: 80 lines that say what the layer is not.
4. `CMakeLists.txt`: targets, the option, the build id.
5. `src/mod/mod.cpp`: `worker()`, then `late_init()`, `run_coop()`, `run_network()`. Search `kNativeLayer`.
6. `src/mod/config.h` and `config.cpp`: every key. Many comments in `config.h` are of the two-worlds era.
7. `src/mod/net/native_mode_text.h`: the exact native ini per mode, with the history of each key.
8. `src/mod/net/coop_lobby.h`, then `coop_lobby.cpp` (`lobby_tick`, `lobby_on_message`, `lobby_choose`).
9. `src/common/protocol.h` and `src/common/client_session.cpp`: the link and the build check.
10. `src/mod/net/local_capture.cpp`, the last 30 lines: the bridge from the base.
11. `src/mod/net/coop_activity.h`: challenges and the friend menu; then one challenge, for example `coop_duel.h`.
12. `src/mod/render/coop_page.cpp` and `src/mod/settings_menu.cpp`: the menus, and how a settings row is made.
13. `src/mod/net/revive_prompt.h` and `coop_revive.h`: death, revive, travel.
14. `src/mod/net/coop_give.h` and `coop_stash.h`: items.
15. `src/mod/game/offsets.h` and `offsets_3850.h`, with `src/mod/net/dev_script.h`: what a port to a new game
    build touches, and the tool to test it.

## 9. Docs that describe something else, and what I could not determine

- `docs/protocol.md` describes an earlier design (repo-root `src/net/protocol.*`, magic `CDC1`). The layer's wire
  format is `src/common/protocol.h` (magic "CDMP", `kVersion` 12).
- `docs/COOP-FEATURES.md`, `docs/world-state-rules.md`, `docs/progression-sync.md`, `docs/design/coop-worlds.md`
  and `docs/error-messages.md` describe the two-worlds mode (hotkeys, F8 panel, `cdmp.ini`, each player's own
  world). Some of their message texts are still in the code; the model is not.
- Some comments are stale against their own code, for example `config.h` on `coop_suppress`, and
  `net/party_scaling.h` saying scaling is "off by default" while `config.cpp` reads `[scaling] enabled` as 1.
- Not determined: how the joined player starts fresh on a New Co-op Save; what the layer's `weather_sync` does
  beside the base's; how the friend's map pin is made without a puppet; whether `fast_lane` and `xp_share` do
  anything in layer mode; whether `verify-port.ps1`'s literal tables fit 3850; the exact command once used to
  configure `build-native-layer`.

---

<!-- from docs/handoff/40-open-problems.md -->

# 40. Open problems: what is still broken or unproven, and what is already known

State of the notes on 10 Dec 2026, game build 1.0.0.3850. Sources: PROGRESS.md (the developer's log), ROADMAP.md,
the known issues in kit/coopplus/README-shared-world.txt, docs/research/, docs/LESSONS.md and the comments in
native-base/src/mod/session2/guest_s3.cpp. Most important first: crashes (1), hangs (2), then what does not work
for the joined player (3-5), what was never tested (6-8), small items (9), and the diagnostics you can use (10).

Reading rules:
- Host = the player whose game runs the world (user 0x90100000, character 0xA0100001 in the logs). Joined player /
  user 2 / guest = the friend (character 0xA0100066; user 0x90100065 in the probe lines).
- Addresses are RVAs in the game exe ("exe+0x...") and are valid ONLY for the build written next to them. Packet
  numbers change between builds too. csNNN / tcBNNN = two copies of the game on one PC; ppNN = a full
  release-checklist pass; 8 hex digits = a package.
- "(inferred)" = a deduction made while writing this file, not a statement in the notes. "(not found)" = looked for
  in the notes and not seen.
- Not available to you: `build/` is not in git (PROGRESS.md, 3 Dec), so the csNNN scripts and outputs under
  build/native/ are on the developer's PC only unless the handoff ships them; "scratchpad" scripts (allocguard.py,
  meshrefs.py, mdinfo.py, errtable73.csv ...) were session files; build/decomp is private.
- No working two-PC session on game 1.0.0.3850 is recorded with report zips (inferred: the last tester zips of real
  sessions are 24-26 Nov on 1.0.0.3732; after the 3850 port only Borque's failed connection and Crusader's question
  came in, and "no tester report since 4 Dec"). Everything below marked "one PC" has that limit.

---

## 1. Crashes and memory races

### 1.1 The joined player's rare crash in the game's allocator

- **Symptom.** The joined player's game ends with an unhandled 0xC0000005 at exe+0x4CF1787 (3850) on its main
  thread, reading a garbage address (0x351B00000002 in the one case). A second fault at exe+0x4CF17C4 (3850) follows
  in the crash path (the same corrupted list). The host's game runs on.
- **How often / who.** Once: cs168c, 4 Dec 2026 16:35:12, on the posted build 2f9dfe01, ~3 minutes after entering
  the world, at the Rodbel dock in round 1 of a travel run. So far 1 in 4 long runs (cs168, cs168b, cs168c, cs168d:
  45-50 minutes of both players travelling together) and none in pp84's 29 game steps. No tester report is recorded.
- **What is known.**
  - The site is the game's small-block allocator (entry exe+0x4CF175C, 3850) popping bucket 4 (0x20-byte blocks) of
    the pool table at exe+0x70B0740 (3850). Pool +0x10 = the free list's head, +0x18 = a count the pop increments.
    The head was {u32 2, u32 0x351B}: a FREE block's first qword (its link) had been overwritten while it was free
    (a write after free), and the pop before moved it into the head. Both pop entries are disassembled in the
    comment above `kAllocPop1` in guest_s3.cpp.
  - The allocation that faulted is innocent (3850 call chain 0x5B7EBA -> 0x30D69B0 -> 0x30EFEB0 -> alloc(0x20, 8)).
    {2, 0x351B} is not a scene id of that moment (0x320-0x332) and not a key the mod logs.
  - The mod's own minidump (cdmp_crash.guest_20261204-163512_61112_1.dmp in the game's bin64 folder, developer's PC)
    has no memory map and no heap; only the crashing stack and the pool were read from it.
  - In the second before: GuestSeqRestore swapped ~20 NPCs' seq_bodyanim_action for a wait, ShopTwin replayed early
    state and made twins for scenes 0x320-0x332. Both are common (40 twins in cs168b, no crash).
- **What was tried (static, 4 Dec).** Ruled out as the writer: GuestSeqRestore (writes only the hooked function's
  own stack frame, guest_seq_restore.cpp:217-221); ShopTwin (no game pointer: a byte copy replayed as a new packet,
  guest.cpp:1913-1921); the mesh lists of 1.2 (11212 list checks, 0 bad entries, 0 grow faults before the crash;
  that list holds pointers, not this value); the dock round's packets (the same in cs168 / cs168b). Left: a
  game-side race made likelier by the joined player's load (the class of 1.2), or a hook that writes game heap.
- **Mitigation in the build.** `alloc_veh` in guest_s3.cpp (native a80206a; first packaged as 7534cee8; NOT in
  2f9dfe01, the last build posted before the final one). A read fault exactly at exe+0x4CF1787 or exe+0x4CF17C4
  (3850) whose address is the head register and whose pool +0x10 still holds that head: the list is dropped, the
  register zeroed, and the pop continues on the game's own empty-pool path (exe+0x4CF1776 / exe+0x4CF17B1, refill
  exe+0x4CF5790; 3850). The blocks behind the bad link leak. Armed on both games; at most 32 drops per process,
  then the crash as before. Log: WRN "GuestS3 guard: the allocator met N broken free list(s) ... this session's
  game state is suspect". Checked by a byte compare with the 3850 exe and a scan for branches to the two reads
  (allocguard.py), an independent review, 98 of 98 native unit tests, and pp85 on 7534cee8 (25 game steps passed;
  the pass was cut off after 26 of 32 steps and its static step failed because cdmp.asi was relinked after
  packaging: LESSONS, "Build nothing between packaging and the checklist"). The guard has never been seen to act in
  a game (inferred: no such WRN line is reported anywhere in the notes).
- **Best next step.** The notes stop at the guard and call it "first aid, not the fix" (LESSONS). (inferred) Get a
  full-memory dump of a hit and treat every "broken free list" WRN in a tester log as a new sample: compare what
  the joined player's game did in the seconds before. cs168.sh is the only known way to provoke it (50 min, ~1 in 4).

### 1.2 The mesh-update list race (joined player; appeared with game 1.0.0.3840)

- **Symptom.** The joined player's game crashed in the game's mesh-update job or its lists: exe+0x3E74E73 (3850;
  exe+0x3E74F73 on 3840) reading 0x138; exe+0x35BA868 (3850) writing through a stale pointer (0x40911112, a float)
  in the lists' sort exe+0x35BA800; exe+0x473158 (3850) in the pointer-array grow exe+0x4730A0. All come a few
  seconds (1-6 s) after the HOST arrives from far away (e.g. a teleport into Hernand).
- **How often / who.** Before the guards: in every u2revive and armwrest checklist run since 3840 and in farfight2
  (pp75, 30 Nov), never on 3732. The sort crash: pp76 farfight2 (1 Dec). The grow crash: cs150a (1 Dec 21:09, 5 s
  after the host's teleport). One PC only.
- **What is known** (3850 addresses; comments above `kMeshNull` / `kMeshGrow` in guest_s3.cpp; PROGRESS, 1 Dec).
  - The job's run exe+0x42C10C0 (slot 2 of vtable exe+0x632E400) walks two processing lists: 16-byte entries at
    [exe+0x73A3210] (count [exe+0x73A3218]) and node pointers at [exe+0x73A3220] (count [exe+0x73A3228]), and calls
    exe+0x3E74E50 per object, whose first read is the object's flag byte +0x138: an empty entry crashes there.
  - Only exe+0x42C0D90 writes the processing lists: it swaps them with the pending ones (exe+0x73A31F0 /
    exe+0x73A3200) and submits the job (caller exe+0x42BFF33 in the frame function exe+0x42BEFF0). A probe (cs148a)
    saw 0 of 3000+ swaps overlap a running job, so the bad entries are already in the PENDING list.
  - Pending list 1 is pushed by exe+0x35B37D0 with NO lock (slot written, then a plain `inc dword
    [exe+0x73A31F8]`); its grow exe+0x35C54A0 copies to a new buffer and FREES the old one. Callers: exe+0x3810EB0
    (two small wrappers) and two sites inside the protected (.sxdata) code. Pending list 2 (exe+0x73A3200) is
    pushed only from inside the protection. Two pushers on two threads explain both forms: a counted slot not yet
    written = null; a write into the freed buffer after a grow = garbage.
  - The job and the per-object update are instruction for instruction 3732's (exe+0x41529A0 / exe+0x3D14880 on
    3732): the job did not change; something new on 3840+ feeds the pending lists.
- **What was tried.** About 20 one-setting runs (cs140a-f, cs141a-d, cs142a-c, cs143a, cs146b/c, cs147a/b): scene
  routing, shop twins, schedule loads, level-state share, the remote-update guard, both interpolations, the combat
  stream, all optional joined-player features in two halves, each switched off. Empty entries came in every
  variant; the zero runs were luck (LESSONS, "A crash in the game's own code: read the caller before bisecting
  settings"). Denying the host character's own scene resources (cs140f) only moved the crash to exe+0xC2D858
  (3850). A "wait for the job before the swap" hook (mesh_job_sync) was dropped after cs148a.
- **Mitigation in the build** (guest_s3.cpp, both games; each checks its bytes before arming): `kMeshNull` (a fault
  at exe+0x3E74E73 with RCX = 0 resumes at the function's own exit exe+0x3E7527F; 3850); `mesh_list_check`
  ([session2] mesh_list_check, default 1: before each job run, a non-null entry whose node is not 8-aligned, not
  readable, or whose vtable lies outside the game image is set to null, which the game skips); `kMeshGrow` (native
  b1e4a1a: a fault at exe+0x473158 with RBX = one of the two lists nulls the new slot and resumes at exe+0x47315C;
  3850). Since then the crash-prone steps pass (pp77s: 1-5 empty entries skipped per run, 0 bad entries nulled).
- **Best next step.** The notes: "not lockable from here (list 2's pushers are virtualised) ... the cause is open".
  (inferred) Log the thread id of each call of exe+0x35B37D0 (3850) to name the second pusher, and look for what
  3840 added that pushes from another thread while the joined player's game takes in the host's scenes. The notes
  treat the allocator crash (1.1) as the same class (writes into freed buffers).

### 1.3 A released request called on the host's server logic thread

- **Symptom.** The HOST's game crashed during its own load at exe+0x169FA80 (3850) reading 0x28, on the server's
  logic thread, 13 ms after its own MoveFieldAck.
- **How often / who.** Once in about 60 runs: pp76, step shop, 1 Dec 2026. It did not repeat in pp77s.
- **What is known.** exe+0x169F9D0 (3850; called from protected code) takes the lock at +0x50 and, unless the object
  at [rdi+0x160] is the static sentinel exe+0x70BE008 or byte +0x19F is set, marks it and calls its virtual 0x28.
  The object's vtable read 0: a request already released and zeroed. Who released it is not known.
- **Tried / mitigation.** Only a guard, `kReqDead` (native b827c87): a fault at that call with RAX = 0 resumes at
  the function's own skip exe+0x169FA9B (3850); armed on both games. Log when it acts: "GuestS3 guard: N released
  request(s) skipped at exe+0x169FA80". Whether it has acted since: (not found).
- **Best next step.** (inferred) Wait for that line in a host log; "13 ms after MoveFieldAck" is the only lead.

### 1.4 Caught faults that show up in logs (do not mistake them for new bugs)

- "Crash log" first-chance lines at cdmp.asi's guarded reads (`game::fast_read`; guest_seq_route's read under __try,
  2 of 29 runs in pp84) and a "first-chance AV ... kind 0x8" on a system DLL page at start (a hook-install race,
  66+ logs): known, harmless. Start-up ERR lines of every 3850 run: "GuestXVeto unsupported build" and three
  "User2Stages REFUSED" (modules still on 2976 code that refuse to install).
- StoryDouble's hide setter faulted on NPCs bound 0.1-0.2 s earlier (pp82 newsave at exe+0xBE52CE, cs168 at
  exe+0x9054D2C; both 3850; also cs150k, cs157a). Fixed by a readiness check and hiding one pass later (native
  3413f0a, 686eaba). One NPC hand-over faulted on a tester's host (25 Nov, game 3732, 1 in 31 talk hand-overs); a
  faulted hand-over is now told to both games (docs/research/two-pc-cecco-arctic-1125.md, section 2).

---

## 2. The host's game stalling, and the U-e quarantine

### 2.1 The host's server stops taking requests ("endless loading screen")

- **Symptom.** The joined player's trip to the host showed a loading screen that never ended; the host's own trip
  to the friend failed too.
- **How often / who.** One session: Borque, two PCs, 25 Nov 2026, build 527e283a (game 3732). His host's
  ServerRunThread took no input for 29.7 s, 26.3 s and 152.7 s. His working session the day before stalled only
  2.0 / 2.0 / 2.3 s at the same moment. Brycecco + Arcticwolf's 25 Nov session had 0 stalls; no one-PC run has one.
- **What is known.** The join itself worked; the loading screen was the mod's own far travel waiting on the stalled
  server. Between his two sessions the host's version.dll changed (most likely Definitive Mod Manager's ASI loader,
  with DmmRuntime.asi beside it) and the build changed (2451dff5 -> 527e283a). "PARK-ASKED" in the stall line is
  the game's autosave pause, a bystander. Root of the stall NOT determined.
- **What was tried.** Borque was asked for one session with the old version.dll or without the other .asi files:
  an answer is (not found). cs127b-d reproduced the EFFECT with a forced 25 s sleep and fixed the mod's handling.
- **Mitigation in the build** (since a03a63b9). A far travel not yet started waits in the world with a note; one
  under way neither resends nor times out until the server answers; within 30 s of a stall's end one request only;
  the join's trip waits for the host's word that the friend's own load is done. The host's cdmp.log says what the
  server was in ("Session2 inject: the server has not taken our buffers for N ms ...", then "stall sample" lines
  with a stack). How to read them: docs/research/server-stall-diagnostics.md (addresses and packet numbers there
  are 3732's). The checklist step "stall" keeps this path tested.
- **Best next step.** A tester's host log with "stall sample" lines: is ServerRunThread in game code, in cdmp.asi,
  or in another mod's module? Naming a cdmp+0x... frame needs the build's private symbols zip.

### 2.2 U-e's respawn loop and the per-slot quarantine (ROADMAP M02)

- **Symptom.** In cs168 (4 Dec, ce1c540d) the host logged "User2Stages [CONTROL ABORT] more than 10 reason-42
  logouts of assigned NPCs in a minute that repeat the same stage slots"; from then no NPC was handed to the joined
  player's game for the rest of the run (503 later births stayed with the host).
- **How often / who.** Once, one PC; no tester log has it. Not in cs168b on the same scripted route, nor in pp84's
  29 host logs (reason-42 logouts 0, quarantined slots 0).
- **What is known.** Not a travel artifact: user 2's own QUEST stage 0x20002EF2 (chapter05_gatecrasher, the imp
  banquet boss battle, scene cd_seq_quest_imp_banquet_9000_11) put a new NPC into each of 4 nodes every ~3 s and
  each was logged out by its AI (reason 42): the native base's "S31 respawn loop", 12 repeats in 4 slots, 12 s
  after 105 NPCs were handed to user 2 at the Hernand tavern. Why that stage started in cs168 and not in cs168b is
  unknown (same world clock).
- **Built.** A per-slot quarantine (native d884cf9, in 2f9dfe01): a slot with a proven repeat keeps its births with
  the host for the rest of the run; the run-wide abort stays as the backstop. Unit test and independent review only.
- **Missing proof.** The quarantine has never acted in a game. Look for "quarantined slots N (births kept with the
  host M, set full F)" in the host's User2Stages summary; a CONTROL ABORT line fails any checklist step.
- **Best next step.** Find what starts stage 0x20002EF2 for user 2 and replay it, or wait for it in tester logs.
- Fixed from the same run: the joined player's schedule-file loads hit a per-session cap of 1024 after ~33 minutes
  (its NPCs at new places then had no schedule); now a rolling cap (native 686eaba).

---

## 3. World gimmicks the joined player cannot run (fishing, mining, trees, windows, loose objects)

One root cause for most of this section: every world gimmick's controller (actor +0x90) is the HOST's user, on both
games, and a client runs a gimmick's events only when its own user is the controller. The joined player's game
refuses its own gimmick-event requests (cs153e: 5138 of 5138, eErrNoActorNotExist; cs153g: 4254 on 414 gimmicks).

### 3.1 Fishing as the joined player

- **Symptom / who.** No fish, no cast: the aim mark never turns blue. Borque, two PCs, 18 Nov; every one-PC run.
- **What is known** (cs153a-t, 2-3 Dec, 3850).
  - Fish are summoned by a fishing spot's "summoner", an on-demand scene gimmick: a client asks with
    SceneLevelOnDemandGimmickSpawnReq 2481; the server answers UpdateOnDemandGimmickAck 2372 or
    SpawnOnDemandGimmickNak 2934; the actor's load (ActorLoadDataAck 2005) makes each client run its initial frame
    events; only the controller's client passes the check and sends GimmickExecuteSummonCharacterFrameEventReq 3010
    (numbers for 3850; older notes call the summon 2594).
  - The runner is exe+0xA4AF50, called from exe+0xA541AB inside exe+0xA54060 = ClientGimmickActorComponent (vtable
    exe+0x5B57180) slot 96 (3850). Slot 96's caller is exe+0xDE50146, a thunk at exe+0xDE50120 in the protected
    section (3850): what starts a summoner's frame events is not readable.
  - Far from the host the summoner spawns and loads for the joined player alone (its requests are accepted), but NO
    frame event runs on either game. With the host near, the joined player's arrival fires a summoner on both games
    and only the host's client passes the controller check.
  - The server's 2481 worker exe+0x2C05D20 (3850) and its seven checks are written out in PROGRESS (3 Dec, cs153o).
    The refusals seen (FailSpawnOnDemandGimmick, InvalidSceneLevelNameHash) are not the fishing problem.
- **What was tried.** Three native switches, each working as a mechanism and still without a fish (cs153k/l/m):
  `gimmick_handoff` (hands world gimmicks near the far joined player to its game: 174 handed, 0 failed),
  `gimmick_use`, `trigger_share` (replays the host's trigger states; both clients then reported the same triggers,
  a duplicate-report risk). All three stay default 0.
- **Side find, fixed.** Each client asked the server to unspawn the other's on-demand objects every ~20 s (the
  "tug of war", up to 16 rebuilds per object); `ondemand_owner=1` (host default since adc8a614) stops it. Still
  true: an object spawned on the joined player's request blocks the host's own spawn of it (FailSpawn, retried).
- **Mitigation.** None; a known issue in the README.
- **Best next step.** The notes: research "the server's per-place gimmick activity around user 2" (the server most
  likely runs a place's gimmicks only around the field owner). Near-host fishing by the joined player was never
  tested cleanly (the Rodbel dock's bandits wake with the host; the aim never reached the fish): a tester item,
  "fish with the host standing near you".

### 3.2 Mining with the hand drill

- Borque (18 Nov): "mining with the hand drill, the host's broken ore". Assumed to be the same gimmick class; no run
  ever mined (not found). Tool item keys (build/port3479/items_3549.tsv): Equip_Pickaxe 950004, Mining_Drill
  1001294; the dev script's `trade3111` line gives any item (docs/research/tree-chop-mining-controls.md).
  No mitigation. Next: a tester's two zips after mining, or a one-PC run at Howling Hill's cliffs.

### 3.3 A tree the joined player fells shows twice for the host

- **Symptom / who.** A duplicated felled tree on the host's screen (Borque's two-PC session, 17 Nov).
- **What is known.** Two leads. (a) The native base's research: CreateProjectileFromGimmickEventReq has no controller
  check on the server, so two games running one gimmick event make the projectile twice; `gimmick_event_dedup`
  (default 0; run "probe" first) withholds the joined player's copy. (b) The tug of war of 3.1, now fixed. Whether
  the tree still doubles with `ondemand_owner=1` is unknown: no test has felled a tree.
- **What was tried.** cs155-cs155e (3850): the joined player's felling axe was found by its icon and equipped
  (invpick.py); the trunk takes the blue focus ring, but LB offers only Kick and axe strikes fell nothing; the
  probes counted 0 on both sides. The felling control on 3850 is not known (maybe the Tool slot of later patches).
- **Mitigation / next.** None; known issue. A tester's zips after felling one tree, with both probes on.

### 3.4 Church windows and the grindstone

- Brycecco (25 Nov): "neither player can open windows"; the joined player's grindstone does nothing. The joined
  player's window interaction (0x2BA1) reached the host's server and was accepted, then nothing came for its
  character: read as the same gimmick class. cs136a/b could not reach the window prompt by script. Parked.

### 3.5 Loose objects the joined player knocks over stay put for the host (T23, cosmetic)

- **Evidence.** cs165 / cs165b / cs165c (3 Dec, 3850, Rodbel dock): the joined player knocked the fish-drying
  racks; on its game the pieces fell 1.4-2.0 m, on the host's game the same keys stayed in place.
- **What is known.** Breakable SCENERY is shared both ways (BreakSceneObjectReq 3131 -> BreakSceneObjectAck 2707,
  3850). The rack pieces are type-7 objects controlled by the host's user; the server takes transform requests only
  from the controller, so the joined player's MoveActorReq 2561 / RotateActorReq 2582 (3850) go nowhere. Its game
  sends them whenever its physics moves a piece, from the first second after load: there is no clean "the other
  player knocked it" trigger.
- **Tried.** Design only (ROADMAP T23): an ai_handoff "object" rule, set aside because it would turn the bug
  around for the host's knocks. A real fix lets control follow the last knocker both ways (a hook on refused
  transform requests and a re-offer after the hand-over; a server-thread change, review first).
- **Mitigation.** Known issue in the README. Still unchecked: levers and gates (none found near the test spots).

---

## 4. Things the joined player does not see or cannot finish

### 4.1 The host's armour dye

- **Symptom / who.** The joined player does not see the host's dye (Borque, 17-18 Nov).
- **What is known.** The dye Acks go to the dyer's client only. A copy is built and always on: `dye_share_host_
  sniffed` in native-base/src/mod/session2/session2.cpp sends the host client's DyeItemListByEquipSlotAck to user 2
  and logs "Session2 dye share: the host's dye of 0x... copied to user 2". It has never run on a real dye. The
  notes disagree on the fallback: ROADMAP P1 plans to re-send the dyed item as an OtherEquipItemAck; PROGRESS
  (2 Dec) says a dye never travels in that packet, only the item key.
- **What was tried.** cs137a-h, five scripted ways: the dye screen never opened by script (on the test save,
  pressing A at "(A) Dye" sends nothing). The item table at hand has no dye items.
- **Related.** Borque (26 Nov, a03a63b9): after the dye screen the joined player took no input for 3 minutes;
  opening and closing a menu brought it back (the workaround told to players). Cause not found.
- **Next.** One real dye with both zips: look for the "dye share" line and what the joined player's game did.

### 4.2 City NPCs sitting on benches stand in a T-pose (joined player only)

- **Who.** Borque (17 Nov); Brycecco (25 Nov: some "?" shopkeepers T-posed). Never reproduced (cs58a, cs58b, cs64a).
- **What is known.** Lead: GuestSeqRestore swaps a remote NPC's seq_bodyanim_action it cannot find for an idle wait
  (31 times in Borque's session; pp79: armwrest 19, versus 18, newsave 19, shop 2). The arm-wrestling table's
  people were such a case: bound to the HOST's copy of their scene, which never runs on the joined player's game;
  a twin of the scene (`twin_extra`) cured that table, and the bench sitters are "most likely the same case". A
  second candidate was fixed in ee0cecf0 (stage fields read 8 bytes off: duplicate townsfolk).
- **Mitigation / next.** None specific. A tester log that names the actors (the "SUBSTITUTED (idle wait)" lines
  give keys), then a twin for that scene's resource hash through `twin_extra`.

### 4.3 Taming a wild horse as the joined player

- **Symptom / who.** The last taming step is refused by the host's server (eErrNoFailedStageChartBranchCondition);
  the joined player stayed mounted with no input. Borque, two PCs, 24 Nov (game 3732).
- **What is known.** docs/research/taming-refusal-3732.md (3732 addresses throughout). The joined player's taming
  scene lives in the HOST's stage manager, whose one "focus stage" slot (+0x90 / +0x98 / +0xA0) both players share;
  a flagged step is refused while another stage holds the focus. Likely, not proven on a taming.
- **What was tried.** (1) A release: 6 s after such a refusal the scene is ended for the joined player (native
  c63f8b4). (2) A per-player focus slot, `user2_focus_slot` (5.1): first ran on the wrong thread, was redone, then
  switched off for other reasons.
- **Mitigation in the build.** Only the 6 s release: the player is freed, the horse is most likely not tamed. The
  README's "this build has a new fix for it" means the slot, which the layer no longer switches on (inferred from
  upstream/cd-coop-3446/src/mod/net/native_mode_text.h: that README line is stale).
- **Next.** A tester's taming with both zips ("ShopProbe [branch why]" names the focus holder). Not scriptable.

---

## 5. Talks and story scenes

### 5.1 While the host is in a conversation, the joined player's talks are refused ("BUG 2")

- **Symptom / who.** While the host holds any talk, the joined player's talk to ANY NPC fails (a note says the host
  is busy). Testers, 16 Nov; reproduced in cs125a (25 Nov, 3732).
- **What is known.** The refusal code 0x58C8345D is eErrNoInvalidStageChartInteractionCondition (3732): the talk's
  stage-chart check goes through the host's stage manager, whose focus the host's talk holds (the slot of 4.3).
- **What was tried.** `user2_focus_slot=1` with a window around the joined player's talk check on the server's
  logic thread: cs128 talkwhile 28 / 0, pp60 passed, posted as a03a63b9. The same afternoon testers hit three HOST
  story stops on a03a63b9 and none on 614591d0: Shia's pendant pickup refused 23 times with 0x7B1E861C =
  eErrNoGimmickNotInteractableState, a castle door with no prompt, a mission that would not start (pendant and
  door worked after a reload). The slot's counters showed nothing wrong; the link is not proven.
- **Mitigation in the build.** The slot is OFF (since b95eef38): the joined player waits for the host's talk to
  end. The talkwhile step is out of the release checklist.
- **Best next step.** With the slot on, find what puts a host story gimmick into a "not interactable" state: the
  check is exe+0x2359110 (3732; the error global is loaded at exe+0x2359205) and the note's next probe sits at
  exe+0x23591E5 (3732), logging the gimmick's state byte (two-pc-cecco-arctic-1125.md, 3b). Map them to 3850
  first. Repro of the talk case: `tools/prepost.sh talkwhile` (build/native/cs125.sh).

### 5.2 Story scenes that start from a TALK do not wait for both players

- **State.** The ready check (`story_gate=hold`, on with "Story scenes together") holds only a player's entry into
  a story step's MAIN scene (cd_seq_quest_<quest>_<step>_00) and that step's _dlc volume. Scenes started by a talk
  are not held: not built.
- **What is known.** docs/research/shared-cutscenes.md. Scripted talks at the cabin never opened, with or without
  the doubled story people (cs79, cs79b, cs79c), so there is no one-PC bench. The doubles themselves are fixed
  (`story_double_hide=2`, both games).
- **Next.** A hands-on run of a talk-started story scene with the gate's probe lines, then the hold for talks.

### 5.3 Arm wrestling: the host alone, Edward's solo report, one chair

- cs167-cs167d and cs122a-d: a host alone in its co-op world (no friend) holds R on the organizer with the prompt in
  focus and no request reaches the server; every co-op run opens it. Lead: the client's interaction check
  (ClientInteractionActorComponent slot 46 -> 0x2359460 -> 0x23607D0, 3732 numbers; "blocked by another live stage").
- Edward (Xbox pad, true solo with the mod installed, 25 Nov): once "jumping", once a match whose bar never fills.
  True solo cannot be run into the world on the developer's PC (nothing redirects the saves in solo). Open.
- Versus at ONE table can hang if the second player sits down within ~15 s of the first (both use the table's one
  chair); `[coop] minigame_seat_hold=1` holds the second player's input meanwhile. Listed as a known issue.

---

## 6. Bosses, world events, story-only places

### 6.1 Boss fights for two players (B07): never tested

- **State.** No boss fight has been run with two players by the developer; no test save stands at a boss.
- **Tester evidence.** Brycecco (23 Nov): the joined player saw a boss's health bar and effects but not the boss.
  The cause found (hide bit 9 never cleared) was fixed by the hide mirror and seen working on two PCs for ordinary
  NPCs; "a boss still unchecked". Brycecco (25 Nov): the host took no damage in the prologue's fights; guides say
  the Myurdin fight is scripted, so this fits the game. Brycecco (26 Nov, solo with the mod, 3732): at the
  stolen-quarry drill boss neither he nor the boss took damage; a zip and a Vanilla-mode run were asked, a
  follow-up is (not found).
- **What is known.** docs/research/boss-audit.md (top table). Open questions: quest credit when the JOINED player
  lands the final blow, whether the AI hand-over's fight rule should leave bosses alone, grabs, arena locks,
  cinematics. Rematches exist since patch 1.05 (Journal > Knowledge > Memory Fragments > Bosses; hold up the lantern
  at the boss's arena). The host's game loads a level 'BossRematch_Her' (hash 0x9E31DC67) region-wide, with no
  position; the test save's beaten bosses are Matthias, Kailok, Reed Devil, Marni's Excavatron.
- **Tried.** cs156b-h mapped the menus; no fragment position was found. Parked as a tester item.
- **Next.** A tester pair at a fragment with the lantern up; read every row of the audit table off both logs.

### 6.2 World events and sieges (B03)

- Seen on one PC: the Rodbel dock's "Reinforcements" stage (both games log it) and Fort Windridge's soldiers
  fighting both players. A siege was never seen. Lead from web guides, unchecked: since patch 1.05 liberated forts
  are re-occupied after a loading screen (Settings > Gameplay > Re-blockade Frequency = War); no test save has one.

### 6.3 Places that exist only in one player's story (the Abyss island, the castle's "shining gate")

- **Symptom / who.** 25 Nov, two PCs (614591d0): the host's story moved it to an Abyss island right after "Into the
  Fog"; the joined player followed with Go to my friend and fell through the world (no ground in its game). On 26
  Nov the same gap left the joined player behind at Hernand Castle's gate, although its quest step was credited.
- **What is known.** Those levels are loaded by the host's own story stage ("owner native", never "ready for user
  2"). There is no load-by-name in the client (a decomp read of 3576): story levels are switched by GameLevel
  states, which the server sends to the field owner only.
- **Mitigation in the build.** The fall guard (layer, revive_prompt.cpp): a straight drop after a trip takes the
  player back, shows a note and refuses that spot for 5 minutes (checklist step "fall"). And `level_state_share=1`
  (host default since 26 Nov) copies each ChangeGameLevelStateAck to the joined player under its own key.
- **Unproven.** Whether that copy makes the place appear: no save has a story step that changes a state while both
  play. A cheat packet with a guessed layout (ChangeGameLevelStateByCheatReq 2763 on 3850, cs160) CRASHED the
  host's game at exe+0x2F44719 (3850): do not resend it with guessed heads.
- **Next.** A tester session: "LevelStateShare ... COPIED to user 2" in the host log around the gate / island, and
  whether the joined player can then walk in. If copied and still missing, the place is not a GameLevel state.

---

## 7. Two-PC unknowns

- **Never covered on the developer's PC** (docs/tests/RELEASE-CHECKLIST.md): two PCs and two Steam accounts, a real
  internet link, AMD and Intel graphics cards, a controller in a player's hands, sessions longer than about ten
  minutes per step (the longest one-PC runs are cs168's 50 minutes). The owner could not test on two PCs.
- **Steam relay.** 10 Nov (Borque): the relay carried ~70 KB/s while the host's tunnel sent 340-570 KB/s entering
  Hernand; the backlog hit its 16 MB cap and the link broke. Fixed with `tunnel_compress=1`. Borque's 24 Nov
  session over Steam held (3732). Relay throughput on 3850 builds: no data.
- **AMD / Intel.** A tester's AMD card (12 Nov) presented through a swap-chain class the overlay did not hook: no
  Co-op menu. The fix is tested here only as a mechanism (steps latehook and fsr, on an Nvidia card).
  Confirmation on real AMD / Intel hardware: (not found).
- **Controllers.** Tests use a simulated XInput pad. Real-pad reports: Edward's (5.3). A PlayStation pad: never.
- **"Looking for host" / the Spacewar app id (Borque, 3-4 Dec).** His zip shows his game hosting, then taking
  Steam's Join twice, "connecting", never connected, and "Steam: no friends are playing Crimson Desert right now":
  the friend's game was not running as Crimson Desert on the friend's own account. They play from one Steam library
  and start the game under Spacewar's app id (480). Answer given: Co-op+ needs each player on their own Steam
  account and copy; the "room code" is the older name for the same Steam lobby. His follow-up (4 Dec: which mod
  file sets the app id) was left for the owner. A licensing decision, not a bug: the mod uses Crimson Desert's own
  app id on purpose.
- **Crusader's inventory report (3-4 Dec).** "Player 2 is unable to use his inventory or pick items up" on a new
  co-op game. cs166: at the story's very start the inventory opens on NEITHER game (the game's opening); cs166b
  (normal play): it opens on both. Told to Crusader. Open: whether the joined player's lock lifts when the HOST's
  opening unlocks it; his zips never arrived.
- **Also seen only on two PCs:** the other player's running "animation freeze" (late samples; `remote_interp_char=1`
  was built from a simulated-lag repro and is not confirmed by testers), small "desync hitches" (Jay), the second
  player's ground pickup playing no animation (cosmetic).

---

## 8. Features built but unproven, or not built

- **Voice chat (T47).** Built in the layer (net/coop_voice.cpp: Steam's voice API, XAudio2, distance falloff, push
  to talk; off by default; docs/research/t47-voice-chat.md). One PC: cs158a passed (the joined player played the
  host's test tone, 2185 frames, 0 late / bad). Real microphones on two PCs: never tested.
- **Partner audio (B20).** The friend's swings and footsteps are played (cs42a, cs47-cs48c). Voices (effort / hurt
  sounds) are unproven: a hook on the game's PlayEvent could not see them (cs98f-i). Needs a tester's ear.
- **3-4 players (B21).** Not built. docs/research/b21-three-four-players.md: the server side probably takes more
  users; the limit is the mod (about 4150 mentions of one "user 2" in 167 native files, a tunnel with no player
  index, a one-partner UI). A third login was never run; parts of the login are in the protection's VM.
- **Shared stash (B12 / T45).** Built on the host's own warehouse (PROGRESS, 10 Nov). Untested: no save has the
  warehouse unlocked (cs78a: 0 stacks, inconclusive).
- **Other PvP minigames (B13).** Only arm wrestling exists. The rest (bow / gun shot contests, boxing, spear,
  wrestling, cards) is a design note, docs/research/b13-other-minigames.md; the owner's choice was never given.
- **Anti-grief on a protected person (B19).** On 3850 the protection is set and blows are tallied, but a dropped
  blow on a protected NPC was never seen (cs169b/c: the swings only hit patrons). Tester item.
- **Shared knowledge (B04).** `knowledge_grant=1` passes by a test switch (cs154a); a real learn was never seen.
- **Shops after the joined player fast-travels into a town the host already runs** (3732 analysis,
  docs/research/shop-twin-again.md): its shop twins are lost; `shop_twin_again` is default 0, round 2 unbuilt.
  State on 3850: (not found).
- **Untested for want of a save or a second PC:** other mounts and vehicles (B05), carried animals on the other
  screen, a host with several Steam accounts' save folders, the friend's Wait moving the host's clock (T35, a
  static read only). See the [~] items in ROADMAP.md.

---

## 9. Other open items

From the last entries of PROGRESS.md:
- The final build: 7534cee8 (with the allocator guard) was never posted and its pass pp85 was cut off. The plan of
  10 Dec is a fresh package and a full 32-step pass (pp86) with no build in between. Check PROGRESS.md / CHANGELOG
  for whether that pass finished.
- Standing on a raised floor (a market stall), the joined player's own position reads near the origin; the layer's
  distance users (guest_hits, loot_twin, enemy_relay) would be wrong there (cs163b/c). Edge case, not fixed.
- The host's camera view matrix reads ~20.6 km off in the New Co-op Save prologue; the friend's name tag is hidden
  meanwhile (layer 76a0fda). Cause unknown. In the prologue the two players' clocks also differ (cosmetic).
- Scene Req handlers with an unchecked stage manager (found with a host crash on 3663): 2808, 2678 and 3141 are
  guarded; a crafted 2808 at the host's load would make the guard testable (ROADMAP, last item).
- Five source places still on 2976 layouts are inert on 3850 by verdict (ROADMAP M03); do not switch them on.

"Waiting on the user" (top of PROGRESS.md), still open when development ended:
- Which other minigames to make PvP (B13): never answered.
- A reply to PapiHongo in #general (nobody to test with): drafted, not sent. A few DMs were left unopened.
- Hands-on asks never done: one fishing cast as the joined player with the frame probe on; a hunting contest with
  the joined player shooting an animal (its own kill scoring cannot be scripted); a real "Knowledge Acquired".

---

## 10. Diagnostics already in the build that a successor can switch on

Native keys belong to `[session2]` of cdmp.ini. Co-op+ rewrites that file at each launch, so pass them through
coopplus.ini: `[dev] native_extra=key=value,key=value` (written first, so it overrides the defaults).
`[dev] native_record=1` records every packet (cdmp_packets_<date> in bin64; research runs only).

| Problem | Switch or log line |
|---|---|
| 1.1 allocator | always on; WRN "the allocator met N broken free list(s)"; "broken free lists N" in the guest summary |
| 1.2 mesh lists | `mesh_list_check=1` (default); "mesh update job met N empty entries", "mesh_list_check set N bad entries", "the mesh list's grow met N bad entries" |
| 1.3 released request | always on; "N released request(s) skipped at exe+0x169FA80" |
| a joined-player crash | `guest_crash_dump=1` (written by the layer): cdmp_crash.guest_*.dmp in bin64 (no heap in it) |
| 2.1 stall | always on: "has not taken our buffers", "stall sample"; `freeze_watchdog=1`; TEST ONLY `dev_server_stall_ms` / `_op` / `_nth` |
| 2.2 U-e | "quarantined slots N" in the host's User2Stages summary; "[CONTROL ABORT]"; `user2_npc_control`, `npc_activation` |
| 3 gimmicks | `frame_probe=1` (who runs frame events, summons, each 2481's error); `gimmick_handoff=0/probe/1`, `gimmick_use`, `trigger_share`; `gimmick_event_dedup=probe`, `docked_gimmicks=probe`; `ondemand_owner=0/probe/1`; the layer's dev script "gimmicks [radius] [x y z]" lists objects and controllers |
| doors | `scene_level_share=0/probe/1`, `door_trace` |
| 4.1 dye | always on: "Session2 dye share: ..." in the host's cdmp.log |
| 4.2 T-pose | GuestSeqRestore's "SUBSTITUTED (idle wait)" lines; `twin_extra=<resource hash>`, `twin_watch` |
| 4.3 / 5.1 focus | `shop_probe=1` (on for the host): "[branch why]", "[focus]", "[2671]", "[own scene]" lines and a one-time line naming the game's error codes; `user2_focus_slot=1` turns the per-player slot on |
| 5.2 story | `story_gate=hold`, `story_double_hide=0/1/2` (1 = probe), `user2_stages_quest`, `user2_stages_own_quest` |
| 6.3 story places | `level_state_share=0/probe/1`: "LevelStateShare ... COPIED to user 2"; layer `[dev] fall_guard_test=1` |
| 7 lag | TEST `sim_lag_delay_ms`, `sim_lag_jitter_ms`, `sim_lag_spike_ms`, `sim_lag_spike_per_mille` |
| 8 voice | layer `[dev] voice_test_tone=1`, `[dev] voice_mode`; the 30 s "sent N frames; from X: ..." report |
| 8 knowledge | `knowledge_grant_test` (TEST): "GRANTED" lines |
| tester zips | tools/triage-report.py (reads a Diagnose zip in memory; `--sunday` sorts lines by open question); tools/known-warnings.txt; docs/release/shared-world-playtest/sunday-test-list-draft.txt (ten things only two PCs can answer) |

---

<!-- from docs/handoff/50-test-harness.md -->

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

---

<!-- from docs/handoff/60-research-index.md -->

# 60. Research index: every document and tool, by topic

Where each finding is written down. Addresses in these documents are offsets in the game exe for the build the
document names: they move with every game update, so always read the build number with an address. "Current" means
it describes the shared-world design on game 1.0.0.3850 or is independent of the build; "historical" means it
describes the first, two-worlds design or an old build and is kept for the method.

## 1. Start here

| Read | Why |
|---|---|
| `HANDOFF.md` section 1 and "Open problems" | what the project is and what is unsolved |
| `docs/LESSONS.md` (1,360 lines) | every mistake made and the rule drawn from it: testing, posting, harness traps, game facts learned the hard way |
| `native-base/README.md`, `native-base/docs/OPCION-D-EMULADOR.md` (ByJunter, Spanish) | the idea of the native server: the host's game accepts the friend as a second real player |
| `native-base/docs/research/troc-sintesis.md` (ByJunter, Spanish) | the game's internal client / server messages ("Troc") in one document |
| `docs/research/reverse-engineering-3576.md` | this project's reference for the game's internals (from the full decompilation of 3576): classes, stages, sequencers, how to find things |
| `docs/design/native-join-and-saves.md`, `docs/design/coop-worlds.md` | joining from the title screen; where co-op progress is saved |
| `docs/research/native-coopplus-layer.md`, `native-port-plan.md` | how the Co-op+ layer was moved onto the native base |
| `docs/research/port-3850.md`, then `port-3840.md` | a small port and a large one, step by step |
| `docs/tests/RELEASE-CHECKLIST.md` | what is tested before a build goes out, and what each test does not prove |
| `docs/research/two-pc-cecco-arctic-1125.md` | a full two-PC tester session read from both players' logs: the best picture of what real play looks like |
| `docs/research/taming-refusal-3732.md` | the longest single investigation (343 lines): a model of how a server-side refusal was traced |
| `ROADMAP.md`, `CHANGELOG.md` | each task's history; each posted build |

## 2. By topic

### The game's client / server messages
| Document | Build | What it establishes | State |
|---|---|---|---|
| `native-base/docs/research/troc-sintesis.md`, `troc-dispatch.md`, `troc-rtti.md`, `troc-bdo-y-runtime.md` (ByJunter) | 2976 | how messages are named, numbered, dispatched and found by RTTI | current in method; numbers are per build |
| `docs/research/troc-messages-3549.csv`, `troc-opcodes-3460.txt` | 3549, 3460 | name -> number tables | historical numbers (1,068 of 1,176 changed on 3840); the mod resolves names at start, and `tools/native-port/troc63.py` makes the table for any exe |
| `docs/research/game-features-troc.md` | 3479 | the message table grouped by game system: a map of what the game can do | current as a map |
| `docs/research/protocol-notes.md`, `docs/protocol.md` | 3479 | the layer's own wire protocol between the two games | partly historical (two-worlds); the layer section of the handoff says what is still used |
| `native-base/docs/research/opcion-d-login.md` (ByJunter) | 2976 | a client's login script, message by message | current in shape |

### Porting to a new game build
| Document | What it establishes |
|---|---|
| `docs/research/port-3460.md`, `port-3479.md`, `port-3527.md`, `port-3549.md` | the first ports of the layer (two-worlds mod): methods for heads, vtables, globals, message numbers |
| `docs/post-patch-playbook.md` | the playbook written after those ports |
| `docs/research/native-port-plan.md`, `native-port-3549.json` | bringing ByJunter's 2976 code to 3549 without a 2976 exe; every address with its evidence |
| `docs/research/port-3576.md`, `port-3663.md`, `port-3732.md` | the routine ports; 3663 introduced the scan / judge / apply tools |
| `docs/research/port-gaps-3732.md` | audit: constants left at older builds, what each silently disables |
| `docs/research/port-3840.md` | the large port: section names scrambled, 1,068 message numbers changed, structure fields moved, the TLS block grew, the hand part done by four helpers |
| `docs/research/port-3850.md` | the small port, and what carried over from 3840 |
| `tools/native-port/README.md`, `tools/port/` | the tools |

### The native shared world: join, saves, NPCs far from the host
| Document | What it establishes |
|---|---|
| `native-base/docs/OPCION-D-EMULADOR.md`, `research/opcion-d-*.md`, `research/segunda-sesion.md` (ByJunter) | the design and diary of "option D": a second user session on the host's server |
| `native-base/docs/research/pendientes/p8-*.md` (ByJunter, 79 files) | "P8", the guest's thin client: scenes, schedules, fast travel, mounts, pause, the guest's crashes and their root causes |
| `native-base/docs/research/s25/*.md` (ByJunter, 38 files + data) | sessions 25 to 46: invisible players, user 2's own stage manager ("option U"), NPC loops and containment (S33 / S35), families, travellers, carts, doors (`scene_level_share`), the host's scenes on the guest's client (S44 / S45), shopkeepers (S46) |
| `docs/design/native-join-and-saves.md`, `docs/design/coop-worlds.md` | this project's join flow and co-op saves |
| `docs/research/server-stall-diagnostics.md` | reading the host's "server stall" log lines |
| `docs/research/shop-twin-again.md`, `armwrest-twin.md` | "ShopTwin": a twin of the host's scene that the joined player's game runs for itself (shops, the arm-wrestling table) |
| `docs/research/b21-three-four-players.md` | what 3-4 players would take: the native base names ONE joined player in about 4,150 places |

### Story, quests, cutscenes
| Document | What it establishes |
|---|---|
| `docs/research/shared-cutscenes.md` | the ready check: a story trigger waits for both players, then each game plays the scene |
| `docs/progression-sync.md`, `docs/research/progression.md` | quest and progression sharing (first design; the owner's later choice is in the handoff's decisions table) |
| `native-base/docs/research/s25/politica-misiones.md`, `s44-escenas-del-anfitrion.md`, `s45-escenas-ajenas.md` (ByJunter) | quest policy for the guest; another player's scenes on the local client |
| `upstream/cd-coop-3446/docs/JEFES-POR-QUE-NAO-FECHA.md` (upstream, Portuguese) | why a boss mission did not complete for the guest in the two-worlds mod |

### Loot, items, knowledge, trading
| Document | What it establishes |
|---|---|
| `docs/research/lootr-across-sessions.md` | per-player world items kept across sessions |
| `docs/research/t26-death-penalty.md` | the optional silver penalty |
| `native-base/docs/research/pieza4-botin-reaccion.md`, `pendiente-recompensas-progreso.md` (ByJunter) | loot and rewards with attribution |

### Combat, bosses, revive, crime
| Document | What it establishes |
|---|---|
| `docs/research/boss-audit.md` | twelve boss mechanics that assume one player, revised for the shared world; none tested with two |
| `native-base/docs/research/combate-coop.md`, `pieza4-*.md`, `pendiente-jefes.md`, `pendiente-aggro-y-respuesta-golpes.md` (ByJunter) | the combat messages; damage on the host's server; aggro |
| `native-base/docs/research/s25/finisher-sigilo.md`, `gancho-cuerda.md` (ByJunter) | why the guest's finishers and the rope hook did not work |

### Mounts
| Document | What it establishes |
|---|---|
| `docs/research/taming-refusal-3732.md` | why the host's server refuses the last step of the joined player's taming; "BUG 2" (talks during a host talk) |
| `native-base/docs/research/caballo-coop.md`, `pendientes/p8-impl-monturas.md`, `s25/montura-regresion.md`, `s40-carros.md`, `INFORME-CABALLO-CRASH.md` (ByJunter) | calling, mounting, riding; carts; the horse-copy crash |

### Minigames and challenges
| Document | What it establishes |
|---|---|
| `docs/research/armwrest-twin.md` | the joined player's own arm wrestling at the inn table |
| `docs/research/b13-pvp-armwrestling.md`, `b13-other-minigames.md` | arm wrestling against each other (built); the other contests (designs only) |

### World state: doors, objects, weather, time
| Document | What it establishes |
|---|---|
| `docs/research/t23-doors.md` | doors in the shared world |
| `docs/research/tree-chop-mining-controls.md` | how tree felling and mining are played (web research, for test scripts) |
| `docs/world-state-rules.md` | what a session changes in each world (two-worlds design) |
| `native-base/docs/research/hora-del-dia.md`, `s25/hora-clima-verificacion.md`, `s25/gimmicks-dueno.md`, `s43-puertas-y-r42.md`, `interacciones-mundo.md` (ByJunter) | time and weather; who controls gimmicks; doors; world interactions |

### Saves
| Document | What it establishes |
|---|---|
| `docs/research/save-format.md` | the save container, for TEST saves only |
| `native-base/docs/research/vision-a3-guardado-mundo.md`, `s25/s35-fase-e-guardado.md` (ByJunter) | saving the world and its players on the host |

### Networking, voice, latency
| Document | What it establishes |
|---|---|
| `docs/direct-play.md` | joining without Steam (Radmin VPN / LAN) |
| `docs/research/latency.md` | drawing the other player ~25 ms after the network |
| `docs/research/t47-voice-chat.md` | the voice chat plan (it was then built; see ROADMAP T47) |
| `native-base/docs/research/steam-transporte.md` (ByJunter) | Steam transport: research and design |
| `docs/research/online-integrity.md` | anti-cheat and terms: the game has none; the launch guard |

### Testing and playtests
| Document | What it establishes |
|---|---|
| `docs/tests/RELEASE-CHECKLIST.md` | the checklist (current) |
| `docs/research/two-pc-cecco-arctic-1125.md`, `docs/tests/playtest-2026-11-05.md` | two-PC sessions read from the logs |
| `docs/tests/M0.md`, `M1.md`, `M2-M3.md`, `PLAYTEST-1.md`, `docs/test-checklist-2026-11-09.md`, `docs/tests/stress-report.md` | early test plans and the network stress report (historical) |
| `native-base/docs/PRUEBA-DOS-PC.md`, `research/dos-instancias.md` (ByJunter) | two PCs; two copies of the game on one PC |

### Release material and design decisions
| Document | What it is |
|---|---|
| `kit/coopplus/README-shared-world.txt` | the player's manual |
| `docs/release/nexus-page.md`, `FEATURES.md`, `discord-*.txt`, `shared-world-playtest/download-*.txt` | the Nexus page draft, the feature list, every Discord post |
| `docs/compatibility.md`, `docs/mod-permissions.md`, `docs/comfort-pack.md` | other mods; permissions; the planned Comfort Pack (never built into the shared world) |
| `docs/error-messages.md` | what players see when something fails |
| `NOTES/DECISIONS.md`, `NOTES/STATE.md`, `NOTES/LOG.md`, `BLOCKED.md`, `FINAL-REPORT.md`, `docs/architecture.md`, `docs/integration-plan.md`, `docs/COOP-FEATURES.md`, `docs/research/game-features-web.md` | the first week's notes and plans (historical) |

## 3. ByJunter's research library (`native-base/docs/`, about 800 files, Spanish)

All of this is ByJunter's work and the foundation of the shared world. Written for game build 2976: the reasoning
holds, the addresses and message numbers do not.

- `docs/` (7): `OPCION-D-EMULADOR.md` (the design), `ROADMAP.md`, `PLAN-PENDIENTES.md`, `PRUEBAS-COOP.md`,
  `PRUEBA-DOS-PC.md`, `INFORME-CABALLO-CRASH.md`, `ANALISIS-CrimsonDesertCoop.md` (another mod, analysed).
- `docs/research/` (70): the Troc message layer; option D stage by stage (`opcion-d-*.md`); combat (`pieza4-*`,
  `combate-coop`); enemies and their copies; the horse; time of day; the minimap; Steam transport; the "vision"
  series (`vision-a0` to `a7`: a persistent world for up to eight players).
- `docs/research/pendientes/` (79 + scripts): the P8 work, one document per system of the guest's client.
- `docs/research/s25/` (38 + data folders): the session diaries S25 to S46 with their captures and probes.
- `docs/research/ini/` (131): the ini files of each test session: which switches produced which result.
- `docs/research/ghidra/` (scripts and `data/known_names_repo.csv`): his Ghidra scripts and name list for 2976.
- `docs/research/data/` (29), `noche/`, `opcion-d-notas/`: captures and notes.

## 4. The upstream authors' documents (`upstream/cd-coop-3446/docs/`, Spanish and Portuguese)

The two-worlds mod's own documentation (ByJunter's, with nouzert1's reports from the 3446 port): `ROADMAP.md`,
`PRUEBAS-COOP.md`, the hang and crash reports (`DIAGNOSTICO-HANG.md`, `INFORME-CABALLO-CRASH.md`),
`JEFES-POR-QUE-NAO-FECHA.md`, `RELEVO-INIMIGOS-NUNCA-LIGOU.md`, and `research/` (66 files: enemy copies, loot for
the guest, the rope tree, the minimap, death, lag). Historical for the shared world; useful for anyone who wants
the lighter "each in their own world" design.

## 5. Tools

| Folder | What is in it |
|---|---|
| `tools/package-coopplus.ps1`, `tools/package-native.ps1` | make the player zips (normal, shared-world, mod-manager, symbols) |
| `tools/prepost.sh` | the release checklist: every step and its checks |
| `tools/harness/` | the two-copy test harness (launcher, key and pad input by process id, helpers, example tests) |
| `tools/triage-report.py`, `tools/known-warnings.txt`, `tools/wrn-kinds.sh` | read a tester's report zip; the warning kinds a healthy run prints |
| `tools/symaddr.py` | name an address inside our own DLLs from their .pdb |
| `tools/test-install-fake.ps1`, `test-install-upgrade.ps1`, `test-diagnose-redact.ps1` | installer and report-tool tests on a fake game folder |
| `tools/native-port/` | the port tools: `make_port<NN>.py`, `p<NN>.py` (scan / judge / apply / heads / inline), `fmap`, `troc63.py`, `structdiff`, `thunk73.py`, `pins`, `stubbytes`, `body73.py`, `tests<NN>.py`, `layer_table<NN>.py`, `kit<NN>.py`; README inside |
| `tools/port/` | the older layer port tools (`check_opcodes.py`, `pkbin.py`, `post_patch_check.ps1`) |
| `tools/ghidra/` | the scripts for a full decompilation (sliced analysis, RTTI fix, exports); README inside |
| `tools/gen/` | generated name tables (animals, events, missions) and `progress_chart.py` |
| `tools/save/`, `tools/lag/`, `tools/audio/` | test-save helpers; lag and UI test scripts; audio measurement |
| `tools/sync-native-base.sh`, `tools/sync_upstream.sh` | copy the native working tree into `native-base/`; refresh upstream |
| `upstream/cd-coop-3446/scripts/` | `build.ps1`, `verify-port.ps1` (offline check of recorded code heads against an exe), `e2e-loopback.ps1` |
| `native-base/scripts/` | `build.ps1` (build + unit tests), `launch-2inst.ps1` (two copies on one PC, ByJunter's) |

## 6. Reference data

| File | What it holds |
|---|---|
| `docs/research/troc-messages-3549.csv` | every message of build 3549: name, number, direction |
| `docs/research/troc-opcodes-3460.txt` | the same for 3460 |
| `docs/research/native-port-3549.json` | every address of the first native port with the evidence for it |
| `native-base/docs/research/ghidra/scripts/data/known_names_repo.csv` | ByJunter's function-name list for 2976 |
| `native-base/tests/fixture_2976.h`, `tests/opmap_2976.h` | the unit tests' fixtures and the message-number map between 2976 and the current build |
| `upstream/cd-coop-3446/src/mod/game/offsets_<build>.h` | the layer's addresses, one file per game build (kept for every build ported) |

## 7. Not in the repository

The full decompilation of the game (Ghidra, build 3576) and the developer's topic notes written from it are private
and are not published: they are derived from the game's code. `tools/ghidra/` has the scripts to make your own
(Ghidra 12.2, JDK 25, 24 GB heap; analyse in 4 MB slices so the change set fits in memory; rename the exe's data
sections with `RttiFix.java` so the RTTI analyzer finds the classes; export an index of functions, calls, strings
and classes, then every function as C in shards). The findings that matter were carried into the public documents
above and into the comments of the code that uses them.
