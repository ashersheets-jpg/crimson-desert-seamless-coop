# Crimson Desert Seamless Co-op+

Play Crimson Desert (PC, Steam, base game) with friends in co-op that feels official: join through Steam, shared
story and world progress, loot for everyone, enemies and bosses that scale with the party, names over heads and
friends on the map, and an optional Comfort Pack of quality-of-life tweaks.

**Status (2026-12-11): alpha; development by the original author has ended.** The last build is the final
"shared world" build: one world for both players, joined from the title screen, for game build 1.0.0.3850. It was
tested with two copies of the game on one PC (the full release checklist) and by the Discord playtesters on two PCs.
After a game update the mod switches itself off until someone ports it to the new game version.

**Want to continue it, or use parts of it in your own co-op mod? Start with [`HANDOFF.md`](HANDOFF.md)**: what
works, what does not, how it is built and tested, how to port it to a new game version, and where every finding is.
The working branch is `phase-a/local-pc-setup` (`main` is old). What changed and when: `CHANGELOG.md`.

**Licence and credit.** GPL-3.0 (`LICENSE`). **Credit is required:** if you use anything this project added (code,
tools, research notes, documentation), you must credit **"Asher Sheets and his Discord playtester team"** where your
users will see it, and keep `NOTICE.md` with the source. The terms are in [`NOTICE.md`](NOTICE.md); the people this
project itself builds on (ByJunter, nouzert1, the libraries) are in [`CREDITS.md`](CREDITS.md).

## What is where
A shared-world build is three files, and their source is all here:
- **`native-base/`**: the native shared-world base (`cdmp.asi`). This is **ByJunter's Crimson Desert Multiplayer
  native server** (https://github.com/ByJunter/CrimsonDesertMultiplayer-NativeServer, GPL-3.0) with our changes on
  top: his commit and each of ours are in this repository's history under that folder. Its own `LICENSE`, `README.md`
  and research documents are his.
- **`upstream/cd-coop-3446/`**: the Co-op+ layer (`coopplus.asi`): the title menu, Steam invites, the overlay, loot
  rules, revive, the report tool's game side. It began as cdmp by ByJunter as ported by nouzert1 (see `CREDITS.md`).
- `kit/`, `tools/`: the installer, the report tool ("Diagnose Co-op+"), packaging and the release checklist
  (`docs/tests/RELEASE-CHECKLIST.md`).
- `PROGRESS.md`: the developer's running notes (long, unedited).
The sections below describe the older, non-shared-world package and are kept for reference.

## For players
Both players unzip the same shared-world zip, double-click `Install Co-op+.cmd` and start the game from Steam. The
Co-op menu stands in for the title screen: the host picks "Invite Friends" (the Steam overlay opens), the friend
accepts the invite (or Steam's friends list > "Join Game") and waits at its Co-op menu until the host starts. The
package's README.txt has the details and the limitations (`kit/coopplus/README-shared-world.txt` is its source).
The installer backs up your saves (`%LOCALAPPDATA%\Pearl Abyss\CD\save`).

## For developers (Windows, Visual Studio 2022 Build Tools)
- Mod + tools + unit tests: `upstream\cd-coop-3446\scripts\build.ps1`
- Offline checks against the installed game exe: `upstream\cd-coop-3446\scripts\verify-port.ps1 -Exe <...\CrimsonDesert.exe>`
- Two mod instances on one PC, no game: `upstream\cd-coop-3446\scripts\e2e-loopback.ps1`
- Player package: `tools\package-coopplus.ps1` -> `dist\CrimsonDesert-SeamlessCoop-<version>.zip`
- Our own pure layers (sim, protocol, config) and their tests: `cmake -S . -B build\msvc -G Ninja` (inside VsDevCmd)
- Changes to upstream code are kept as patches in `upstream/patches/` (see `upstream/README.md`).
- Test plans: `docs/tests/M0.md` (one PC), `docs/tests/M1.md` (two PCs). Project state: `NOTES/STATE.md`.
- Design: `docs/architecture.md`, `docs/integration-plan.md`, `docs/comfort-pack.md`, `docs/mod-permissions.md`.
