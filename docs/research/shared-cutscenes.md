# Shared story cutscenes (the ready check)

The owner's pick (2026-11-13), from three options: **ready check first**. A story trigger waits until both players are
there and both have pressed interact; then the scene plays in each player's game. (Jay's idea in #play-testing-feedback.)

## What was measured (game 1.0.0.3663, New Co-op Save, one PC, two copies; runs cs1 - cs3, PROGRESS.md)

- **The trigger.** At the cabin of the first quest ("Return to your comrades", ~45 m from the start) the HOST's client
  sends `SequencerTriggerVolumeInOutReq` (2808): `u32 sequencer 0x1BC | u32 0 | u32 kind 0x20000003 | u32 actor =
  its own character 0xA0100001 | u8 in`, then `StageBranchStateReq` for 0x1BC. The server answers
  StageOnBranchEventAck, UpdateMissionUIStateListAck, DeleteSequencerAck 0x1BC, UpdateStageListAck,
  UpdateMissionListAck (the quest steps on). 0.6 s later the host's client starts the cutscene (33 s). The cutscene runs
  in the client; the server sees the trigger and the mission update only. Other 2808s name NPC gimmicks (0xB...) with
  kinds 0x20000006 / 0x20000022.
- **The joined player has no story of its own.** Walking through the same spot the guest's client sent no 2808 at all
  (0 of 17 395 requests), no StageBranchStateReq, no UpdateStageChartEventReq. The server prepares story sequencers
  (PrepareSequencerAck 2356) only for the host's character: 22 at the host's world entry, with no request of its
  client before them; the guest got 44 PrepareSequencerAcks, all the host's (the base's observer copies, filed under
  the host character's manager X on the guest and never played). The guest does get its own stage list
  (UpdateStageListAck x79 for its character). So the guest's client has no stage sequencers, hence no trigger volumes.

## Where the server decides (from the base's U-1 work, user2_stages.{h,cpp})

- Each character has a ServerSequencerStageManager. The manager's evaluation (prepare P, the 2043 tick T, the stage
  element E 0x288A970-equivalent) runs for the field OWNER's manager: the owner gate G `cmp [r15+0x180],eax`.
- The base's option U-1 (`user2_stages=1`, shipped) ARMS user 2's own manager, but only when user 2 is >= 10 cells
  (64 m) from the host for 10 s, drains it at <= 7 cells, and its element filter U-f lets only schedule elements (and
  `cd_seq_funcnpc_*` merchant scenes, `user2_stages_elements=schedule+funcnpc`) through. Its quest context is the
  HOST's quest manager (the base author's rule of 2026-10-13: "the guest follows the host's progress").
- Works on 3663: pp13-farfight2 "arms 1".

## The plan

1. Probe: the sequencer resource names the HOST's manager prepares at world entry (which names are story scenes, e.g.
   the cabin's 0x1BC), and the element kinds. [session2] key, probe only.
2. A "story" element class in U-f: user 2's armed manager prepares its own story sequencers, with ITS OWN quest
   manager (own progress per player, the owner's quest design), and the manager armed also near the host (story
   elements only while near; schedule elements keep U-1's distance rule).
3. Then both clients have the trigger. The ready check: hold each player's story 2808 (kind 0x20000003, own character)
   in the host's server until both are inside the volume and both pressed (a prompt on both screens), then let both
   through together.
4. What a story scene brings into the world (its actors: the comrades, a boss) exists once per player then: look at
   duplicates (two sets of comrades) before calling it done.

Risks: the base's guest_seq_play crashed / reloaded the guest on some scenes (the camp liberation scene sent it to the
title); U-1 near the host was never tried; story scenes that spawn the same NPCs for both.

## cs4: the story scenes by name (native [session2] stage_names_probe=1, read only)

- At the host's world entry (18:16:06.7, one burst, the manager already known as the host's) its manager evaluated: sequencer
  elements `cd_seq_quest_intro_0300`, `cd_seq_quest_intro_trigger`, `bgm_cd_seq_quest_intro_0300`,
  `cd_seq_quest_intro_0310_01 .. _15`, `cd_seq_quest_intro_0300_01_dlc`, `_0340_dlc`, `_0340_01_dlc`, `_0360_dlc`,
  `_0360_01_dlc`, the weather scenes `cd_seq_contents_weather_*`, and many schedule / class2 elements (the 400-line cap
  was spent on class2).
