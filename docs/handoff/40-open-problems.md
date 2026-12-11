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
