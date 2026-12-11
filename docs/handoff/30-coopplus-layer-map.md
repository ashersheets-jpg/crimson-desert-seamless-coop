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