- So the story class for U-f is the base name prefix `cd_seq_quest_` (and `bgm_cd_seq_quest_`), as the merchants' is
  `cd_seq_funcnpc_`. `cd_seq_quest_intro_trigger` is the likely owner of the cabin's trigger volume (sequencer 0x1BC).

## cs5a - cs5o (2026-11-13 / 14): the joined player's own story steps on its own quest

What it took (all native, off by default, keys in [session2]):
1. `user2_stages_quest=1`: U-f lets user 2's armed manager prepare `cd_seq_quest_*` (its own story scenes and their trigger volumes).
2. The port fix (shipped in 66985463): the stage manager's scene table is +8 on 3663, without it no lookup found user 2's scenes.
3. The shop route's safety latch accepts story scenes (it aborted at the first non-shop scene).
4. `user2_stages_own_quest=1`: Q1/Q2 build user 2's stages on its own ServerQuestManager; Q3 0x226F3CA: a stage event of user 2's manager takes its own quest manager; nested vf48 of user 2's routed scene Trocs answer its manager; ServerField::vf40 inside any Troc of user 2's own scene (the 2059 deferred delete included) answers its own quest manager.
Result (cs5o): at its own trigger every Ack names user 2's character and its screen shows the next objective. Open: the scene itself on its screen, the cutscene flag, U-1 arming only when far (the players near each other is the normal case), the ready check, duplicate story NPCs.

## The ready check: the plan (2026-11-14, after cs6a)

