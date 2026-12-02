# B21: 3-4 players, a first sizing (2026-12-02)

ROADMAP B21 / T48: "3-4 player co-op, only if two-player play stays stable" and "only if the architecture allows it
without destabilizing 2-player play". This note sizes the work from the code as it is; no game run.

## What the code assumes today

- The native base (ByJunter's NativeServer + ours) is written around ONE joined player, "user 2": 4147 mentions of
  user 2 in 167 files of `upstream/cdmp-native/src/mod/session2` alone (4371 in the whole native tree). Each fix of the
  shared world (the hide mirror, the story doubles, the AI hand-over, Lootr, the shop twins, U-1 / U-e townsfolk, the
  focus slot, the level-state share, the guest save, the stall watch, ...) names the joined player by that one key
  (0xA0100066) and keeps one state per feature for it.
- The tunnel between the two games (control states 1-18) has no player index: every message means "the other one".
- The Co-op+ layer has 1824 mentions of the partner / friend / guest in 129 files: one partner frame, one name tag,
  one revive target, one challenge opponent, one trade partner, one scoreboard row.
- The only place already sized for more is `session2/damage_range.cpp` (kMaxPlayers = 4).
- The harness runs two copies on one PC; a third copy would need a third test install and a third window driver.

## What 3-4 players would take

1. The game's server side: whether it accepts a third and fourth login at all (UserLogin, the field / user tables,
   the per-user actor keys 0xA01000xx). Unknown: a decomp read first. If it does not, B21 ends there.
2. Every user-2 feature turned into a per-joined-player table (key -> state), with the tunnel carrying the player's
   index. About 170 native files and 130 layer files to touch; each of them was proven with two players only.
3. The test kit: a third (and fourth) copy, or a second PC for the testers.

## Recommendation

Not before the shared-world release: (2) is a rewrite of the parts the two-player checklist now guards, which is
exactly the "destabilizing 2-player play" the task rules out. After the release: step (1) as a decomp read (cheap,
decides whether B21 is possible at all), then the owner's call on (2).
