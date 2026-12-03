#pragma once
// Co-op+ on the native base (docs/design/native-join-and-saves.md): the native cdmp.ini for each launch mode. The
// native base reads its role at start (host stages and guest stages are process roles), so the Co-op+ layer writes
// this file before it restarts the game into co-op, and writes Solo again when the session is over. Header-only and
// Windows-free: the unit tests check the text.
//
// Solo   : the native base installs nothing (the player's own saves, untouched).
// Host   : the host stages; the tunnel accepts the partner (Steam: its SteamID; direct: udp on 37015); the saves are
//          redirected into the co-op save folder of this friend (coop_save_dir, relative to ...\Pearl Abyss\CD).
// Guest  : the guest stages, remote; the tunnel goes to the host (Steam: its SteamID; direct: its address); the
//          guest's saves are redirected into its own co-op save folder for this host.

#include <cstdint>
#include <string>

namespace cdmp::net {

enum class NativeMode : uint8_t { Solo = 0, Host = 1, Guest = 2 };

// T26: the silver's item key in the game's item table (decimal, as the native ini takes it). 0 = not known yet (cs97
// lists the money pouch with each item's key); the Co-op Settings choice is shown only once it is set.
// 2026-11-22 (cs97b): item 1 = 'Money_Copper' (the purse counts copper: 11454 = 114.54), in the character's bag
// (inventory 1, slot 6 in the test saves); both players lost exactly 10 % with err 0 (native 40f0c15).
inline constexpr uint32_t kDeathPenaltyItem = 1;

struct NativeModeSpec {
    NativeMode mode = NativeMode::Solo;
    bool steam = true;               // the tunnel over Steam (else udp: Radmin VPN / LAN)
    uint64_t partner_steam_id = 0;   // Steam: host = the guest to accept (0 = friends playing), guest = the host
    std::string partner_address;     // udp guest: the host's IPv4 address
    uint16_t port = 37015;           // udp: the host listens here
    std::string coop_save_dir;       // relative to %LOCALAPPDATA%\Pearl Abyss\CD (e.g. coop_worlds\host_<id>)
    std::string coop_save_seed = "keep";  // keep | copy | new (native config.h s2_coop_save_dir)
    std::string player_name = "Player";
    bool shared_quest_credit = false;  // B10 option 2 (host): [session2] quest_shared_credit
    bool world_items_lootr = true;     // user 2026-11-10 (host): [session2] lootr
    bool story_together = false;       // 2026-11-14 (host, experimental): story mode + [session2] story_gate=hold
    int death_penalty = 0;             // 2026-11-22 T26 (host): [session2] death_penalty (10 / 25 / 50 / 100)
    std::string extra;                 // dev: "k=v,k=v" appended to [session2] (config dev_native_extra)
    bool record = false;               // dev: [sniffer] record=1 (config dev_native_record; research runs only)
};

inline const char* native_mode_name(NativeMode m) {
    switch (m) {
        case NativeMode::Host: return "host";
        case NativeMode::Guest: return "guest";
        default: return "solo";
    }
}

// Keeps an ini value on one line and free of the characters that would end it early.
inline std::string native_ini_value(const std::string& v) {
    std::string out;
    for (const char c : v) {
        if (c == '\r' || c == '\n' || c == ';' || c == '[' || c == ']' || c == '"') continue;
        out += c;
    }
    return out;
}

// The whole cdmp.ini (CRLF lines) for that mode. The first line marks it as Co-op+'s, so a hand-made ini is never
// mistaken for one Co-op+ may rewrite.
inline std::string native_mode_ini_text(const NativeModeSpec& s) {
    std::string t;
    auto line = [&](const std::string& l) { t += l + "\r\n"; };
    line("; Written by Co-op+ (coopplus.asi): the native base's mode for this launch. Co-op+ rewrites this file;");
    line("; edit coopplus.ini instead.");
    line(std::string("; coopplus_mode=") + native_mode_name(s.mode));
    line("[general]");
    line("player_name=" + native_ini_value(s.player_name));
    if (s.mode == NativeMode::Solo) {
        line("[net]");
        line("enabled=0");
        line("[overlay]");
        line("enabled=0");
        line("[coop]");
        line("enabled=0");
        line("[session2]");
        line("enabled=0");
        // 2026-11-11: without this the base's packet sniffer RECORDS every packet to bin64\cdmp_packets_<date>.log/.bin
        // (its own default is record=1): solo play with the mod installed wrote them with no size limit. Co-op mode
        // (below) has had record=0 since 2026-11-09; solo did not.
        line("[sniffer]");
        line("record=0");
        return t;
    }
    const bool host = s.mode == NativeMode::Host;
    line("[net]");
    line("enabled=1");
    line(std::string("transport=") + (s.steam ? "steam" : "udp"));
    line(std::string("role=") + (host ? "host" : "guest"));
    if (!host && !s.steam) line("peer_host=" + native_ini_value(s.partner_address));
    line("peer_port=" + std::to_string(s.port));
    if (host && !s.steam) line("host_loopback_only=0");
    line("[steam]");
    line("peer_steamid=" + (s.partner_steam_id ? std::to_string(s.partner_steam_id) : std::string()));
    line("[overlay]");
    line("enabled=0");  // one Present hook only: Co-op+'s (native-coopplus-layer.md)
    line("[sniffer]");
    line("enabled=1");  // the packet bridge to the Co-op+ layer
    line(s.record ? "record=1" : "record=0");  // record=1 only in research runs ([dev] native_record)
    line("[coop]");
    line("enabled=0");
    line("[session2]");
    line("enabled=1");
    // dev (research runs, empty in a release): extra keys, written FIRST so that they override the defaults below (the
    // native's ini reader takes the first copy of a key). 2026-11-17: they used to come after the defaults, so a
    // research run could not switch a default off (cs50c: fog_share=0 stayed 1).
    for (size_t at = 0; at < s.extra.size();) {
        size_t comma = s.extra.find_first_of(",+", at);  // ',' or '+' (the harness's -GuestDev splits on ',')
        if (comma == std::string::npos) comma = s.extra.size();
        const std::string kv = s.extra.substr(at, comma - at);
        if (kv.find('=') != std::string::npos) line(kv.c_str());
        at = comma + 1;
    }
    line("save_guard=redirect");
    if (!s.coop_save_dir.empty()) {
        line("coop_save_dir=" + native_ini_value(s.coop_save_dir));
        line("coop_save_seed=" + native_ini_value(s.coop_save_seed));
    }
    if (host) {
        for (const char* k : {"probe=1", "host_save=sandbox", "create_session=1", "accept_tunnel=1", "share_field=1",
                              "relay_fix=1", "clock_gate=1",
                              // 2026-11-15 (cs11a): the friend's time of day follows the host's world clock (a native
                              // SetFieldTimeAck after each of its loads and when the host's clock is republished;
                              // ported to 1.0.0.3663 that day: it was 37 game minutes off in cs8j)
                              "user2_clock_push=1",
                              // 2026-11-15 (cs16f): the friend's weather follows the host's (the host samples it at 5 Hz;
                              // the friend's game shows it in the game's own weather-viewer mode). Ported to 3663 that day.
                              "weather_sync=1", "identity_fix=1", "child_hold=1", "observer_hold=1",
                              "observer_load_defer=1", "observer_hold_family=1", "observer_hold_acks=1",
                              "character_hold=1", "child_settle_ms=4000", "child_reannounce=1", "observer_seq_copy=1",
                              "observer_seq_copy_2322=1", "observer_milestone=1", "observer_milestone_send=1",
                              "observer_milestone_reload=1", "observer_milestone_reload_any=1", "guest_own_save=1",
                              "horse_follow=1", "horse_follow_reverse=1", "user2_fast_travel=1",
                              // B02b (2026-11-09): merchants in co-op: the login guard (merchant_unhide), the guest's
                              // store check on the server (guest_shop_check), the host's shop choices for the guest
                              "merchant_unhide=1", "guest_shop_check=1", "shop_twin=1",
                              // B10 (2026-11-09): each player's quest events to its own quests (option 3); B04: the
                              // guest's map fog joined with the host's at its login
                              "quest_own_progress=1", "fog_share=1", "anti_grief=1",
                              // B02 far world (2026-11-09, tcB201): the far guest's own NPC stages (U-1 + its timers,
                              // the world anchor, its NPCs' controller)
                              "user2_stages=1", "user2_timer_route=1", "user2_world_anchor=1", "user2_npc_control=1",
                              // B02b far shops (2026-11-09): the far guest's own shop scenes (tcB216) plus
                              // interaction_share (tcB239-243): the game removes an NPC's shop interaction by key
                              // when one player's scene closes, so the other player's shop lost it (tcB224-229);
                              // the entry now stays while the other player's scene holds it. Near-host shop tcB242,
                              // shop with the host 409 m away tcB243.
                              "shop_probe=1", "user2_shop_route=1", "user2_stages_elements=schedule+funcnpc",
                              "observer_hold_scene_order=1", "observer_hold_scene_conflict=1", "interaction_share=1",
                              // ByJunter's S33 / S35 NPC containment, ported to 3576 (2026-11-09): an NPC given to the
                              // far guest that never acts is retired on its own instead of U-e stopping for the whole
                              // run (tcB226: 193 of 196 driven, 3 late -> run-wide abort). Family / road control stay
                              // off (their descriptor offsets are not verified on 3576).
                              "npc_activation=1", "npc_action_evidence=1", "npc_containment_guard=1",
                              "npc_degradation=1", "publication_gate=1",
                              // B18 (2026-11-17, cs45a-e): the enemies on the friend's screen were ~1.1 s behind
                              // the host's (2.5 m off when moving: blows that miss, "hits without touching"). The
                              // combat stream (combat_follow v2, ported to 3663: 239-byte MoveActorAck, clocks) sends
                              // every enemy in combat near the friend at 30 Hz: 0.5 m / 0.2-0.3 s now.
                              "combat_follow=1", "combat_follow_v2=1",
                              // B09 (2026-11-18, JackyChan004 / D3vils on 9e85b891): the friend's StageBranchStateReq
                              // 2644 at the end of its cabin scene reached the reload setter in the host's field, which
                              // reset the HOST's stage manager (+0x6A0 -> state 0): the host's next scenes (the bear
                              // fight) never armed and U-1 aborted. F4 answers such a Req with the friend's own manager.
                              "user2_revive_manager=1",
                              // T23 (2026-11-22, cs88a / cs88b): a scene level the joined player's game loads first was
                              // never marked ready on the server (only the field owner's load does), so its doors
                              // answered "not ready" to both players until a fast travel (the native base's S43);
                              // scene_level_share marks user 2's load ready too and keeps a level the other still has.
                              "scene_level_share=1",
                              // B10 (2026-11-26, cs135b): the server sends its game-level states (ChangeGameLevelStateAck)
                              // to the field owner only; the friend got them once at its entry and never a change after
                              // (a host story step that opens a place: the Abyss island, the castle's gate). Each one
                              // the host gets now goes to the friend too, with the friend's character key.
                              "level_state_share=1",
                              // B04 (2026-12-02, cs154a): a knowledge one player's character learns on the host's
                              // server is learned by the other's too, through the game's own learn entry (never twice).
                              "knowledge_grant=1",
                              // The on-demand tug of war (2026-12-03, cs153q-t): each player's game asked the server
                              // to remove the world objects the other's game had made (trees, windows, a fishing
                              // spot's summoner) and made its own, over and over (up to 16 rebuilds each); now only
                              // the game that made an object can remove it (cs153t: 0 rebuilds, 92 removals skipped).
                              "ondemand_owner=1"}) {
            // T25 / BUG 2: user2_focus_slot=1 (user 2's own focus triple in the host's stage manager; its talks' check
            // with it: the friend could talk while the host talks) is OFF again (2026-11-25 evening): on a03a63b9, its
            // first build that really acted on the logic thread, the testers hit three host story stops in one
            // afternoon (Shia's pendant refused with eErrNoGimmickNotInteractableState, a castle door with no prompt,
            // a mission that would not start) and none on 614591d0; not proven, but a stopped story is worse than the
            // busy-NPC wait it fixed. Back once a test shows the host's story gimmicks unharmed with it.
            line(k);
        }
        // B10 option 2, the player's choice ([coop] shared_quest_credit): an objective one player completes also
        // counts for the other where the other has that step active.
        if (s.shared_quest_credit) line("quest_shared_credit=1");
        // The player's choice ([coop] world_items, Lootr by default): an item or plant one player takes stays for the
        // other, who can take it once too.
        // B19 (2026-12-02, cs152): a share the other player has not taken yet is written with the host's save
        // (cdmp_lootr\slotN.txt beside the co-op world) and waits at its place in the next session.
        if (s.world_items_lootr) {
            line("lootr=1");
            line("lootr_persist=1");
        }
        // The player's choice ([coop] story_together, experimental, off): each player's own story scenes and steps
        // (user2_stages_quest: user 2's story scenes prepared; user2_stages_own_quest: on its own quest manager) and the
        // ready check (story_gate=hold: docs/research/shared-cutscenes.md).
        // T26, the player's choice ([coop] death_penalty): the host's server takes that share of the silver of a
        // player who gets up by itself after a death. kDeathPenaltyItem = the silver's item key (0 until cs97 names
        // it: the server then only lists the money pouch).
        if (s.death_penalty == 10 || s.death_penalty == 25 || s.death_penalty == 50 || s.death_penalty == 100) {
            line("death_penalty=" + std::to_string(s.death_penalty));
            if constexpr (kDeathPenaltyItem != 0) line("death_penalty_item=" + std::to_string(kDeathPenaltyItem));
        }
        if (s.story_together) {
            line("user2_stages_quest=1");
            line("user2_stages_own_quest=1");
            line("story_gate=hold");
            line("story_double_hide=2");  // a11 (2026-12-02): the story people a scene of the friend's own doubles
        }
    } else {
        for (const char* k : {"guest=1", "guest_mode=remote", "guest_crash_dump=1", "guest_layer_guard=1",
                              "guest_remote_update_guard=1", "guest_update_guard=1", "guest_reload_wait_fix=1",
                              "guest_own_save=1", "guest_seq_route=1", "guest_fast_travel_veto=probe",
                              // B02b: the shopkeepers shown (merchant_unhide), the guest's own shop scene (shop_twin)
                              "merchant_unhide=1", "guest_shop_check=1", "shop_twin=1",
                              // B02 far world (2026-11-09, tcB224): the guest's client loads the NPC schedules before
                              // the host's NPC records reach it (guest_schedule_load), so it can build and drive the
                              // NPCs U-e gives it (without it: no first action in 5 s, U-e's abort, and the near shop
                              // not opening with the far-shop keys); the interaction stage lookup (C1) and the restore
                              // guard of every working far-world / shop run (tcB194 / 201 / 216 / 223)
                              "guest_schedule_load=1", "guest_x_interaction_stage=1", "seq_actor_restore=1",
                              // B18: the host's combat stream's other half, a short delay for enemies in combat
                              "remote_interp_combat=1",
                              // B14 (2026-11-22, cs95b): the joined player's own arm wrestling at the Hernand inn
                              // table. The table (resource 0x94FEA6AE) is a host scene: the guest's game gets a twin of
                              // it like the shops' (twin_extra), and the twin's answer to the match's first chart event
                              // carries the grip the server would have made (twin_extra_chart=3). cs95b: the fee, the
                              // live gauge, a won match and its prize (30) on the joined player's own purse.
                              "twin_extra=94FEA6AE", "twin_extra_chart=3"}) {
            line(k);
        }
        // a11 (2026-12-02): with story scenes together, the host's story people standing beside this player's own
        // scenes' copies are hidden on this game (native story_double.h; the host hides the other copy on its own).
        if (s.story_together) line("story_double_hide=2");
    }
    // tunnel_compress (both ends; p8-tunel-rendimiento.md: x9.5 on a town's burst): the host compresses the tunnel's
    // batches once the guest says it decodes them. Playtest 2026-11-10 (Borque, Steam relay): without it the host's
    // tunnel reached 340-570 KB/s at Hernand, the relay carried ~70 KB/s, the backlog hit 16 MB and the link broke.
    // remote_interp_char (2026-11-21, the running freeze; cs74b / cs74d): the other player's character gets a delay of its
    // own from its samples' lateness, so late samples (two PCs) do not freeze it mid-run.
    for (const char* k : {"ui_pause_block=1", "remote_interp=1", "remote_interp_char=1", "mount_sync=1", "mount_seat=1",
                          "mount_relink=1",
                          "ride_filter=1", "ride_dismount=native", "remote_climb=1", "wallup_send=1",
                          "dismount_probe=1", "tunnel_compress=1",
                          // 2026-11-15 (cs16f): the host's weather on this game (viewer mode, within 2 km of the host)
                          "weather_sync=1"}) {
        line(k);
    }
    return t;
}

// The mode a Co-op+-written cdmp.ini is in (Solo for anything else, a hand-made ini included).
inline NativeMode native_mode_of_text(const std::string& text) {
    const auto at = text.find("; coopplus_mode=");
    if (at == std::string::npos) return NativeMode::Solo;
    const std::string rest = text.substr(at + 16, 5);
    if (rest.rfind("host", 0) == 0) return NativeMode::Host;
    if (rest.rfind("guest", 0) == 0) return NativeMode::Guest;
    return NativeMode::Solo;
}

// The co-op save folders: one per friend for the host, one per host for the guest (never the player's own saves).
inline std::string native_coop_dir(NativeMode m, uint64_t partner_steam_id, const std::string& partner_address) {
    const std::string who = partner_steam_id ? std::to_string(partner_steam_id) : native_ini_value(partner_address);
    std::string safe;
    for (const char c : who) safe += (c == '.' || c == ':') ? '_' : c;
    return std::string(m == NativeMode::Host ? "coop_worlds\\with_" : "coop_worlds\\guest_of_") +
           (safe.empty() ? "friend" : safe);
}

}  // namespace cdmp::net
