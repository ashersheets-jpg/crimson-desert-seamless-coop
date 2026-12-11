# Crimson Desert Seamless Co-op+ — Autonomous Roadmap

> **FINAL STATE (2026-12-11): development by the original author has ended.** This file is kept as it stood on the
> last day: each task's line carries its history and its last known state ([x] done, [~] partly done or waiting on a
> two-PC test, [ ] not started, [-] dropped, [!] blocked). A summary of every item, the open problems and how to
> carry on are in [`HANDOFF.md`](HANDOFF.md). The instructions below were written for the AI coding agent that did
> the work; they are kept because they explain how it was done. Credit is required if you use any of this work:
> "Asher Sheets and his Discord playtester team" ([`NOTICE.md`](NOTICE.md)).

You are continuing development of the mod "Crimson Desert Seamless Co-op+" (base game only, no DLC). Work through this file top to bottom without stopping to ask the user questions. The user will not be watching.

---

## 1. Operating rules (read first, follow always)

**The loop**
1. Open this file and `PROGRESS.md` (create it if missing). Pick the first task that is `[ ]` (not done, not blocked), in order.
2. Read the relevant existing code and docs. Write a 3-6 line plan for the task into `PROGRESS.md` under the task ID.
3. Implement it, following the project's existing code style, hook patterns and config conventions (e.g. `scaling.toml`, the F8 panel, the Diagnose report).
4. Test it. Use the in-game stand-in copy of the player on this PC wherever possible. Run any existing automated tests and the Diagnose report.
5. Run the **regression checklist** (section 2). Fix anything you broke before moving on.
6. Tick the task `[x]`, add a one-line entry to `CHANGELOG.md`, log what you did and learned in `PROGRESS.md`, and commit with the message `T##: <short title>`.
7. **Immediately start the next task.** Do not wait for confirmation and do not stop to summarize between tasks.

**When something goes wrong (do not give up early)**
- Find the root cause: read logs, add temporary logging, build a minimal repro, and check whether a recent change caused it.
- Try at least three genuinely different approaches before declaring a task blocked (different hook point, different data source, different sync strategy, a workaround, research of docs or modding resources online).
- If the ideal solution is impossible, ship the best degraded version that is safe and honest (clear in-game message, config toggle to disable it) and note the limitation in `PROGRESS.md`.
- If a task is still impossible after that, append it to `BLOCKED.md` with: what you tried, what failed, and what would unblock it. Mark it `[!]` here and **move on to the next task**.

**Human-only work**
- Anything that needs two real PCs or a real second player is tagged `[needs-2PC]`. Implement and self-test as far as you can with the stand-in, add precise steps to `docs/tests/PLAYTEST-1.md` (or the next PLAYTEST file), mark the task `[~]` (built, awaiting human test), and move on. Never stall waiting for it.

**Hard safety rules**
- Never modify, move or delete the user's real save files except through the existing backup-first mechanism. Back up before every test run that touches saves.
- Never break the single-player game: Vanilla on/off switch and auto-disable after game updates must keep working.
- Do not copy, bundle or redistribute game files or assets. Do not bundle other authors' mods without written permission; list them as requirements with credit instead.
- Do not touch any online, ranked or account-related game features. Keep co-op strictly separate from them.
- Never add telemetry or send user data anywhere.
- Do not rebuild anything listed in section 3. Extend it only when a task says so.

**Definition of done for every task**
- Works in-game on this PC (or is marked `[~]` with test steps).
- Has a config toggle if it changes gameplay rules.
- User-facing text is in the game's own style and says what to do next on failure.
- Regression checklist passes. `CHANGELOG.md` and `PROGRESS.md` updated. Committed.

**Finishing**
When every task is `[x]`, `[~]` or `[!]`, write `FINAL-REPORT.md`: what's done, what needs a human test, what's blocked and why. Then stop.

**Status key:** `[ ]` todo · `[x]` done · `[~]` built, needs human 2-PC test · `[!]` blocked (see BLOCKED.md)

---

## 2. Regression checklist (run after every task)

- Invite, join, leave, rejoin work (Steam and room code).
- Partner character appears, moves, fights, rides, glides, climbs; gear changes show.
- Nameplate shows and fades; hidden behind map and menus.
- Shared enemies: both players can hit and kill them; party scaling applies; guest's own enemies hidden within 150 m and restored after.
- Death and revive flow (Q and U) still works.
- One challenge (duel or arm wrestling) starts, finishes and cleans up.
- Time of day and weather follow the host.
- Controller prompts still work.
- Leaving a session returns the player to a clean single-player state.
- Vanilla off switch disables everything.

---

## 3. Already built — do NOT rebuild

Steam join/invite/leave and room code, friends-only vs invite-only, join/leave notices, partner character with full movement and gear sync, nameplates, partner horse and flying mount sync, shared enemy visibility and combat, party scaling (`scaling.toml`), no friendly fire outside duels, per-player chests and world items, shared waypoints, ping (Ctrl+F3), go-to-friend (Ctrl+F4), time and weather sync, cutscene watching notice and skip-vote, custom death screen with Q/U revive, boss-death waiting rules, duel, arm wrestling, rock-paper-scissors, hunting contest, party journal, game-styled UI, controller support, save backups, auto-disable after game updates, one-click install/uninstall, Vanilla switch, Diagnose.

---

## 4. Tasks

### P0 — Integrity and release blockers

- [x] **T01 — Two-PC playtest pack.** Review every `[needs-2PC]` item (Steam joining, loot for guest, shared-set enemies, boss cutscenes for guest, boss final-blow rule, boss death waiting rules). Make `docs/tests/PLAYTEST-1.md` a complete step-by-step checklist with expected results and a place to record results. *Done when:* every 2-PC item has numbered steps and pass/fail boxes.
- [x] **T02 — Anti-cheat and terms check.** Research whether the game or its launcher uses anti-cheat or online services that a modded launch could trip. Add a launch guard so co-op never runs alongside any online-integrity feature, and document findings and the safe install path in the README. *Done when:* a findings note exists and the guard is tested.
- [x] **T03 — Version handshake.** On join, exchange game version and mod version. Refuse mismatches with a message naming both versions and what to update. *Done when:* a simulated mismatch is refused cleanly with no partial state.
- [x] **T04 — Reconnect and rejoin.** If either side crashes, alt-tabs out for a long time, or loses connection, the player can rejoin (Steam or room code) and be restored with no duplicate characters, duplicate enemies, or stuck UI. *Done when:* kill-and-rejoin works 5 times in a row.
- [-] **T05 — Drop-in mid-event.** Joining during combat, a boss fight, a cutscene, a loading screen or a menu catches the guest up with no stuck state. *Done when:* each of those five situations is tested. (DROPPED with B08, the owner 2026-11-07: joining is from the main menu only.)
- [x] **T06 — Desync detection and resync.** Periodically compare key state (positions, enemy set, health, time/weather). Auto-resync on drift and add a manual "resync me" action. *Done when:* an intentionally induced desync is detected and repaired.
- [x] **T07 — Host leaves or session ends.** When the host quits or ends the session, the guest returns cleanly to their own world: partner entities removed, hidden enemies restored, UI cleared. *Done when:* both exit paths (host quit, guest leave) leave no leftovers.
- [x] **T08 — Guest-return state integrity.** After a session, verify the guest's own save and world carry no leaked co-op state (scaling, hidden enemies, loot flags, cutscene flags, time and weather). Build an automated before/after state diff. *Done when:* the diff is clean after three different session types.
- [x] **T09 — Menus and pause.** Opening the map, inventory or pause menu must not freeze, desync or soft-lock the partner's world. Define and implement the pause behavior. *Done when:* every menu type is tested while a partner is fighting.
  DONE 2026-11-23 (cs104b on 0f519102): map, inventory and the game menu on each game in turn while the other stood
  among the attacking bandits: during the host's menus the joined player's world ran (regen, then hits 159 -> 148),
  during the joined player's menus the host took hits (214 -> 170); every pause request blocked with the game clock at
  full speed ("+5006 ms in 5015 ms"); shots h1 (the host's map) and g4 (the joined player's inventory, world behind).
  (2026-11-23 cs104: the joined player's map / inventory / game menu: the world kept running (the host's hp fell
  181 -> 56), its pauses blocked; the host's menus: both pause requests blocked, the server ran (the joined player's
  regen went on). The host's window in the background does NOT stall it (csbg: covered, unfocused, minimised: no
  hitch).)
- [x] **T09b — The host freezes ~15 s when the friend loads in or teleports** (2026-11-23). DONE: the fix is in
  ee4cf8e5, which passed all 28 checklist steps (pp48 / pp48d / pp48e / pp48f) and was posted 2026-11-23 16:42. Three ~5.0 s main-loop
  gaps in a row on the HOST (UiPause hitch lines) at the joined player's join and after its teleports (most checklist
  logs; cs104 06:02:09-29 after its tp into the camp). The server runs in the host's game, so both worlds stop: a
  friend's fast travel or respawn would freeze the host. *Done when:* a teleport of the joined player leaves no host
  hitch over 1 s. 2026-11-23 07:33 ROOT CAUSE (csfz, FreezeWatch): merchant_unhide's per-tick hook read game memory
  with safe_read, whose VirtualQuery waited on the address-space lock while the loader mapped the joined player's
  area. Fixed (fast_read in game-thread hooks): csfz2 on 0f519102 had no host hitch > 0.5 s and no freeze episode
  > 300 ms through the join and two teleports. To close after the checklist on it.