With story mode on, each player's own story trigger works, near or far. The gate:
1. Recognise a story trigger: a SequencerTriggerVolumeInOutReq (2808) of kind 0x20000003 naming the sender's own character, for a sequencer whose resource is a story scene (cd_seq_quest_*), followed by its StageBranchStateReq (2644).
2. Hold it: user 2's on the host's server (its Reqs pass the native ingress), the host's own in the host's client before it is sent (the layer / sniffer).
3. Both screens: "<friend> is not here yet: wait / go to them / continue alone" (the defaults to propose: wait with a prompt; the waiting player may continue alone; the other gets "travel to your friend").
4. When both are inside their own trigger (or one chose to continue): release both held Reqs in the same moment.
Open questions for the owner, with proposed defaults: what if the friend is far (proposal: a prompt, never a silent block); a time limit (proposal: none, the prompt stays); story NPCs of the scene twice (each player's scene spawns its own comrades: to look at with both triggering).

## The ready check: built and working (2026-11-14, runs cs7a - cs8i; native `[session2] story_gate = hold`, off by default)

What a story trigger is, measured (cs7c / cs7d, the prologue's cabin):
- SequencerTriggerVolumeInOutReq 2808 on 3663: `u64 sequencer | u32 kind (0x2000xxxx, one per volume) | u8 in 1 / out 0 | u32 actor | ...`. At a field's load every volume reports the NPCs inside it (0xB0...). Each client reports BOTH players in its volumes, so only the sender's own character counts (the stage machine's keys; capture_own_player_key() names the guest's character once it has joined).
- The walk crosses many story volumes (the comrades' sub-scenes `_0310_01 ... _15`). The step's main scene is `cd_seq_quest_<quest>_<step>_00` (the cabin: `cd_seq_quest_intro_0310_00`); its cinematic has a volume of its own, `_0310_dlc`, entered 0.5 s later independently. Both players' copies of a scene carry the same file-name hash (playData +0x20), the key that matches them.
- Rule: a player's own entry into a step's main scene waits; while it waits, that step's `_dlc` volume calls wait with it. Other `_dlc` volumes (0300_01_dlc on the way) never wait.

Where it holds:
- User 2: its 2808s and those sequencers' 2644s are taken in the tunnel's offer (session2.cpp) and offered again, first and in order, on release.
- The host: its own client starts a scene locally, without the server. The volume delegate 0xE041E0 (called by the frame-event dispatcher 0x29B1DC0) calls 0x6F41E0 at 0xE043E9 (rcx the sequencer object, ref-counted +0x10/+0x14; dl in; r8d kind; r9 the character; [rsp+0x20] u8 facing), a jmp into protected code that posts the 2808 and starts the scene. The hook skips that call (a reference kept on the object; sequencer id at +0x30, character key at +0x60) and replays it from 0x7025DD (right after the frame's event flush, the game thread). Found by RtlVirtualUnwind from PostPacket's entry with the hook's registers (a raw stack scan was useless: stale slots and a protected function's ~32 KB frame).

On screen (Co-op+ layer, coop_story.h, link Activity type 30; the host reads cdmp_story_gate_state / calls cdmp_story_gate_press):
- The waiting player: "Story: <friend> is not here yet. The scene waits for both of you" + hold {Interact} "Go on alone".
- The friend elsewhere: "Story: <friend> is waiting for you to start a scene together" + hold {Interact} "Go to <friend>" (the travel go-to).
- Both there: "Start the scene together"; after a press: "Story: ready. Waiting for <friend>". The story prompt comes before the friend's interaction menu while a wait is up.
- Going on alone: the scene plays for that player; the friend passes the same scene later at the spot without a wait.

cs8i (2026-11-14 10:10): the whole flow on both games: the host waited (no scene), the guest went to it, both pressed, both released at the same moment, the host's cutscene started 0.4 s later and ran its full 33 s.

Still open: the guest's own cinematic (its client plays none: the missing stage-cinematic flag; when it does, its client needs the same client-side hold, driven from the host's gate); the "go on alone" and "leave the volume" paths in a game test; duplicate story NPCs; a player-facing setting and the full checklist before it can be on by default.

## The talk scenes: two of each story person (2026-11-22, from cs79a / cs79b's logs)
- With the story mode on (user2_stages_quest + user2_stages_own_quest + story_gate=hold), the cabin's Marius and Ross
  stand TWICE at one spot on the host's game: 0xB01000AD / 0xB01000B5 (the host's, the same keys in every run) and a
  second copy with a new key each run (cs79a 0xB0100333 / 0xB0100339, cs79b 0xB0100279 / 0xB010027F), same variant
  (0xC867, 0xF46FF), same position. The host's log names the second copies as the bound NPCs of the joined player's
  OWN scenes 0x1CD and 0x1D0 ("HoldSceneOrder ... user 2's own 2661 of scene 0x1CD: bound NPCs (0xA0100123
  0xB01000AC 0xB0100279)"; "NPC 0xB0100279 is in a scene of user 2's own (its dialog)").
- The host's scripted talks (facesweepk, E then R at 7 angles, both spots) sent NO talk request (2671) to either copy.
  Most likely the host's aim settles on the friend's copy, which carries no talk on the host's game. Unproven.
- cs79c (queued 2026-11-22): cs79b without the story mode (no friend copies). If the host's talks open there, the
  doubles are the block.
- Fix options, if so (each its own research switch, off by default):
  (a) hide the friend's own-scene copies on the host's game (and the host's copies on the friend's). Hard part: a
      copy's spawn reaches the host's client before the 2661 that binds it to user 2's scene, and the host's client
      gets its packets outside take_frame (which filters only what goes to the friend). Needs a host-client S->C path
      (the layer's sniffer drops packets for its own client: revive_filter_s2c is one) plus the native's binding
      knowledge (observer_seq_copy_user2_scene_holds) exported to it, then a crafted RemoveActorAck 3037
      (04 | u32 0 | reason | key) for a copy already spawned.
  (b) leave both visible and point the host's talk at its own copy: the host's 2671 naming a friend's copy rewritten
      to the host's copy of the same variant within 1 m (the same on the friend's side). Only helps if the client
      sends a 2671 at all, which cs79b says it did not.
  (c) the friend's story scenes reuse the host's people instead of their own copies (the server's choice when it
      prepares a scene for user 2): the cleanest, and the least known.
  (a') (2026-12-01, a cheaper form of (a)) hide instead of remove: the game's own hide setter (3850 0x19C5360,
      (info, bits, set, fade, second), the one MerchantUnhide clears bit 0x200 with) called with set = 1 on the copy's
      info component, in the game that should not show it. Host side: the native already names user 2's own-scene
      bound NPCs (user2_stages' 2661 of user 2's own scenes, "NPC ... is in a scene of user 2's own"); hide each in the
      host's CLIENT once its actor exists (actor_lookup by key), on the frame thread (the field-tick hook, as
      fix_mu_thread.py's mailbox). Friend side: the host's story scenes' bound NPCs from GuestSeqRoute's 2380 binds, only
      for a scene the friend ALSO has its own copy of (same file-name hash at playData +0x20): otherwise the host's
      story people are the only ones and must stay. Open before writing it: which hide bit the game never clears by
      itself (0x200 is the co-op shop reason MerchantUnhide clears; read the setter's other callers' bits), and whether a
      hidden copy still blocks the aim / talk (cs79c says the talks failed without doubles too). Off by default, a probe
      first (log the keys it would hide), then cs79b again with it on.
      2026-12-01, the setter read on 3850 (scratchpad hidebits.py): it keeps a 64-bit mask per info component, +0x3B8
      (or +0x3C0 when `second` is set), ORs `bits` in (set = 1) or clears them (andn), then compares the combined old
      and new masks (+0x3B8 | +0x3C0) and acts only on a change. Its 73 callers each pass ONE fixed bit, all below bit
      32: 0x2, 0x8, 0x80, 0x100, 0x200 (scenes; MerchantUnhide's), 0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000,
      0x20000, 0x80000, 0x100000, 0x200000, 0x400000, 0x800000, 0x1000000, 0x2000000, 0x8000000, 0x10000000,
      0x20000000, 0x40000000, 0x80000000 (+ a few computed). So a bit ABOVE 32 (e.g. 1 << 40) is a reason of our
      own that no game code sets or clears: set it on the double, clear it when the friend's scene ends. To check live:
      that a bit above 32 hides at all (the renderer may test the whole mask or only known bits).
      Who: the host already knows the NPCs bound by user 2's own live scenes (observer_seq_copy_user2_scene_holds,
      own_binds_ in observer_seq_copy_logic.h, freed by on_user2_own_deleted). Not every such NPC is a double (a scene
      of the friend's may bind a plain world NPC): hide only one that has a twin, another actor of the same variant
      within 1 m on the host's game. The call: merchant_unhide's call_setter path (the worker thread, SEH-guarded),
      info = [[actor+0x68]+0x20].
      BUILT 2026-12-01 (host side): session2/story_double.cpp, [session2] story_double_hide 0 / 1 probe / 2 hide, test
      cs151 (cs79b's cabin run with the switch). Friend side, next: on the joined player's game the doubles are the
      HOST's story people (bound by the host's scenes it routes to X: GuestSeqRoute's 2380 binds) standing within 1 m of
      people bound by its OWN scenes; hide the host's copy there only while such an own scene lives (otherwise the host's
      people are the only ones and stay).
      BUILT 2026-12-02 (friend side, the same switch in the joined player's own ini): story_double_guest_packet in
      guest.cpp's deliver_all (after guest_seq_route_gate: only packets handed to the client) keeps the 2661s of kind 4
      (3850 op 2362; osq::parse_prepare, bindings at 92) and their 2810s (3046, osq::delete_seq) by sequencer: own =
      the 2661 names this client's own character (guest_seq_route_own_key), else the host's copy. The worker hides the
      HOST's copy beside an own-scene copy (each player keeps the copy its own story talks to) and shows it again when
      either scene ends, the twin is gone, or they stand more than 3 m apart (a missed 2810 cannot hide one for good).
      Test: build/native/cs151g.sh (both probes, then both hides).
      cs151g1 (2026-12-02, host hide, friend probe): the host's game hid all 72 doubles in one pass (Marius 0xB0100215
      beside 0xB01000AD, Ross 0xB010021B beside 0xB01000B5; mask 0x200 -> 0x10000000200; 0 failed) and they stayed
      hidden; 36 others were shown again within 3 minutes because their TWIN's host scene ended (the twin itself still
      stood there). The friend's feed saw its own scenes (12) and NONE of the host's: in the story mode the host's story
      people reach the joined player's game as plain world actors, never by a host scene (GuestSeqRoute: 5 foreign 2661s,
      none of them story people). So the friend side cannot find the pairs.
      REWRITTEN 2026-12-02: the HOST finds the pairs and tells the joined player, per pair it hides, which copy is the
      host's: a private ChangeAiControlAck 2296 (magic 0xC0DE5D0B | u32 the host's copy | u32 user 2's copy | u8
      hide/show; 13 bytes) through server_push_extra, every pair again every 10 s; deliver_all consumes it before the
      game whatever the mode. The joined player hides the host's copy while told (refreshed within 30 s) and the two stand
      within 3 m on its screen. Both sides keep a copy hidden while its own scene binds it and the two still stand
      within 3 m (not "both scenes live"). Test: cs151g2 (both hide).
