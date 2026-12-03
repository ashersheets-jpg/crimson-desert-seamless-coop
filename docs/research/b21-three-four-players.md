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

## Step 1, answered from the native base's own server research (2026-12-03, a static read, no game run)

The question "does the game's server take a third login at all" is already answered by ByJunter's reads of the
server for the second session (written for 2976; the same structures were ported through 3732 / 3840 / 3850):

- `native-base/docs/research/segunda-sesion.md` (Summary 1-4): the in-process server is the MMO server. Creating a
  `ServerUserActor`, binding it to a session, answering "the actor's session", the sector interest area and `ToNear`
  work for N users; there is no global "my user" pointer. The ONLY single-session spot is the server's network loop
  (it always passes `ServerNet+0x18` to `OnRecvPacket`); the base already adds a session of its own (server.h P1/P2:
  a second `NwVirtualAsyncSession` and a tag that swaps the session argument). A user is created by the game's own
  `LoginUserToFieldServerReq` (the actor manager registers it and counts it, no cap seen), the character by
  `LoginCharacterToFieldServerReq` from a save slot on the host's disk (valid slots 0-3, 100-108, 200-207: room for
  more guests' saves).
- `native-base/docs/research/opcion-d-campo-compartido.md`: `ServerField` keeps a LIST of users (`+0x2A0` on 2976,
  `+0x2B0` on 3840 / 3850) and closes only when all have left; `AddActor` caps it at one user, and the base's H2
  (field_share.h) already passes that cap by putting user 2's entry in the list first. The same insert works for a
  third and fourth user; nothing else in the field limits the count.
- The base keeps old epochs' sessions alive after a rejoin (server.h kMaxGuestEpochs = 32), so the server already
  runs with more than two sessions alive; the character keys go on in order (0xA0100066, 0xA0100067 seen).

So step 1's answer is **probably yes on the server's side**: the two-player limit is in the mod, not the game.
Not proven: a third login never ran, and parts of the login run in Denuvo's VM (the user's key / registration,
`0x2A845E0` on 2976), which could hold a check nobody has read. A cheap proof, when the owner wants it: a test-only
switch that logs in a THIRD user on the host's server from a copy of the test save (no third game: like the E4
mirror, the server just gets the login) and reads whether its `MainUserDataStartAck` comes back with a new user key.

What stays as sized above: every user-2 feature as a per-player table, a tunnel per joined player (the host's game
holds one per friend), the layer's one-partner UI, and the test kit's third copy. That is step 2, the owner's call.

## Recommendation

Not before the shared-world release: (2) is a rewrite of the parts the two-player checklist now guards, which is
exactly the "destabilizing 2-player play" the task rules out. After the release: step (1) as a decomp read (cheap,
decides whether B21 is possible at all), then the owner's call on (2).