- [~] **T10 — Shared-kill loot and XP for the guest.** The guest receives drops and XP for kills they contribute to, with no duplicates and none missing. Make loot rules configurable (shared, per-player, first come). *Done when:* verified with the stand-in; `[needs-2PC]` for the real guest.
- [x] **T11 — Network stress and performance.** Test with simulated latency, jitter and packet loss, and with 33+ entities. Measure bandwidth and FPS cost, set entity and bandwidth budgets, and degrade gracefully (lower update rate before dropping features). Record results. *Done when:* a documented stress report exists and no crash occurs under bad networks.
- [x] **M01 — Constants the ports left at older builds (the 3732 port audit, 2026-11-21).** A read-only audit of the native code found ten groups of game addresses still at 2976's or 3576's values (docs/research/port-gaps-3732.md: the table, the log evidence, the plan). (1) guest_save_logic.h's seven caller returns (every LoadSlot / save / flush caller read "OTHER"): fix written (scratchpad port_gap_rets.py, = kCallSites + 5 tied by static_asserts), next batch. (2) Two crash risks on a later build or with an option on (game_errors' one-byte check; guest_sched_route without its teardown guard): to fail closed. (3) Checked after: U-b's timer returns and user2_shops' protected range are already 3732's (pins73.py; the same range), User2Stages D/S/F/H only count and log. (4) mount_seat's vf178 judge is real (seats rely on the veto while it is unproven): confirmed on the 3732 exe, the actor's judge is exe+0x5DF500 and the "+0x94 alone" one exe+0x9BEEB0; the fix (vf178_fix.py) is in the next batch. (5) The rest are off or diagnostic. (6) A second audit of the Co-op+ layer: nothing it runs in native mode is stale; dormant two-worlds puppet constants, a stamina stat id that hides the partner frame's stamina bar (minor), two log labels. *Done when:* (1), (2) and (4) are in a build that passed the checklist. DONE 2026-11-22: all three are in 677c87bb (native 7dcfc33, with 72ebb0d), which passed the checklist (pp44 and its re-runs) and was posted at 15:52. The stamina stat id is followed under B-stamina in the next batch (cs94 reads 3732's).
- [~] **M02 — A long ACTIVE session (cs168, 2026-12-04).** 50 minutes of both players travelling together between five places on ce1c540d: both alive, saves safe, 0 lost, ~41 fps, memory flat; but (1) one StoryDouble setter fault (the kind-7 path one link past 3413f0a's check), (2) the joined player's schedule-file loads hit the per-SESSION cap of 1024 after ~33 min, so from then its NPCs at new places got no schedule (testers peaked at 193), and (3) U-e's run-wide "CONTROL ABORT": a real S31 respawn loop in 4 slots of the joined player's own quest stage (chapter 5's imp banquet, a new NPC every ~3 s once given to it), after which no NPC at all went to the joined player for the rest of the run (no tester log has it). (1) and (2) fixed in native 686eaba (kind-7 links + hide a pass later; a rolling cap, 1024 in any 10 min); (3): a per-slot quarantine (the looping slot's births stay with the host, the run-wide stop stays the backstop), reviewed, not built yet. *Done when:* all three are in a build that passed the checklist and a second cs168 on it is clean of (1) and (2) and, if the loop comes again, shows the quarantine instead of the run-wide stop.
- [x] **M03 — Unit tests back to green; five stale parsers they exposed (2026-12-04).** All 95 native unit tests pass again (the 14 that had failed since the ports carried 2976 fixtures: brought to 3850's layouts with tests/fixture_2976.h and the code's named constants; one was a real src slip, guest_lifecycle's log naming MoveFieldAck 2653 / 2174 and MoveFieldCompleteReq 2471 instead of 2524 / 2156: now formatted from the constants). The refresh found five src places still at 2976's layouts, each to be shown dormant / diagnostic or ported: (1) ride_filter_logic.h:52-57 parses the 725-byte StartActionAck (3460+: 729) so it never matches on 3850 (mount_sync.cpp:1501 says it keeps the 2976 one; riding passes the checklist through mount_sync); (2) scene_diag_logic.h:238 kStartActionSize 725 / flag 0x2D3 (3460+: 729 / 0x2D8), diagnostic; (3) guest_seq_foreign_logic.h:77 kPrefix 91 (every other parser 92), behind its LayoutUnverified guard; (4) owner_fanout_writers.h holds 2976 code addresses and refuses to install on other code: the probe does nothing on 3850; (5) user2_road_logic.h:1384 req_position_offset reads +4 / +0x8E, the actor's LOCAL position on 3460+ (= world only without a parent), unverified. *Done when:* each of the five has a verdict in this note and any live one is fixed in a build that passed the checklist.
  **Verdicts (2026-12-04, static, no build needed: none of the five acts on 3850):** (1) ride_filter is ON in the
  shipped mode text (native_mode_text.h:254) but inert: host_recv returns at `size != kHeader + kAckSize` and the
  guest's filter_packet at the same check, before any read or rewrite, so every 729-byte ack passes untouched;
  pp84-mounts' RideFilter summaries read "StartActionAcks 0" on both games for the whole run. mount_sync reads the
  3663 layout itself and carries riding. Fails closed. (2) scene_diag: read-only diagnostics, s1_scene_diag /
  guest_scene_diag default off and set by nothing we ship. Dormant. (3) guest_seq_foreign: default "0" (pp84's
  config line: '0' / 0 / 0 / '0'), the layer never sets it, and its install refuses any exe that is not 2976's
  (PE timestamp, then each hook's code bytes and 40-byte signatures, guest_seq_foreign.cpp:636-718). Fails closed.
  (4) owner_fanout: default "0", and owner_fanout_install checks ToTarget::vf1's 95 bytes and the vtable against
  2976's and logs REFUSED otherwise; level_state_share (on) names the table only in a comment. Fails closed.
  (5) user2_road's Req position only feeds the "moved" column of the road summary (`r.moved >= 1`,
  user2_stages.cpp:5275 / 5282): a log count, no control. With a parent (a cart's passengers) it is the local
  position, so that column may undercount them; read it that way. Diagnostic. Nothing to port; if any of the five is
  ever switched on for 3850, port its layout first (each is listed here).

### P1 — Core experience

- [x] **T12 — NPC and wildlife consistency.** The same NPCs and animals appear in both players' views within range (or clear, deliberate rules exist). Required for fair hunting contests and for not shooting an animal only one player sees. *Done when:* hunting contest kill counting is verified.
- [~] **T13 — Boss mechanics audit.** List every boss mechanic that assumes one player: grabs, finishers, phase triggers, arena locks, targeting. Make each work with two players, or define a safe fallback. Keep the host-lands-final-blow rule. *Done when:* an audit table exists and the first five bosses encountered are verified; `[needs-2PC]`.
- [x] **T14 — Partner party frame.** An always-visible, game-styled partner health and stamina element, with a low-health alert. *Done when:* visible on keyboard and controller, with no overlap with game HUD.
- [~] **T15 — Teammate revive.** When downed, a bleed-out timer starts and the partner can revive by interacting. Show revive progress and credit. Keep the existing Q/U revives as fallback. *Done when:* revive works in a normal fight and a boss fight; `[needs-2PC]`.
- [~] **T16 — Crime, guards and bounty.** Define and implement how guards and NPCs react to the guest's crimes in the host's world, including shared vs per-player bounty (config). The host must never be punished for something only the guest did unless configured. *Done when:* tested with theft and assault.
  (2026-12-03 cs165, the shared world: the joined player's 16 vandalisms (type 1) and a fisherman's murder (types
  5 / 6, AntiGrief "the host would be punished too: left to the game's own test") made ONLY the joined player wanted
  ("Activity: we are wanted now (message 2999)" on its game at 19:04:09); the host's game booked nothing against the
  host (no wanted line, no crime banner in its shots). The checklist's crime step: the joined player's hits on
  bandits are no crime. Bounty is the game's own, per player. Left: theft (taking an owned item), which no script
  can do yet: a tester's.)
- [~] **T17 — Anti-grief protections.** The guest cannot kill essential or quest-critical NPCs, destroy host quest items, or consume story-critical objects. Configurable. *Done when:* each protection is tested.
- [x] **T18 — Trading and gifting.** Players can send items to each other with a confirmation step. No duplication exploits, a transaction log, and works on controller. *Done when:* duplication attempts (disconnect mid-trade, spam) fail safely. (Delivered as B11 in the shared world: give and trade through the game's own item move, confirm step, pad and keyboard, both directions on 3663 (cs21a / cs34a / cs35b); see B11.)
- [~] **T19 — Party travel and summon.** Add party fast-travel (both players go, with consent), "summon to me" (with consent and cooldown), and an optional auto catch-up if the partner is too far. Never place players in invalid or underground spots. *Done when:* tested from several regions including cliffs and water. (2026-11-23, shared world, one PC: cs106 the host's Summon reached the guest and its go-to brought it from Fort Windridge, 4 km, to 1.0 m from the host; cs106c the host's jump to Hernand told the guest, whose follow landed it 1.0 m from the host on the ground. Left: cliffs, water, more regions.) (2026-11-24, layer 9a16282: every hop to the friend (Go to my friend, the join beside
  the host, respawn_at=partner) landed at the friend's position + 1 m on x, which beside a cliff's edge is open air and
  beside a rock face is inside the rock; it now lands on the friend's own recent path, the newest point 1 to 4 m from it
  and within 2 m up / down (net/landing_spot.h, unit-tested), else on the friend's spot. cs109: the path landing on
  land, then a hop to the host in the river by the Rodbel dock.) (2026-11-25, Borque's two-PC join on 527e283a: an
  endless loading screen. His host's server took no input for 30 s / 26 s / 153 s right after the friend came into its
  field 600 m away; the join's far travel had opened its loading screen and gave up for hops after 45 s without ending
  it. Next build: while the server is stalled (the native's stall watch; the host tells the friend) a far travel not
  started yet waits in the world with a note, one under way waits for the server with one request only; the host's
  stall lines name the last item and carry stack samples. cs127 forces such a stall on one PC (cs127b: the guest's
  travel waited 14 s in the world, then went and arrived beside the host; the samples showed the forced sleep under
  ServerRunThread's OnRecvPacket call and the game's autosave barrier parking the logic thread, Borque's pattern; a
  resend 8 s after the stall made a second reload trip, so a travel within 30 s of a stall sends one request only;
  cs127c: with one request the trip was undone, being asked while the friend's own move into the host's field was
  still completing, so the join's trip now waits for the host's word that that load is done). The checklist has a
  "stall" step now. The stall's root on his PC is unknown: asked for a session with his old
  version.dll / without his two other .asi.)
- [x] **T20 — World-state persistence rules.** Define and implement what happens to world state changed during co-op (cleared camps, killed bosses, gathered nodes, opened doors) for host and guest. Document the rules in the README. *Done when:* the rules are written and a test confirms host and guest outcomes.
- [x] **T21 — Fix: empty arm-wrestling table.** The pub table has no NPCs when the stand-in is connected from the start. Find and fix the cause. *Done when:* arm wrestling works regardless of connection timing. (The empty table was the two-worlds design's; in the shared world both games list the same 15 people there (cs33a) and the host's match works. Left, as B14: the joined player's own match. DONE 2026-11-22 with B14: cs103, both players' matches at the table, every path.)
- [~] **T22 — World event sync.** Sieges, faction events and other dynamic events that start in the host's world are visible and participatable for the guest. *Done when:* at least the most common event types are verified.
- [~] **T23 — Object interaction sync.** Doors, gates, levers, movable and thrown objects, and destructibles look consistent to both players. *Done when:* each is tested with both players nearby.
  (2026-11-21: in the shared world the objects are the host server's, one copy for both. Known bug from the native
  base's S43 (2976): a scene level the JOINED player's game loads first is never marked ready on the server (only the
  field owner's load does that, and the owner's later load is dropped), so its doors answer "not ready" to BOTH
  players until a fast travel. ByJunter's fix [session2] scene_level_share (host) is ported to 3732 but off and never
  run there; cs88a / cs88b (the Hernand tavern door, the joined player first; probe, then on) are queued.
  2026-11-22: cs88a REPRODUCED it on 3732 (the joined player's door requests: 13-15 Nak, 0 Ack); cs88b with
  scene_level_share=1 FIXED it (the levels "[ready for user 2]", the door's Req -> Ack, Nak 0). On by default for the
  host since 677c87bb. Left: a checklist door step; gates, levers, movable / thrown objects and destructibles.
  2026-11-23: the checklist's door step exists and passes (pp48d door 47/0). cs108: gimmick_event_dedup=probe on
  both games while the joined player swings around the bandit camp (the duplicated-tree lead): the probe never ran,
  "DockedGimmicks: unsupported game build (not 1.0.0.2976)": docked_gimmicks / gimmick_event_dedup were never ported
  past 2976 (about ten sites: the client's gimmick requests 0x8E59D0 / 0x8E5F60, the docking spawns, the server's
  gimmick event / update, the controller write), so no run since 3460 could see a doubled gimmick event. Next for
  destructibles: port it to 3732 (the fmap chain 2976 -> 3460 -> ... -> 3732), then the probe in the camp.
  2026-11-24: PORTED (native bd6164e; tools/native-port/port3732/gimmick73.py / gimmick73b.py found each point through
  its caller: the client's requests 0xA00E40 / 0xA01370, the docking spawns 0x2B734B0 / 0x2B741D0, the server's
  gimmick event / update 0x2DBEBA0 / 0x2DBE130, the error global 0x71D5CC4; the controller write was already 3732's).
  cs108b (gimmick_event_dedup=probe on both, the joined player's 40 swings in the bandit camp, 5 bandits killed): the
  module runs on 3732, and the joined player's game sent NO CreateProjectileFromGimmickEventReq at all (the host's
  server got none either): nothing there is doubled that way. cs108c adds docked_gimmicks=probe (the ported hooks).
  2026-12-03 (3850): THE ON-DEMAND TUG OF WAR, a likely cause of the duplicated tree / flickering objects: each
  player's game asked the server to unspawn the on-demand world objects (trees, windows, a fishing spot's summoner)
  the other's game had spawned and the server obeyed, then the first game spawned them again, every ~20 s (cs153q /
  cs153r: up to 16 rebuilds per object). Native ondemand_owner (host, on by default since adc8a61): the server keeps
  each object's spawner and skips another client's unspawn of it (cs153t: 0 rebuilds, 92 skipped, both games fine).
  Left: gates, levers, movable / thrown objects and destructibles seen by both, and the tug of war's step in the
  checklist. (The tug of war's checks are in every two-player step since 2026-12-03: pp81 all pass, up to 269
  removals skipped a step.) 2026-12-03 cs162b (the layer's dev "gimmicks" list): both games have THE SAME server
  objects with the same keys at the same places (Greymane Shrine 128 within 60 m, the Nas River bank 45; record
  type 7, in key pairs); cs163c: the joined player's 12 swings at the shrine's stall: the same 3 objects appeared on
  both games, none gone or moved, none apart (the stall's jugs / candle / statue are take / examine objects, not
  breakables); cs164 at Rodbel dock (a fight): the fight's drop (0xB0100AE0) on both games, same key and place; each
  game keeps its OWN copy of a pack horse's on-demand attachment (different keys, one per screen: no double).
  Breakables: the checklist's property crimes (type 1, "vandalism") from pp75-pp81 are 46 by the joined player and
  45 by the host on objects with NO server key (0x0) and only 2 on server objects (0xB..., owner 0x90100000): most
  breakables (fences, crates) are likely each game's own, so one player's break may not show for the other. One PC
  cannot point both cameras at one fence: the testers' question 5 in questions-next-batch.txt. Levers and gates:
  none found near the test spots yet. cs165 (the host killed the dock's bandits by cheat first, then the joined
  player swept 24 swings at the dock farm): 16 vandalism crimes on SERVER objects this time (record type 7, owner
  0x90100000: the fish-drying racks by the fishermen's shed), and NOT CONSISTENT: on the joined player's game 4 of
  them fell 1.4 m (543.1 -> 541.7; its shots: fish and planks on the ground), on the host's game the same keys stayed
  at 543.1 (its shot: the rack whole, fish hanging). A break / a knocked-over object is each game's own physics; the
  server keeps no broken state to share. Decided (small call, 2026-12-03): a cosmetic known issue for now (README /
  FEATURES); a fix = the server's crime type 1 on key K (the host's AntiGrief sees it) -> break K on the other game,
  which needs the client's break entry found (RE, after the release items). Same finding for movable / knocked
  objects (the 4 above moved on one game only). Left: gates / levers (likely the doors' server Req -> Ack path).
  cs165b / cs165c (packet recordings on both games, the objects' controllers listed): breakable SCENERY is shared
  both ways (a break sends BreakSceneObjectReq 3131 and the server gives the other client BreakSceneObjectAck 2707
  with the same scene id: the host's 5 -> the joined player's 5, the joined player's 1 -> the host's 1). What is not
  shared are the rack's pieces: type-7 objects whose controller is the HOST's user (0x90100000 on both games); the
  joined player's game knocks / removes them locally (its transform requests go nowhere: the server takes an
  object's requests from its controller only), the host's game keeps them. Fix design (not built; a server-thread
  control change, so a review first): an "object" rule in ai_handoff (the fight rule's way: [actor+0x90] = the
  hitter's user + the private 2660 to its client) for a type-7 object the other player's impulse hits, so its game's
  physics result is the one the server relays. Cosmetic; kept as a known issue.) (2026-12-04, cs165b's capture read
  again for the pieces that MOVED, 0xB010066C / 66E, not the crime keys: the joined player's game sends MoveActorReq
  2561 / RotateActorReq 2582 for such type-7 pieces whenever its own physics moves them, from the first second after
  their 2005 load (t 312.8-319: settling, y ~543.1, ~20 moves each) and again at each knock (t 336-337). So "the
  other player's impulse hits it" has no clean trigger: a hand-over on the first such request would take every piece
  near the joined player as it streams in, and the HOST's knocks on them would then be the ones refused (the same bug
  the other way). A real fix: control follows the last knocker both ways, which needs a server-side hook on a
  refused transform request from the host's own client too, plus a re-offer of the last refused request after the
  hand-over (the piece has often settled by the next tick). Risky for a cosmetic gain: stays a known issue until
  the release items are done; README / FEATURES already say "loose pieces the joined player knocks stay put for the
  host".)
- [x] **T24 — Communication.** Add in-session text chat and ping types (danger, loot, go here) with game-styled display. *Done when:* usable on keyboard and controller.
- [~] **T25 — Mount edge cases.** Mount summon, despawn, death, mount swapping, and flying-mount landing all stay in sync. Two players on one mount only if feasible. *Done when:* each case is tested. (2026-11-22 cs99: a horse killed under its rider cannot be scripted: the game ignores KillCheatReq on a player's mount (two minutes later both games still showed the joined player riding it). That case goes to the hands-on list: a real death by enemies or a fall.) (2026-11-24, Borque's two-PC session: the
  HOST held the joined player's own horse still on every frame (horse_diag's crude 2976 containment test for user 2's
  actors), so the host saw a frozen rider and horse at the mount spot while the rider moved on. Native 15ba2ed holds
  user 2's actors by the game's own layer rule; cs114c: 0 held frames through a 38 m ride, the host's view of the rider
  followed it on the horse. Taming: the server refused the joined player's last taming step and never ended the scene;
  native 52ef13e ends such a refused own scene for the joined player after 6 s (untested: taming cannot be scripted);
  why it is refused: errglobal73.py, next.) (2026-11-24 evening, docs/research/taming-refusal-3732.md: most likely
  the host's stage manager has ONE focus slot both players' scenes share, so the taming's last, flagged step is
  refused while another stage holds the focus; the fix, a per-player slot, is written (native c2ec8eb, off by
  default, not built), with a focus probe and the cs121 one-PC repro to run first.) (2026-11-25: the probe's runs
  (cs121a, pp57, pp58: 1212 checks, 0 fail) showed the slot written only in the stage processor's tick, the joined
  player's own shop in its own manager, and its taming / encounters in the host's. The fix ON by default from
  d871af4f (layer d871af4, native 96d6c65: user 2's own scenes known by their 2356 ids; its branch / chart-event
  requests about them, and their setter / tick / end, run with its own triple). pp59, the full checklist with it on:
  28 steps, 1211 pass (the 1 fail my own uncommitted docs); posted as 614591d0 (05:51). BUT cs125d (08:33) showed the
  slot NEVER ACTED: its thread test took the network thread, while the focus writes and the request handlers run on
  the server's logic thread (docs/research/taming-refusal-3732.md, "The slot ran on the wrong thread"). REDONE
  (native 81e3ed4, 25 Nov 09:10): B1 learns the logic thread and wraps user 2's branch of its own scene in the host's
  manager (B1 -> B2); the detours act on that thread. cs125e: learned (T5484), no harm in the shop flow (nothing there
  reaches the case). ON again in the next build. Left: the checklist on it, then a tester's taming.)
- [x] **T26 — Death penalty and respawn options.** Config options for penalty (none, partial loss, full) and respawn rules, applied consistently on both sides. *Done when:* every option is tested. (2026-11-22: the respawn option is done; the penalty options were blocked on the two-worlds design (no removal the server accepts). On the native shared world the game's own jail fine removes items on the host's server (RemoveItemToInventoryAck 2481): a lead to a server-side removal; design in docs/research/t26-death-penalty.md. 2026-11-22: route 2 built as research, off (native 6af91d5: the host's server takes a player's own "I got up myself" request and removes the host's share of its money with the game's own delete; layer: the revive prompt's Q / U send it); cs97 lists the money pouch to find the silver's key, cs97b the removal; then the setting.) (2026-11-22 cs97: the request reached the host's server for both players and the "Money" pouch was listed; it holds the camp money and contributions only. The coins are item key 1 (the arm-wrestling prize names item 1), in another inventory: the native now searches every inventory for the item (40f0c15). cs97b (item 1) is the removal test; the layer passes item 1 to the host only after it passes.) (2026-11-22 19:11 cs97b
PASSED: item 1 is 'Money_Copper', in the character's bag (inventory 1, slot 6); the joined player and then the host
each lost exactly 10 % (1145 of 11454), err 0, once per death; SAVES OK, the test world unchanged. The layer now passes
item 1 (kDeathPenaltyItem), so the Co-op tab shows the choice (Reviving); the death screen says the cost, "Everyone is
down" too. Left before [x]: cs97c on the build (the player's own setting path, no research switch), then the
checklist.) (2026-11-23 DONE: cs97c on 3a83292f through the player's own [coop] setting: both death screens showed
the cost, each player lost exactly 10 %; the checklist passed (pp46 + pp46b) and 7d0d63b2 was posted with the option.
The other shares (25 / 50 / 100) are the same path with another number, unit-tested in death_penalty_logic.)
- [~] **T27 — Nexus release package.** README (install, uninstall, requirements, controls, known issues), credits and permissions for all other authors' mods (list as requirements unless permission is on file), license, changelog, bug-report template, compatibility list, screenshot and GIF shot list, and verified manual and Vortex install. Nothing from game files bundled. *Done when:* a clean-machine install-and-uninstall walkthrough passes.
- [~] **T28 — Mod compatibility testing.** Identify the most-downloaded mods for the game, test alongside the co-op mod, and document conflicts. Detect known conflicts at launch and warn the user. *Done when:* a compatibility table exists. (The table by KIND of mod exists, docs/compatibility.md, and the launch notice works. Left: real mods. The owner's standing OK of 2026-11-17 covers downloading Nexus mods: the most-downloaded few, each installed into a test copy with Co-op+ for one two-copy run, between other test chains. 2026-11-22: the top 20 by
downloads read and classified for the shared world (docs/compatibility.md 2b); downloading needs a signed-in Nexus
account in the browser pane: asked.)
- [x] **T29 — Error messages.** Audit every failure state (join failed, session lost, version mismatch, network blocked, save backup failed) and make sure each shows a plain-language message with the next step. *Done when:* a list of all states and their messages exists.

### P2 — Polish

- [x] **T30 — Settings and hotkeys.** Expose all config options in the in-game F8 panel, make hotkeys rebindable, and warn about conflicts with game keybinds.
- [x] **T31 — First-run onboarding.** Short guided intro and a controls cheat sheet, shown once and reopenable.
- [x] **T32 — Connection quality indicator.** Ping and packet loss in the F8 panel with an optional small HUD display.
- [~] **T33 — Partner audio.** Footsteps, combat sounds and voice lines for the partner with proper distance falloff.
- [x] **T34 — Per-player colors.** Consistent color coding across map pins, compass markers, nameplates and pings, with a colorblind-safe option.
- [~] **T35 — Emotes and resting together.** Synced emotes and sitting or resting at campfires together.
  (2026-12-01, the owner: NO emotes. Left: resting / sitting together, which are each player's own actions in the
  shared world; to check once in a run: a bench or a campfire's Wait with both players.)
  (2026-12-02: Hernand's cooking pot (the guides: right of the meat vendor; LB = Focus on it, then Wait 3 / 6 / 12 h)
  is next to the checklist's butcher spot: cs157a looks for its Focus menu with the joined player's simulated pad
  (focussweep.py, in chain e); pass b then picks Wait and compares both games' clocks.)
  (2026-12-04: the pot's menu "Wait / Bonfire / Turn off" is drawn beside the pot and lights only with the camera's
  dot on it, which no script hit (cs157b-d). The open question is the clock: the joined player's Wait may move the
  host's world clock (SetFieldTimeReq 2704 / time warp 2662; clock_gate covers travel, not this). On the Sunday list
  (item 9) for the testers.)
- [~] **T36 — Combat feedback sync.** Status effects, stagger, knockback, damage numbers and kill feed visible for the partner's hits, plus per-player lock-on.
- [x] **T37 — Crash and log reporting.** Extend Diagnose into a one-click "copy report" bundle with personal info redacted.
- [x] **T38 — Post-patch playbook.** A doc and script to quickly find which hooks or offsets broke after a game update and verify the fixes.
- [x] **T39 — Story spoiler protection.** Optional setting so the guest isn't pushed ahead of or spoiled on the host's story.
- [x] **T40 — In-game difficulty controls.** Change party scaling multipliers from the F8 panel instead of only `scaling.toml`.

### P3 — Fun and stretch (only after everything above)

- [~] **T41 — More challenges.** Horse race, fishing contest, boss rush or arena, hide and seek, scavenger hunt.
  (2026-11-22, the shared-world re-check, all built and checked in the two-worlds version only: rock-paper-scissors
  next, cs100 (a real match, hands alternating by the harness's key order: guest invite, host accept + hand, guest two
  hands, host hand; the host should win 2 - 0 on both games). Race: the finish is the host's map waypoint (a map
  right-click to script, then both reach it: walk or tp). Hide and seek: its "the friend is hidden from us" reloads the
  two-worlds COPY without its minimap icon (puppet_minimap); in the shared world the friend is a real character, so
  the seeker likely still sees its marker and our name tag: to check, and to make the shared world hide those. Hunt:
  needs game animals at the start spot. Fishing: blocked for the joined player by the known fishing issue.)
  2026-11-23: rock-paper-scissors WORKS in the shared world (cs100: 2 - 0 on both games, the Victory banner).
  Race (cs101): dead in the shared world: it reads our waypoint from the layer's sniffer, which is off on the native
  base; fixed (the native base's cdmp_own_waypoint, polled by the layer; also sends our waypoint as the friend's pin),
  to re-run. Hide and seek (cs102): round 1 works on both games; the run ended in round 2 (test-kit fixes), to re-run.
  Correction (06:45): the native base already forwards every packet to the layer (coopplus_observe), and the kill
  feed, which reads the same kill notices as the hunt, logs kills in the shared world (pp46 farfight, loot); the
  hunt's check only needs wild animals at a start spot. The race WORKS now (cs101c: the native base's
  cdmp_own_waypoint, both games race to the same point and agree on the winner). Hide and seek WORKS (cs102b: a
  full three-round match on both games). Left: the hunting contest (wild animals at a start spot) and fishing.
  The usercopy start has geese on the ground 20-45 m off (cs18g, cs104b npcs lines): cs105 (written) scripts a hunt
  there with the dev step killgame, after the checklist.
  2026-11-23 evening (cs105-cs105h): the HUNTING CONTEST runs in the shared world: the invite / accept, the round,
  the host's kills ("we brought down Goose (+1)", the kill feed), the same result on both games, the contest banner on
  the joined player's screen. Found and fixed: the joined player's game knew no species for most of the host's
  animals (they come in batched load records), so its kills of them would not have counted (layer 16326c9,
  enemy_variant_any; its lists now name the geese). Not shown by a script: the joined player's own kill scoring (the
  server ignores its cheat kill; a sword cannot catch a fleeing goose): hands-on (a bow) or a tester. Left: fishing.
- [~] **T42 — Duel extras.** Wagers, selectable arenas, spectator camera, rematch.
- [~] **T43 — Cosmetics and recognition.** Titles, co-op bounties and a scoreboard.
- [x] **T44 — Group photo mode.** Posed shots with both characters. (Done through B16 (1), decided 2026-11-17: the
  game's own Photo Mode shows both characters in the shared world, and our partner frame, name tag and hold prompt are
  hidden while it is open (8a65cf2d, cs38l). Posing / emotes from the game's animations: after the release, B16 (2).)
- [~] **T45 — Shared stash.** (As B12: built on the host's own warehouse; untested until a save has the warehouse
  unlocked, asked.)
- [!] **T46 — Baby wyvern hatching.** Blocked until the game supports it; leave `[!]` unless that changes.
- [~] **T47 — Voice chat.** Steam voice integration (low priority, friends usually use Discord). (2026-12-02: the
  plan, docs/research/t47-voice-chat.md: Steam's own voice through the flat API the layer already loads, its own
  channel, XAudio2 playback with distance falloff, push to talk, off by default; after the shared-world release.)
  (2026-12-02 evening: the code is written (net/coop_voice.cpp, a "Voice chat (Steam)" row and a volume row under
  Co-op Settings -> Session, a PushToTalk key unbound by default, "talking" on the party frame), staged for chain h
  with cs158a, the one-PC test: the host's [dev] test tone must be played by the joined player. Then two PCs: testers.)
  (2026-12-03: cs158a PASSED (the joined player played the host's test tone: 2185 frames, 0 late / bad); in the
  posted adc8a614 with "tell us if you hear each other". Left: the testers' two-PC answer.)
- [ ] **T48 — 3-4 player support.** Only if the architecture allows it without destabilizing 2-player play. (As B21:
  sized 2026-12-02, docs/research/b21-three-four-players.md.)

---

## 5. The big update (picked by the user 2026-11-07, after the full decomp)

**Ship rule (user 2026-11-07):** nothing of this update ships until EVERY task below (except B08, dropped) is done and
works flawlessly to our knowledge. The guest must see and use every NPC the host does. B09 comes back in a safe form.

Order: the native shared world first, because it makes most of the world picks real instead of simulated (one world:
same NPCs, events, map, mounts, combat damage, bosses, join mid-event). Then the Co-op+ layer on top, then the
features that stay Co-op+'s own. Each task: decomp first (build/decomp: functions.tsv / classes.tsv / c/*.c), then
build, two-copy test, savecheck, notes, commit. Status key as above.

**Foundation**
- [~] **B01 — Native shared world.** (two copies: join from the title, restart into the shared world, co-op saves per friend, package; Steam and two PCs untested) ByJunter's NativeServer base (upstream/cdmp-native, ported to 3576) under Co-op+:
  native mode in Co-op+ (docs/research/native-coopplus-layer.md), both DLLs in the harness, joining starts both.
  Joining only from the main menu (user 2026-11-07), before a save loads. Open design item: where co-op progress
  is saved (the native host plays in a save sandbox and never writes the real folder; tie it to Co-op+'s co-op
  worlds, one save per friend).
  Shipping it distributes ByJunter's GPL code: ask the user before the release.
- [~] **B02 — Same NPCs and townsfolk** (native: one world; check towns, schedules, the playtest's missing NPCs). (2026-11-22: the same people by key in both games at Hernand (cs67a: 116-120 of 120 matched in time) and Fort Windridge (cs27e: 55/55, 59/60, 62/64); the far joined player's own townsfolk and shops on by default. Left: more towns, which the test saves' story gates limit. (2026-12-02: "the far joined player meeting the host at one shop in a run" is the checklist's shop step since 11-21: the friend's shop alone with the host 330-440 m away, then with the host beside the butcher; passed in every full pass since, pp78 on 3850 included.))
  (2026-11-09 evening: the far guest's own townsfolk and shops work (U-1 / U-e / user2_shops, tcB201 / 214 / 216).
  S33 / S35 per-NPC containment ported and WORKING (tcB228/229: no run-wide U-e abort), on by default.
  Far shops FIXED and on by default (2026-11-09 night, interaction_share: the game removed an NPC's shop
  interaction by key when one player's scene closed; tcB242 near-host shop, tcB243 / tcB245 shop with the host
  409 m away, tcB245 on plain release defaults). Open: a hand check in more towns; a far guest that then meets the
  host at the same shop in one run. 2026-11-16 cs27e: Fort Windridge, the same NPCs in both games by key (55/55, 59/60, 62/64 within 60 m;
  cs27d's gap was the dev script missing batched 2005s), and its soldiers fought and downed both players.)
  - [~] **B02a — The guest talks to NPCs on its own progress** (2026-11-08: greeting works, tcB88/89/91; npc_category).
  - [~] **B02b — Merchants for the guest (user 2026-11-08):** the guest opens a merchant, buys and sells with its own
    money and stock, and starts and finishes the merchants' quests on its own, without the host at that step.
    (2026-11-09: merchants shown in co-op for both (merchant_unhide login guard); the guest's own shop scene
    (shop_twin) -- the guest BOUGHT and SOLD on its own at the Hernand butcher (tcB166/167/170), on by default in the
    release ini. Shops with the host far away work, on by default (tcB243 / tcB245). Open: merchant quests (none
    available in the test saves yet).)
    Start from ByJunter's S46 shop work (docs/research/s25/s46-tenderos.md: own shop scenes for user 2, U2 routing,
    T1/T2, R0), never run in the game and written for 2976.
    (2026-11-09 evening: FAR FROM THE HOST TOO -- the far guest's town is populated (tcB214) and it opened its own
    shop at the grocer with the host 424 m away (tcB216: U-1 + shop_probe + user2_shops + T2 ported to 3576).)
    (2026-11-09 later: a second merchant works for the guest -- it bought at the Hernand grocer, tcB194. Far from the
    host: user2_stages + world_anchor PORTED to 3576 (arm check READY in tcB198); arming lowered to >= 4 cells for
    the 4-9 cell dead zone; tcB199 checks the guest's market with the host 430 m away.)
- [~] **B03 — World events and sieges** joinable by the guest. (2026-11-15/16: world events are stages; the
  Rodbel dock's "Reinforcements" starts in ~25 checklist runs and BOTH games log it, the guest fighting in it;
  Fort Windridge: the same NPCs in both games and its soldiers fight both players (cs27e). Left: a siege.)
  (2026-12-04 lead, from two web guides, unchecked in game: since patch 1.05 the game re-occupies forts the player
  liberated ("re-blockade"; Settings > Gameplay > Re-blockade Frequency: Stable / Conflict, the default / War); it
  fires after a loading screen (sleep, save / load, fast travel) on unpublished conditions, and liberating again is
  the first liberation's fight (the gauge, facilities, the area boss); 1.10 adds a "Battle" stage before a site falls.
  A test save with a liberated fort and War could make a siege on demand; none of ours is known to have one, so it
  goes to the testers' list: "if a fort is retaken / a battle starts, fight it together".)
- [~] **B04 — Shared map and knowledge** (fog / visited zones, knowledge learned by one counts for both).
  (2026-11-09: fog_share built -- the guest's map fog at its login OR-ed with the host's on the host's server, on in
  the release. 2026-11-17 SEEN: a less explored friend (save m101) opens its map in the host's world: with fog share
  it shows the host's explored land (cs50d), without it only its own (cs50e); docs/drafts/b04-fog-share-2026-11-17.png.
  A brand-new character has no map yet (it unlocks in the story). Knowledge: 2026-11-16 knowledge_grant built (native 9160d19, [session2] knowledge_grant, default 0):
  a learn by one player is learned by the other through the game's own learn entry; installs cleanly on 3663,
  no learn happened in cs29a / cs28c to prove it -- needs a moment where the game teaches a knowledge.
  2026-11-22 cs91 on 3732 (the chest step that taught "Tough Meat" in pp43): installs, 6 minutes, learns 0, faults 0;
  no "Knowledge Acquired" on the host's screen, so the test save already knew it. Still needs a knowledge the save
  does not have.) (2026-12-02 cs154a PASSED by log: knowledge_grant_test=1 (native, test only) made the host learn
  0x0F9A, a key neither character had, through the game's learn entry 200 s after the friend arrived: "the host
  0xA0100001 learned 0x0F9A level 1 -> user 2 0xA0100066: GRANTED", and the friend's own learn echoed back "-> the
  host: already had it" (never twice), faults 0. No toast on either screen for this key. The layer never wrote
  knowledge_grant=1 before (built 11-16, off since): on for the host from d0f8144 (knowledge_on.py, a layer test).
  Left: the full checklist on that build and a tester's real learn.) (2026-12-04: the checklist part is done:
  pp80-pp84 all ran with "KnowledgeGrant ON (knowledge_grant=1, host)", all clean; 2f9dfe01 carries it. Left: a
  tester's real learn (their zips show the GRANTED lines).)
- [~] **B05 — Other mounts and vehicles** (bears, wolves, raptors...; wagon, skiff, mech) seen and ridden.
  (2026-11-15/16: Blackstar works both ways in the shared world -- the guest calls and flies it and the host sees
  it (cs18i); the host calls and flies it and the guest's game loads it and seats the host on it (cs32e/f, by log).
  Left: bear / wolf / raptor / wagon / skiff / mech, which no test save has, the owner's copy included: hands-on.)
- [x] **B06 — Mounted combat damage** on shared enemies. (2026-11-23 CLOSED: the host's scripted ride now reaches
  the bandit camp mounted (rideto's detours; cs96b, cs96c), but left click on the host's horse is "Kick" and no
  scripted blow landed; the host's blows are its own game's single-player combat on its own server, so its part is
  left to the playtesters' normal play; the co-op direction passes in every checklist's mountfight.) (2026-11-15, from the checklist's mountfight logs: the
  guest's blows from the saddle hurt and kill the host's enemies -- pp22: 16 blows, 0xB01000D2 63 -> 14 -> 0 and
  0xB010031A / 0xB010048A to 0 on the host, 4 kills in the guest's kill feed; pp19 2, pp20 3. 2026-11-17 cs52: the
  silent "we hurt" was a two-worlds-only line, not the saddle (the guest's blows from the saddle carry its own key);
  found with it: the host's layer took the guest's character for its own and "Enemy health with a guest" barely
  worked in the shared world -- fixed in 1c6453e1 (both players' blows, cs55). Left: the host fighting from the
  saddle with the guest watching (cs26a could not script the host's ride). 2026-11-22: cs77b and cs77c could not
  either: at the Rodbel dock the host's horse is ~500 m off and does not answer the call (the guest's does, it is
  parked near the dock); the host's ride starts at its own spot in the mounts step. The host's blows are its own
  game's ordinary combat on its own server, so this is the lowest-risk part of B06.)
- [ ] **B07 — Boss mechanics for two** (grabs, finishers, phase triggers, arena locks).
  (2026-11-21: docs/research/boss-audit.md revised for the shared world (its top section): the first boss test reads
  each mechanic off both screens with the JOINED player landing the final blow, because with each player's own quest
  progress on (QuestRoute) that kill may credit only the joined player's quest and not move the host's story step;
  also whether the AI hand-over's fight rule should leave bosses alone. Needs a save at a boss: asked.)
  (2026-12-02: the owner has no boss save. Lead: patch 1.05 lets beaten bosses be fought again from the Journal.
  cs156b (the host's simulated pad on a copy of the owner's save): Journal -> Knowledge -> Bosses ("4/77") -> Hernand
  "Mighty Foes 3/16" lists Marni's Excavatron, Reed Devil, Kailok the Hornsplitter, names only, no rematch entry.
  cs156c (chain h): A on two entries, then the Journal's Challenges tab. If no rematch exists, B07 stays on testers.)
  (2026-12-03/04, cs156d-h and the web: rematches exist (since 1.05): Journal > Knowledge > Memory Fragments > Bosses
  lists the test save's four (Matthias, Kailok, Reed Devil, Marni's Excavatron), no place shown; the fragment lies at
  the boss's own arena and is read by holding up the lantern (LB on a pad, Ctrl) there, then Reminisce / Resonate.
  Our logs: the host's game loads a level 'BossRematch_Her' (hash 0x9E31DC67; also _Dem, _Abyss, _Del) across the
  Hernand region, at Nas River and in town alike, with no position. Without an arena's spot B07 stays a hands-on /
  tester item; a tester at a fragment with the lantern up gives the first two-player boss fight.)
- [-] **B08 — Join mid-fight, boss, cutscene or loading screen.** DROPPED (user 2026-11-07: "Being able to join
  mid-game is not a priority ... people can only join parties from the main menu screen"). Joining is from the title
  screen only (B01's join flow).
- [~] **B09 — Shared cutscenes on 3576** (the guest sees the host's boss cutscenes; late1's old crash).
  (2026-11-14/15: the READY CHECK, experimental "Story scenes together": the cabin scene waits for both and plays in
  both games, testers saw it work 16 Nov. 2026-11-16 from their zips: no host story scene is copied to the guest any
  more (the black screen after the host's next cinematic; native 781dba6), the NPCs move in the guest's cabin scene
  (cs28b shots), a message when the friend is busy with the NPC (one talk at a time, the server's rule). Left: the
  scenes that start from a TALK (design question to the user), a hands-on / tester check of the fix.
  2026-11-25 cs125a: that rule was read too narrowly: while the host is in ANY talk (a focus stage), the friend's talk
  to ANY NPC is refused with the busy-NPC error (Renee's shop refused while the host talked to the inn's organizer
  73 m away; the toast "They are busy with Host" was wrong). NOT the shared focus slot: cs125b ran the friend's talks
  with its own focus and the refusal stayed; cs126a (no host talk) opened all three. The server's busy check reads
  other shared state (ByJunter S46 1.1: the requester's vf160 0x211F930 / the .xtls reserve 0xE401150; the error's name
  unread). Next: a probe at the 2642 handler (the requester's interaction component and its +0xD8 for user 2's
  requests, against the host's). Meanwhile the toast says what happens, and README / Nexus / features list it.
  Repro: build/native/cs125.sh (tools/prepost.sh talkwhile, kept out of the release list). 2026-11-25 static on
  3732 (docs/research/taming-refusal-3732.md, "BUG 2"): eErrNoAlreadyPreemptingActor (global 0x71D6978: the
  requester's own [comp+0xF0] mark, 0x2359089 / 0xC958F21) or eErrNoAlreadyPreemptedActor (0x71D6974: the NPC's
  reserve 0x235D030 failing, 0x235BDB9 / 0x2A33ED0); the next build logs both values once, so its host logs name
  0x58C8345D, which decides the fix's direction. FIXED the same day (cs128 talkwhile 28 / 0): 0x58C8345D is eErrNoInvalidStageChartInteractionCondition (the talk's stage-chart check through the host's manager, whose focus the host's talk held); C0 runs the friend's talk check with its own focus on the logic thread.
  2026-11-21: the talk scenes were decided (option 2, 11-17); a script may reach them now: talks start with R while
  the camera faces the person, every scripted try had held E (cs79: faceto + R at Marius and Ross). 2026-11-22, from cs79b's logs: each of Marius / Ross stood TWICE at one spot on the host's game, and the second copies (0xB0100279, 0xB010027F) are the bound NPCs of the joined player's OWN story scenes (0x1CD, 0x1D0; "Story scenes together" prepares them on its own quest manager): the host's game shows the friend's copies too, and in cs79b the host's game sent NO talk request (2671) to either copy: most likely its aim settled on the friend's copy, which has no talk on the host's game (unproven). Next: the friend's own-scene people hidden on the host's game (and the host's on the friend's), then the talks by script again.)
  (2026-11-22 cs79c, the story mode off: one Marius and one Ross, and the scripted talks still took nothing. The doubles were not the block; the cabin talks stay on the hands-on list. The doubles remain a story-mode defect to fix before that mode can be on by default.)
  (2026-12-02, the owner: "Story scenes together" stays OFF by default until the doubles fix passes its tests, then
  ON. The fix: session2/story_double.cpp, [session2] story_double_hide (host): cs151.)
  (2026-12-02 cs151g1: the host's game hides all 72 doubles of the story start in one pass, Marius and Ross among
  them, and they stay hidden. The joined player's game cannot find the pairs (the host's story people reach it as
  plain actors): the host now tells it which copy to hide (a private notice). Next: cs151g2, both games hiding.)
  (2026-12-02 cs151g2 PASSED: both games hide (the host 72 of user 2's copies, the joined player 70 of the host's,
  Marius and Ross included), failed 0, pairs let go together as the story moves on (36 / 36); the shots show each
  story person once on both screens; saves safe, test world back identical. Per the owner's call, "Story scenes
  together" is ON by default from the next build, with story_double_hide=2 on both games. Left: talks that start a
  scene (hands-on) and the full checklist on that build.)
- [~] **B10 — Quest sharing on by default** (live quest steps, co-op save per friend: out of experimental).
  (2026-11-09: quest_route -- option 3 LIVE in tcB198: the guest's game events go to its OWN quest manager instead
  of the host's; option 2 = quest_shared_credit, built, untested. A guest quest step advancing still to be shown.)
  (2026-11-21: option 2 gave the joined player no progress in cs85c (its second pass reused the acting player's
  component); v2 (the other player's own component) is in test (cs85d), and cs85e shows option 3 from the joined
  player's side (its own cheat kills at the camp). A consequence of option 3 to settle before the release: an
  objective of the HOST's that the joined player completes (a camp's last kill, a story boss's final blow, B07) only
  counts for the joined player's own quests, so the host's step may stall unless option 2 is on.)
  (2026-11-22 cs93, both on the bandit save, the test guest's long mailbox set aside, quest_shared_credit=1, the
  host's script kills the camp: 257 ms after the host's camp mission moved (0x0F4D39 / 0x0F4D3A, quest 0x0F42D9),
  the JOINED player's own character got the same three updates: option 2 seen working on 3732. The baseline with the
  credit off (cs93b) is next, to rule out the game sharing that step by itself.)
  (2026-11-25, Brycecco + Arcticwolf, TWO PCs, a New Co-op Save through the prologue on 614591d0: the shared credit
  worked on every step, "ours too" from Head to the cabin to Head to Hernand. Found: a place of the HOST's story (the
  prologue's Abyss island right after "Into the Fog", levels the host's stage loads: "owner native", never "ready for
  user 2") is not in the joined player's game: Go to my friend dropped it through the world. The fall guard (layer)
  now takes it back with a note and refuses that spot. Open: getting the joined player there (share the host's
  story-phase levels near user 2, or the story scene together moving both). Also seen: the HOST took no damage in the
  prologue's fights (381 NPC blows, HP full) while the joined player did: to verify (the game's own prologue
  protection of the hero?). docs/research/two-pc-cecco-arctic-1125.md.)
  (2026-11-26, their fourth session: the same gap at Hernand Castle: the host's chest made the "shining gate" and the
  host went through; the joined player's step was credited one second later ("Go through the shining gate (ours
  too)"), but the gate is the host's story place and the joined player was left in the locked room. Plan: a guest-side
  level mirror (the host names its story levels, the joined player's game loads them through its own client loader,
  in the shape of ByJunter's guest_sched_load); first the client's load-by-name in the decomp.)
  (2026-12-02 decomp answer, 3576, private notes build/decomp/notes_level_mirror.md: there is NO load-by-name. The
  client streams every level that is in range AND flagged loadable; story levels are switched by that flag, which only
  the GameLevel-state routine flips (the client's ChangeGameLevelStateAck handler stores the state, applies its on /
  off level lists, and replays every stored state at each field entry). So the game's own path for "the host's story
  place" is the GameLevel state, and forwarding the host's ChangeGameLevelStateAck under the joined player's key is
  exactly native level_state_share, on by default since 26 Nov (cs135b: copies arrive). What is still unproven: a
  story step that CHANGES a state while both play (none of our saves has one). Next evidence: a tester session's
  host log "LevelStateShare ... COPIED to user 2" around the gate / the island, and whether the joined player's game
  then shows the place. If the copies arrive and the place still is not there, the place is not a GameLevel state
  (a protected path): then the direct entry (the 3576 routine 0xAAC8A0, to be found on 3850) on the joined player's
  game thread is the fallback.)
  (2026-12-02 late, a read-only agent on the 3576 decomp, private notes notes_level_mirror.md: a ONE-PC way to make a
  state change mid-session may exist: ChangeGameLevelStateByCheatReq (3576 opcode 2571) carries the Ack's own 9-byte
  entries {level key, state hash, u8}; whether the server applies it for a client was not recoverable (the decompiler
  dropped that block). Cheats work from the HOST's client only (cs105e: user 2's KillCheatReq ignored). Real pairs are in
  our logs (pp78 farfight2: 0xF4284=0xA19E44B1, 0xF42AB=0x66BE15A8, ...). Plan after pp79 (cs160): find its 3850
  opcode, then the host's dev script `c2s` one entry changing a level to another seen state and back, inside
  coopworld.sh backup / restore; must show a 1-entry Ack on the host and "COPIED to user 2".)
  **Design (user 2026-11-08, after a Discord poll):** option 3 as the base -- each player keeps and plays their OWN
  quests and story in the shared world (start / finish individually, fight together); option 2 as an optional "do it
  together" bonus -- when both are on the SAME step of the same quest, one completing it checks it off for both
  (never a step a player has not reached). Rejected: copying every completion to both (skips steps, rewards and
  cutscenes) and host-only missions.

**Items** (decomp: the bag's item transaction, docs/research/reverse-engineering-3576.md "Items")
  (2026-11-22 cs93b, the same run with quest_shared_credit OFF: the host's camp step moved and the joined player got nothing after its login lists. cs93's copy for the joined player was the credit's doing, not the game's. Built and shown; on by default or not is the user's call.)
- [x] **B11 — Item gifting and trading** (confirm step, no duplication, a log, controller). (2026-11-10: the inventory's
  Discard next to the friend asks Give to <name> / Discard / Cancel, pad and keyboard, tcB299; the give reaches the
  host's server both ways, tcB300; 2026-11-10 tcB321: host -> guest give WORKS through the game's own whole-record
  move (the same-user check passed for the mod's own moves only); hidden behind [coop] item_sharing until the guest
  side is seen. 2026-11-15/16 on 3663: host -> guest cs21a, guest -> host cs34a, both "stage 5 moved", on by
  default (the layer's built-in [coop] item_sharing=1); cs34b: the item arrives in the other bag on screen. Trade (2026-11-16 cs35b): each
  offers a stack ("Offer in a trade" on the same question), both accept a card, each game gives its own; both moves
  "stage 5" on the host's server. One PC only; two PCs with the testers.)
- [~] **B12 — Shared stash.** (user 2026-11-10: the host's own warehouse once the story unlocks it; built, the
  page and card follow the warehouse state; same move as the give; untested with an unlocked warehouse.)

**Minigames and challenges**
- [~] **B13 — Real PvP minigames** (arm wrestling on each other's live gauge; shot contests, boxing, spear duel, cards).
  (2026-11-21 reading: the layer's versus arm wrestling (D35: one gauge that both players' E presses push, the host
  holds it, each game writes it) is from the two-worlds era (each at its own table, the other's puppet in the NPC's
  seat); its gauge address is ported to 3732 (kMiniGameRoot 0x724B3A8, not checked in a match). In the shared world
  the order is: the guest's own match at the Hernand table (B14, cs76c), then both players in a match at once (one
  server: does it allow two matches at one table, or at two tables?), then the shared gauge; [dev] versus_test checks
  the gauge on one game.)
  DECIDED by the owner 2026-12-01: arm wrestling is option (1) of docs/research/b13-pvp-armwrestling.md: each player
  at a table in its own match (both work on 3850: pp78 armwrest), one shared strength bar, the faster masher wins on
  both screens. Next: both in a match at once (two tables, or one table twice), then the shared gauge on 3850.
  2026-12-02 cs150c: the challenge, the accept, the joined player's match holding the bar for 60 s and its fallback to
  the table's NPC all work; the host's side was not reached (the test put the host 6 m from the organizer). cs150d:
  both at the inn's one table (each game plays it in its own scene), the Participates seconds apart: the host's match
  went live and waited for the friend's, the friend's grip was made and its screen showed the match, but its layer
  never saw its bar go live (the host's match at the same table is the difference from cs150c); cs150e logs the
  holders on both games. Also fixed in the layer: the friend's prompt / menu no longer comes up during a match. The other
  contests (shot contests, boxing, spear, cards): docs/research/b13-other-minigames.md, the owner's call asked.
  cs150e (the joined player's match live BEFORE the host's began): THE VERSUS WORKS: both "versus with ...", one bar,
  the host mashed and won (100). Two gaps: (1) the joined player's bar stopped at 2 with its match still on (the game
  ends a match only at 0 / 100; the host's last packet said 98) -> fixed in the layer (the ending game sends its final
  gauge at once, the other ends its match with the same result), cs150h checks it; (2) cs150d's order (the host's
  match began during the joined player's intro) never went live on the joined player's game -> cs150g probes it. The
  holder is ONE object per game with no character key in it; the [dev] versus_own_holder pick (cs150f) wrote into
  objects that only looked like one: removed.
  cs150h (the 18:15 build, cs150e's order): THE END WORKS ON BOTH GAMES: the host mashed to 100 ("over: we won"), the
  joined player's game logged "over: they won (0; Host's match ended first, ours ends with it)" 12 ms later, and its
  table went to the loss state (twin state 7 -> 9; a win is 8), then 10 and the opponent's unspawn: the game ended
  the match itself. Found: on 3850 the joined player's game ends a table match with UnspawnMiniGameCharacterReq and
  no LeaveMiniGameReq, so the layer kept "in a match" for the rest of the session (the hold prompt on the friend
  hidden): fixed in the layer (the unspawn ends the match too), with the next build.
  cs150g (cs150d's order, probe on): the joined player's bar read NaN through its whole match (its grip made, its
  table at state 7): when the host's match begins during its intro, its game never sets the bar's start value. cs150i
  (meant as the same order, guest-first by mistake): 50 written into the bar lets the game's own pull run (the friend's
  table ended the match itself at 0, loss state 9), and the unspawn fix works. Fix in the layer (19:0x build,
  [coop] minigame_gauge_start=1): a gauge match's bar still NaN 8 s past the intro is started at 50 (the game's own
  start comes 3-3.7 s after it); cs150j checks it in the real order.
  cs150j / cs150k / cs150l: the bar start acts and the versus result shows on both, but the first player's match still
  hangs when the second sits down during its start: both use the table's ONE chair (each game its own copy of the
  scene); the second one's sit takes the chair on the first one's game before its grip, its push never starts (its
  capture: the grip's echo, no ReleaseActionPoint / push action). Not the host's copy of the table (twin_extra_only=1
  changed nothing). Players are now told the order (the layer's "sitting down" signal and banners; 19:4x build); a
  real fix needs either a second table per match or the second Participate held until the first one's bar is up.
  cs150m (19:51) passed in cs150e's order with the banners; the versus step joined the checklist (pp79). Written for
  after pp79 (scratchpad seat_hold/, test cs150n): [coop] minigame_seat_hold=1, the second player's controls wait
  (the game's whole input, keyboard and every pad) while the first one sits down at the same table (within 12 m, at
  most 25 s); cs150n replays cs150j's hanging order with a second press.
- [x] **B14 — The empty arm-wrestling table** (T21). (2026-11-16 cs33a: on native both games list the same 15
  people at the Hernand inn table and both screens show them; left: the guest's own "Try arm wrestling" there.)
  (2026-11-21: the table is the host's scene 'cd_minigame_armwrest_base' with no twin, so the joined player's prompt
  there is refused like the host's own shop entries; the way in is a twin like the shops' (research:
  docs/research/armwrest-twin.md; the organizer's menu captured, the match itself next).)
  (2026-11-22 ROOT CAUSE of the stalled match (cs92 against cs87): the server answers the table's state-7 chart
  events with the grip (CatchActionResultAck), which starts the push; the joined player's twin answered those events
  locally, so no grip. Two fixes to test, both research switches (native 2b2eaf2 / 9fb4fa4): forward those events to
  the host's scene (twin_extra_chart=1, cs95) or make the grip on the joined player's game (=3, cs95b).)
  (2026-11-22 16:13 RESULT, package 26a59d8a, one PC: =1 (cs95) does not grip: the server gets the forwarded events
  and sends no catch for the joined player. =3 (cs95b) WORKS END TO END: the fee (20, RemoveItemToInventoryAck), the
  grip, the gauge live with E (57 -> 90), a WON match (MiniGameResultReq 1), the prize (30, AddItemToInventoryAck) on
  the joined player's own purse, Back to the room with "Try arm wrestling" offered again; the host's game was not pulled
  into a match. ON BY DEFAULT in the layer from the next build (the guest's native ini: twin_extra=94FEA6AE,
  twin_extra_chart=3). Left before [x]: cs103 on that build (no dev overrides; a lost match, Play Again, then the
  host's own match at the same table), then both players in matches at once (B13's question).)
  (2026-11-22 18:59 DONE, cs103 on 40de0201 with no dev override: the joined player's twin from the layer's ini; two
  fees (RemoveItemToInventoryAck 20 each), the grip made on its game both times, a LOSS (MiniGameResultReq 0, no
  prize), Play Again (10 -> 3), a WIN (MiniGameResultReq 1, prize 30), Back (10 -> 11 -> 0); then the host's own
  match at the same table: talk accepted, fee, grip, gauge 50 -> 96, a win and its prize; the joined player's game not
  pulled into it. Both players in matches at the same moment belongs to B13 (its seat question). A checklist step
  "armwrest" guards it from the next pass on.)
  (2026-12-04 cs167 / cs167b / cs167c, ce1c540d, for Edward's solo pad report: the HOST ALONE in its co-op world
  (no friend) cannot open "Try arm wrestling" at this table: R held 1.5 / 2.5 s and the pad's A held 2 s with the
  prompt in focus, nothing; the same as cs122a-d (25 Nov, ShopProbe on: no request reached the server). Every co-op
  run opens it. Edward's true solo (the native base off) cannot be run into the world here (nothing redirects the
  saves in solo). Open: a tester alone at a table, or Edward's zip.)
- [~] **B15 — Duel extras and scoreboard** (wagers, arenas, spectator camera, rematch, titles). (Rematch T42,
  scoreboard and titles T43 exist. 2026-11-16 wagers: from a challenge's invite on, "Stake on the challenge" on the
  inventory's Discard question; when the match ends the loser's game gives its stake to the winner (cs36e, one PC).
  2026-11-17: arenas = the duel ground (decided; named arenas after the release); cs43b: leaving the ground 10 s
  loses the round, two rounds and the 2-0 result the same on both games. Left: a spectator camera (needs a third
  player: B21).)
- [x] **B16 — Emotes and group photo mode.** (2026-11-16: the game has no emotes; its Photo Mode (pause menu,
  Others) shows both characters. Our partner frame, name tag and hold prompt were in the shot and are now hidden
  while it is open (the mode id at exe+0x72AF864 / 0x72AF898, cs39e / cs38h / cs38i, pad and mouse). That id also shows while loading, after cutscenes and when the friend
  arrives (pp26); since 8a65cf2 it counts only when it starts as the pause menu closes (cs38l). In 8a65cf2d,
  checklist pp27 running. Emotes made from the game's own animations: the owner's call (waiting list).)
  DECIDED by the owner 2026-12-01: NO emotes. Done = in Photo Mode both players stand where they really are and no
  Co-op+ UI is in the shot; re-checked on each game version (3850: cs149).

- [~] **B16b — Player interaction menu (user 2026-11-09).** (2026-11-09: built and seen working on the guest,
  tcB209: the hold-R prompt 'Interact' on the other player opens the shop-style menu with every challenge, a greyed
  'Trade (coming soon)' and 'Leave'; W/S, Space, Esc. Pad: SEEN 2026-11-10 (tcB275, simulated pad, two copies, 3576):
  by the friend the prompt shows "(A) Interact", holding A opens the menu, D-pad moves, A selects, B closes (the
  chord + D-pad Up version of 11-09 was replaced by the game's own interact). 2026-11-16: the greyed entry became
  "Give or trade an item" (B11's give and trade, cs35a/b), so trading is in it. Left: the arm-wrestling challenge
  entry, with B13. The pad re-check on 3732 is done: cs89 2026-11-22, simulated pad, "the hold-R prompt on the other
  player opened the interaction menu".) Hold R on the other player (the game's own hold prompt:
  the R key in a circle that fills while held, exactly as at shopkeepers and their shop menus -- NOT a plain
  "R Rock, Paper, Scissors" tap prompt) opens a player interaction menu like the shop menu. It holds every minigame
  challenge the two can do (duel, RPS, race, hunt, fishing, hide and seek, arm wrestling...), later trading (B11) and
  any other player-to-player feature that fits. Starting point: Geonode's proof of concept from the Discord (a "Kliff /
  R Rock, Paper, Scissors" prompt on the other player; screenshot 2026-11-09), which replaces the Shift+F5 picker.

**Combat and safety**
- [~] **B17 — Teammate revive rework** (2026-11-09: revive by interacting -- hold E next to the downed friend --
  works, tcB208; the bleed-out timer, progress line and credit notices were there; Q / U kept. User check left.) (bleed-out timer, revive by interacting, progress and credit; Q/U kept).
- [~] **B18 — Combat feedback for both** (status effects, knockback, damage numbers, per-player lock-on).
  (2026-11-16, Borque's report: damage measured (cs40c / cs40d): on the SAME save the guest and the host take the
  same HP per swing (12.0 / 12.2; the guest's character stats are used); the weaker test save takes less. The
  enemies preferred the host (cs40b: 27 blows on the idle host, 3 on the fighting guest): the host's client runs
  their AI. Fix: the AI hand-over's fight rule ([session2] ai_handoff_fight, native 81f184c, default off): an
  enemy the guest fights runs on the guest's game; cs40f: 9 hand-overs, 0 failed, blows on the guest 3 -> 10.
  The hand-over is on in 8a65cf2d. 2026-11-17 cs45a-e: moving enemies were ~1.1 s / 2.5 m behind on the
  friend's screen (the misses, "hits without touching"); the combat stream (combat_follow v2) ported to 3663
  (239-byte MoveActorAck) and on: 0.5 m / 0.2-0.3 s, in ada1800c. Left: knockback / status effects / lock-on
  by eye.)
- [~] **B19 — Anti-grief protections** (quest NPCs, the host's story items; setting). (2026-12-04: Lootr's part is DONE:
  lootr_persist=1 is the host's default since dea6fd3b (posted 2026-12-03 08:30; the layer's native_mode_text.h), and
  every full pass since has run with it, pp80-pp84 all clean; the quest-item block was dropped for Lootr by the owner.
  Left: the protected-person rule (tcB356, 2026-11-11, before the shared world: a person the HOST has talked to and
  that has a dialog list is safe from the joined player's blows; one the host fights is not) seen on 3850: the host
  talks to a townsperson, the joined player swings at that person. 2026-12-04, cs169b/c: on 3850 the protection is
  set (the host's talk at the inn table marks the organizer protected), the friend is put 1 m beside it and AntiGrief
  tallies the friend's blows (the parse works), but in 2 runs x 4 aims no blow ever named the organizer: the swings
  hit the patrons around it (crowded inn; the organizer may be out of reach of the game's own melee at its table).
  The drop itself stays unseen on 3850: a tester item (the Sunday list), no lone talkable NPC found for a script.)
  (2026-11-10: hits on protected
  people taken out of a swing that also hits enemies; an NPC the host fights is fair game. User 2026-11-10: world items
  are per player instead of protected ("Lootr", built and seen working both ways for gathered items, tcB329/332;
  setting "Items in the world"); chests / bodies / across sessions still to do.) (Chests and bodies since done: the
  checklist's chest and loot steps. Across sessions: designed 2026-11-21, docs/research/lootr-across-sessions.md;
  its test needs one save into the test co-op world: asked. Late 21 Nov: v4 / v4.1 written from two independent
  reviews (the file written at the save itself, an exact save-time stamp, a durable two-copy ledger, confirmed
  set-asides), in the worktree, not built yet.) (2026-12-02: merged and built in the native base, switched off
  ([session2] lootr_persist=0); the owner allowed a test to save into the test co-op world; cs152 = two sessions:
  the host opens the chest and its game autosaves, then the joined player collects its kept share.) (2026-12-02
  cs152 PASSED: session 1 the chest's share for the friend written with the host's autosave (slot0); session 2 the
  host continued from it ("ARMED: the host loaded slot 0: 1 share(s) ... 1 for the friend"), the friend came to the
  chest and got all 5 kinds from the kept file, none refused, once. Left: on by default (lootr_persist=1 from the
  layer, with the test kit's handling of the file each host save writes), then the full checklist.)
- [~] **B20 — Partner audio** (footsteps, combat sounds, voice lines, distance falloff). (2026-11-17 cs42a: the
  host's game plays the friend's swings (peaks to 553 vs ~120 ambient). cs47-cs48c: the friend's FOOTSTEPS are
  played too (every step reaches the game's sound player, ~115 in a 50 s walk) and heard: muting them in
  alternate 4 s windows drops the host's loudness after a step from median 14.1 to 11.7 (= no step). cs42a's "not
  heard" was ambient noise. Falloff: the sounds play at the friend's character (quieter as it walks away).
  2026-11-23 cs98f-i (voices, by hooking the game's PlayEvent 0x3BD5820 on both games): the posts on each player's
  sound object and the per-event counts in 10-s windows show NO event that rises during either player's 30 swings,
  even on the swinging player's own game: the swing and voice sounds take another post path, so this hook cannot
  answer it (and the frame-event processors are never called on a player key). Next: the cs42a way (the host's
  process audio loudness while the friend jumps / is hurt vs. stands), or a tester's ear ("do you hear your friend's
  grunts when they attack or get hit?").
  Left: voices (effort / hurt sounds) checked the same way. 2026-11-21 reading (3576 decomp): voices are played by
  the action's frame events (ClientFrameEventVoiceSound, processor 0x79A160), the same frame-event path as the swing
  sounds (ClientFrameEventSoundEvent 0x795B20) that cs42a heard for the friend; its checks are the character's type
  and its voice set, no local-player test seen: very likely played, to be confirmed by a count as for the steps.)

**Last (needs the rest stable)**
- [~] **P1 — Playtest findings (Borque's two-PC session, 2026-11-17, ada1800c).** Each fixed and tested before the
  release (the ship rule: the guest sees and uses what the host does).
  - [ ] (Brycecco, 2026-11-23, two PCs, 7d0d63b2) At an early boss fight the joined player saw the boss's health bar
    and the attack particles but NOT the boss or its minions (the host did). Before that, with Story scenes together
    on, the joined player got no quest credit (the host did; shared quest credit is a separate, off-by-default option).
    Zips promised for the evening. Invisible NPCs for the joined player: the hard-blocker class; boss fights (B07)
    are untested on two games. Hypothesis to check in the zips: merchant_unhide's case (hide bit 9 of
    [[npc+0x68]+0x20]+0x3B8 set after a scene binds the NPC, cleared only by its AI; in co-op the clear never comes,
    so the shop / function scenes on its list are unhidden by the mod): a boss bound by a STORY scene is not on that
    list and would stay hidden on the joined player's game while its health and effects show.
    2026-11-23 evening: REPRODUCED on one PC by merchant_unhide's new [watch] (pp49-fresh / fsr): a host scene binds
    three critters at the test start; visible on the host within 4 s, hidden (bit 9) on the joined player's game for
    good. Fixed by the HIDE MIRROR (native aa9bd2f / 6f90262, [session2] hide_mirror=1): the host sends the keys of
    the unlisted scenes' NPCs that are visible on its game (tunnel control state 18); the joined player's game clears
    bit 9 on those that are still hidden there. pp50c: the host's list of 6, and all 6 un-hidden on the guest
    (0x200 -> 0x0). Nothing hidden on the host is shown. To confirm on a boss: a tester's two-PC boss fight.
    2026-11-24 SEEN ON TWO REAL PCs (Borque's session on 2451dff5, over Steam): the host's "first host list: 19
    NPC(s)", then the joined player's game cleared bit 9 on them one by one (77 [mirror] lines). A boss still unchecked.
  - [~] The guest's progress was not kept: the host's PC has 3 Steam accounts' save folders and guest_own_save was
    forced off. Fixed (native af4cdfb: Steam's ActiveUser picks the folder). Not yet run with several folders.
  - [~] A failed horse taming (minigame 0x4242) left the guest with no input: the server sent the 2292 of the
    guest's own taming scene to the HOST's character, so the guest's scene never ended. Fixed (observer_seq_copy:
    the host's client's 2292 of a scene of user 2's own is copied to user 2 naming its character). Not yet tested.
  - [~] Horses: the host sees the guest's horse invisible, the guest sees the host's away from the host.
    horse_follow / horse_follow_reverse were still on the 2976 MoveActorAck layout (235 B): every Ack was "bad size",
    none made, in our runs too. Ported to 239 B / the 3460+ offsets. Checked by log (pp30a, 2026-11-18: HorseFollow
    bad size 0, made 1311; the guest's horse on the host's client 736 delivered, was 0); not yet seen on screen.
    Borque 20 Nov (26bf2c71): the joined player on a NON-own horse (a bandit's, a wild one) stayed put on the host's
    screen: the ride rule (native aeb7d33) hands a ridden NPC horse to its rider's game; in 4394b014 and later.
  - [ ] The guest sees city NPCs sitting on benches in a T-pose (the guest only). (Lead: GuestSeqRestore swaps a
    remote NPC's seq_bodyanim_action it cannot find for an idle wait, 31 times in his session; cs58 looks in Hernand.)
    (2026-11-21 late, from B14's cs86f: the arm-wrestling table's people are bound to the HOST's copy of their scene,
    which never runs on the joined player's game, and GuestSeqRestore swapped their seat animation for a wait. The
    bench sitters are most likely the same case. cs87 gives the table's scene to the joined player's game only as its
    own twin: if their animation comes back there, a twin is also the T-pose fix for the scenes the joined player sees.)
  - [x] (2026-12-03, layer 76a0fda: while the camera's view matrix lies > 50 m from the camera -- the host's prologue
    camera reads ~20.6 km, normal play 0.00 -- the floating tag is not drawn; the party frame still names the friend
    and the distance. tag82 (newsave + Continue): the hide line on the host, no stray tag in its shots, prepost
    newsave checks it. The odd view matrix's cause stays unknown.)
    The friend's name tag stands off to the side of the friend on the HOST's screen in the New Co-op Save prologue
    (found 2026-12-02 in cs151g2 h6-h8, also in cs151a-h6 and pp78-newsave: the tag "Guest 2 m" sits ~10-20 m ahead
    in the cabin crowd while the friend walks beside the host). The layer's own check says why: "Overlay diag" puts the
    host's own chest at (1060, 843) of 1920x1080 in the prologue while the character is drawn at ~(790, 800); in
    normal play (cs152b at Nas River) it is (807, 739), on the character. So the host's projection (the camera read or
    the host's own position) is wrong in the prologue only; the joined player's tag over the host is right there (g3).
    Next: log the camera's position / axes and the host's actor position in the prologue against normal play.
  - [~] The guest cannot interact with townsfolk (Borque 20 Nov video: "client still not able to interact with npcs";
    2026-11-21 afternoon: FIXED for shops and greetings on 3732, both checked (cs82c: the shop alone and with the host
    beside the shopkeeper; cs80c: a townsperson's greeting, "Trust +5"); in cfaa3a69 (checklist step "shop" added).
    Left: the twins lost to a far teleport into a town whose shop scenes the host already runs (shop_twin_again, round
    2 in the worktree); the inn patrons' arm wrestling (B14: the table is a host scene with no twin; a twin of it,
    [session2] twin_extra, built 2026-11-21 evening, in test cs86); talks that belong to a
    host scene (B02a's twin for dialog scenes); pp42-shop's one "User2Shops [nested vf48]" (inside a routed 2808 of
    the joined player's OWN shop scene a nested lookup kept the host's manager: check what it touched; none in
    cs82a-c);
    talk greyed). 2026-11-21: reproduced by script on 3732 (cs75c-e at the Hernand butcher, cs76c-e at the inn
    cellar's patrons: no R ever reached the host's server). The guest's prompt check of a person's dynamic entry is
    redirected to the host's stage manager X (GuestXInter) and finds the stage, then refuses (result 0) every time
    (thousands of checks; Borque's client log 173). 3732's check exe+0x23607D0 tests the instance's +0x168, its dead
    check, a condition on the player and a condition list after the lookup: research builds gx1 / gx2 count where it
    stops (cs75g, cs75p1). 3576 got "R Shop" for the guest with the same code (tcB238 / tcB242).
    2026-11-21 noon, what it really is (research gx3-gx7, cs82a): (1) shops: the joined player's usable shop entries
    are ShopTwin's (its own copy of the host's shop scene); the host's own entries are refused there on purpose. The
    cs75 scripts teleported the joined player AFTER the twins were made, and a far teleport ends every scene of its
    own manager, the twins too (8 -> 0); nothing made them again. Fixed in ShopTwin (prepared again). The far shop
    (the joined player's own scene) works on 3732 (cs82a). (2) Greet / talk with townsfolk: NpcCategory's table read
    empty on 3732 (3663's offsets; 3732 is back at 3576's), so the joined player's greet / talk condition failed:
    fixed. (3) Still open: talks that belong to a host scene (B02a's "twin for the NPC scenes with dialogs"). 2026-11-22: the only such talks seen failing are the arm-wrestling table's (cs76c-e at the inn patrons), and with twin_extra (B14) the joined player's talk to its organizer is accepted (cs86f, cs87, cs87b); so (3) closes with B14's twin unless a report names another scene.
  - [~] The guest's "interact" opens the NPC's menu but the NPC keeps walking (the host's NPCs stop and look).
    (2026-11-21: the talk rule, native 9b9bad7, [session2] ai_handoff_talk=1: the person the guest interacts with runs
    on the guest's game while it stands within 6 m, then back; in single player the talker's game runs the NPC and its
    AI is what stops it. To test: cs75 at the butcher; a walking NPC by hand.)
  - [ ] The joined player cannot fish or mine (Borque (5)(6)). 2026-11-24 (research agent, build/decomp/
    notes_gimmick_handoff.md, private; cs108c / cs112a measurements): every world gimmick's controller is the host's
    user, and a client runs a gimmick's events only when it is the controller: the joined player's game refuses ~500
    of its own gimmick events a minute (cs112a). The fish is summoned by 2594, built only inside 0xA0CB80 (silent
    return unless this game controls the gimmick); the server never checks who sent a 2594. Open: whether the summon
    belongs to the fishing spot (then: hand the spot to user 2 while it fishes, the AiHandoff way: the server's +0x90
    and a private notice) or to the rod's own device (then docked_gimmicks=1, already built, may be enough).
    frame_probe (native 8ee7424, log only) answers it at one real cast; scripted casts never got the rod out
    (cs112a / cs113a): a hands-on cast asked. 2026-12-02: the dev pad (simulated XInput, LT / RT bits) opens the
    equipment wheel (cs153a) where the keyboard never did; LT then aimed a BOW: the fishing3 character's rod sits behind
    the bow in the ranged slot (three items there). cs153c (chain e) tabs to it on the wheel (the right stick on the bow
    slot, RT) and casts, with frame_probe on.
  - [ ] The host's armour dye is not seen by the guest.
    (Lead: DyeItemListByEquipSlotAck 3042 / DyeItemByInventoryAck 2911 are ToTarget writers, owner_fanout_writers.h:
    only the dyer's client gets them; the guest needs the host's item re-sent with its dye, e.g. an OtherEquipItemAck.
    2026-11-21: on 3732 OtherEquipItemAck is 2426 (a field broadcast, not a ToTarget writer), the dye Acks 3150 /
    2463 go to the dyer only, and nothing broadcasts a dye: the fix re-sends the dyed item as a 2426 to user 2. Needs
    one capture of a real dye (waiting list: the owner's hands-on).)
  - [ ] A tree the guest cuts down is duplicated for the host. (2026-11-21 lead, from the native base's research
    gimmicks-dueno.md section 7: CreateProjectileFromGimmickEventReq has no controller check on the server, so when
    both games run a gimmick's event both send it and the server makes the projectile twice (S27: 10 extra). A felled
    trunk may be such a projectile. gimmick_event_dedup (default 0) withholds the guest's copy when the gimmick's
    controller is the host; its rule: run "probe" first, switch to 1 only if every "would withhold" matches one
    "DUPLICATE created" on the host. The probe now rides in cs73b / cs77 / cs81; a tree to cut is still needed.)
    (2026-12-04, cs155c/d/e on 3850: the joined player's felling axe found in its bag by its icon (invpick.py) and
    equipped with Space "Use" (it takes the one-handed weapon's place); the trunk by the Greymane shrine takes the
    blue focus ring with LB, but LB offers only Kick, and light / heavy strikes on the trunk with the axe in hand
    fell nothing and send no gimmick event (2779 / 2250 0 on both sides). The real felling control on 3850 is not
    known (maybe the Tool slot of later patches). Parked for the testers: the known issue stays on the list; a
    tester's zips after a felled tree would show the 2779s.)
  - [~] Carryable animals (kiwis, goats) are not synced. (2026-11-19/20: attach_follow=carry, the default (native
    914e7d7 / aeb7d33 / 37af9e1): a caught animal nobody owns whose actions name a player's character as Path parent
    follows that character on the other screen, both ways (cs68f: the host's partridge, made poses 1-3 mm from the
    game's own; cs69a: the guest's, 13 poses of an ~8 s hold, made at the host's client). Left: seeing a long carry on
    the other screen (cs69c-h found no catch held long enough), and kiwis / goats (only partridges were caught).)
  - [~] The running "animation freeze" happens almost all the time out of town (his theory: different FPS on the two
    PCs; our runs have the same FPS on both). The host's FPS drops.
    (2026-11-21: REPRODUCED on one PC with the TEST sim_lag (cs74b: held 8.4% vs 2.2%; Borque's two PCs 3-8%): the
    other player's samples arrive LATE for their stamps and the game, reading 200 ms back without extrapolating, holds
    the pose. remote_interp_char (native 6695412) gives the character a delay from that lateness; cs74c / cs74d
    compare. Each game's own frame hitches are logged now (UiPause) for the "both screens at once" case.)
  - [~] Borque (2026-11-18 08:05, 9e85b891, client side): (1) dye vendor / goblin trader missing -> both added to
    the merchant unhide + shop twin, other function NPCs to unhide only (native, to test); (2) talk greyed out
    (wanted after the cart? asked); (3) the client's horse invisible for the host; (4) taming never ends (the wild
    horse stays under the host's control); (5) mining with the hand drill, the host's broken ore; (6) fishing; (7)
    small animals not caught; (8) the host's carried catches float on the client; (9) the client's cart invisible
    for the host (seat change not published). 3-9 wait for the host's zip (asked).
    (3) REPRODUCED in cs63a (two copies): the host's client never links the guest to its horse (RideOn::Enter
    of the remote rider: Link 0); the guest sees the host mounted. CAUSE: mount_sync still checked 2976's
    StartActionAck (725 B; 3663: 729, parent +0xCF, target +0x171) and 2976's "no attachment" type (9; 3663: 12), so
    no remote mount was ever applied on 3663 (either side). Fixed (native 52e5e36 / 214feb6): cs63c the host links AND
    seats the guest on its horse. Lead for (8): attach_follow (an 0xB riding an 0xA parent: a pet on a shoulder, a
    carried animal) is off and still 2976-sized (MoveAck 235, actions 725, parent +0x117): port it, test a carry.
    Also still 2976-sized: enemy_relay / local_capture StartActionReq 725, remote_puppet 725, scene_diag 725.
    2026-11-21 status: (1) both vendors in the lists (7f58ad0, cs60a: the hide bit cleared); (2) the wanted state
    (asked); (3) fixed (cs63c); (4) the 2292 copy (f132243), then "then 2" never answered (20 Nov): ShopProbe B in
    4394b014 logs the host's answer; (5) / (6) the owner's hands-on capture; (7) the catch rule (26bf2c71); (8)
    attach_follow ported (f9791c4) and carry on by default (914e7d7 / aeb7d33), see "Carryable animals" below; (9) the
    ride rule hands a ridden NPC vehicle to its rider's game (aeb7d33), a cart not yet seen. enemy_relay /
    local_capture / remote_puppet are the base's two-worlds puppets, not used in the shared world.
    2026-11-24 (4): taming's last step is REFUSED by the host's server (eErrNoFailedStageChartBranchCondition; Borque
    24 Nov); native c63f8b4 frees the joined player 6 s after such a refusal (docs/research/taming-refusal-3732.md).
    (5) / (6): the joined player's game runs no world gimmick's events (every world gimmick's controller is the host's
    user; private notes_gimmick_handoff.md: the design "GimmickHandoff", a draft of its decision logic and tests in
    docs/drafts/gimmick-handoff/). cs116 casts by script with the keys the web guides give (F2 wheel, Q, the left button) and
    the frame probe on: it shows which gimmick a cast's fish summon belongs to and what "the joined player uses K" can
    be told by (its game refuses ~500 ambient gimmick events a minute, so a refusal alone is not intent).
  - [~] JackyChan004 / D3vils (2026-11-18, 9e85b891): after "Enter the cabin" the friend's 2644 reset the host's
    stage manager (F4 off in the release): no bear fight for the host, the friend's stages off for the run, NPCs
    idle on the friend's screen. Fix: user2_revive_manager=1 (in 62f49d19 and every build since; cs44j: "1 LIVE",
    the host's manager kept its state). F4 never had to act in our runs (user 2 has its own field there, the
    testers' friend was in the host's): the testers' retry of the cabin is the check (asked 18 Nov).
  - [ ] Jay (via the owner, 2026-11-17 23:20; an older build, not played for a few versions): small "desync
    hitches" in the other player's animations, seen by both players; polish, not a blocker. Likely the same family
    as the running freeze: when testing that one, also measure short stalls of the remote character's animation
    on both screens (gaps in the remote samples, a pose held for a frame or two), and tell Jay when there is a
    build to try.
  - [ ] (Crusader, #bug-reports 2026-12-03 19:07, hosting; maybe an older build -- "musta not seen that drop") On a
    new co-op game the joined player "is unable to use his inventory or pick items up". Asked: the host's own inventory
    then, whether it came back, the zips. cs166 (the newsave flow, I at the story's start): the inventory opened on
    NEITHER game, the host's included (the game's opening); cs166b (the control, Continue at Nas River): it opens on
    both. Open: whether the joined player's lock lifts when the host's opening unlocks it (Crusader asked, 20:26).
    2026-12-04 08:59 UTC Crusader: the zips come when the friend is back on; the ce1c540d post says the game itself
    keeps the inventory shut for both in the opening.
- [ ] **B21 — 3-4 player co-op**, only if two-player play stays stable. (2026-12-02 sizing,
  docs/research/b21-three-four-players.md: the native base names ONE joined player in ~4150 places over 167 session2
  files and the tunnel has no player index; first a decomp read of whether the game's server takes a third login at
  all, after the release; the rewrite after that is the owner's call.) (2026-12-03 step 1 from the native base's own
  server research: probably yes on the server's side -- the MMO server's users, sessions and field user list take N
  users, and the field's one-user cap is already passed for user 2 by an insert that works for more; the limit is in
  the mod. Unproven: a third login never ran, parts of the login are in Denuvo's VM. A cheap proof: a test-only third
  login on the host's server, no third game. The doc's "Step 1" section.)
- [ ] **B22 — Release**: package, two-copy regression, the user's OK (GPL native code), GitHub and Discord.
  - [~] **B22a — Save protection and installer (Plitos, required for the release; user 2026-11-08: "add this part to
    our final package by the time you release it").** The installer reuses an existing Ultimate ASI Loader (e.g.
    `winhttp.dll`) instead of always deploying `winmm.dll`, keeps occupied proxy DLL names, stops on an ambiguous
    loader setup, backs up BOTH the solo and the co-op save trees and verifies the copies by hash before replacing
    anything, and checks the EXE identity (version, PE timestamp, image size). In the mod: co-op refuses to start
    (solo stays usable, the reason shown) when any required save-redirection hook fails to install -- on native that
    is the native base's save guard (the redirect to the co-op folder), not Co-op+'s save_io. Reference: Plitos's
    C606D401 handoff (Setup-Direct.ps1, save_io ready guard); credit Plitos in the changelog.
    (2026-11-22 cs90 on 3732: the refusal path works end to end -- with the save redirect counted as failed, "Co-op
    REFUSED for this launch", the game ran solo on its own saves, the partner was told, user install restored 5/5.)
- [~] 2026-11-18 Scene Req handlers with an unchecked field-owner stage manager (vf48 -> lock, no null test), found with
  Borque's host crash (2808, guarded by SceneReqGuard 12c9bc8): 2644, 2654, 3141, 2672, 2678, 2563, 2313, 2546, 2924,
  2125 (sites in build/decomp/notes_host_unload_crash_3663.md, private). 2026-11-19 on 3732: 2808, 2678 and 3141
  guarded (each its own not-attached exit, scene_req_guard.cpp); the other seven traced as branching away before
  their callee's first use (build/port3732/nulltrace73.py). Left: a crafted 2808 at the host's load would make the
  guard testable on demand (the notes' section 5).

