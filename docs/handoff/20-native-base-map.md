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
