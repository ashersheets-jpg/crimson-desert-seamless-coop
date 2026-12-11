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
