#include "mod/net/coop_lobby.h"

#include <windows.h>

#include <atomic>
#include <cstring>
#include <format>
#include <mutex>

#include "mod/log.h"
#include "mod/native_layer.h"
#include "mod/net/coop.h"
#include "mod/net/coop_worlds.h"
#include "mod/net/native_mode.h"
#include "mod/net/native_mode_text.h"
#include "mod/net/revive_prompt.h"
#include "mod/net/troc_sniffer.h"

namespace cdmp::net {
namespace {

// RelKind::World message types (coop_worlds.cpp keeps 1 for its own; 2.. come here).
constexpr uint8_t kMsgGo = 3;          // u8 | u8 new game | u16 ms to start      host -> guest
constexpr uint8_t kMsgFresh = 4;       // u8                                       host -> guest: a fresh co-op save
constexpr uint8_t kMsgDifficulty = 5;  // u8 | u32 difficulty                      either way
constexpr uint8_t kMsgPlan = 6;        // u8 | u8 LobbyPlan                        host -> guest
// Native base (lobby_native_init): u8 | u8 LobbyPlan | u8 stage (1 = the host restarts now, 2 = your turn: restart as
// the guest)                                                                     host -> guest
constexpr uint8_t kMsgNative = 20;  // (7 is prologue_hold.h, 8 xp_share.h: coop_worlds.cpp routes those first)
constexpr uint8_t kMsgNativeRefused = 22;  // u8: co-op was refused on the sender's PC (B22a)   either way
constexpr uint8_t kMsgGuestNoSave = 23;  // u8: the guest has no character of its own (gn1-gn3)   guest -> host
constexpr uint8_t kMsgNativeReady = 21;  // u8: the guest's game is in guest mode (after its restart)   guest -> host
// u8: the guest pressed Play for the host's world and is still not in it   guest -> host
constexpr uint8_t kMsgGuestStuck = 24;
// u8: the guest is in the shared world after all (cs8h, 2026-11-14: a join that took 4.5 min left the host's card
// "could not join" up for good)   guest -> host
constexpr uint8_t kMsgGuestIn = 27;
// The host ended the session (a Leave). On this channel because it must reach a guest that is still at the title:
// the activity goodbye (kBye) did not get there in rt3a (2026-11-12).   host -> guest
constexpr uint8_t kMsgSessionEnded = 25;
// u8 | u32: the FieldInfoKey of the host's field, for the guest's far travel (revive_prompt.cpp)   host -> guest
constexpr uint8_t kMsgFieldKey = 26;
// u8 | u8: the host's death penalty in force this session (T26; 0 = none)   host -> guest
constexpr uint8_t kMsgDeathPenalty = 28;
// u8 | u32: how long the host's server has not taken requests, in ms (the native's stall watch; 0 = it takes them
// again), for the guest's far travel (revive_prompt.cpp: it waits instead of a loading screen; Borque 25 Nov). Sent
// when a stall starts, every 2 s while it lasts, and once when it ends   host -> guest
constexpr uint8_t kMsgServerBusy = 29;
// u8 | i8: the joined player's own last load on the host's server (the native base's tracker: 1 done, 0 under way, -1
// none seen), for its join trip (cs127c: a trip asked while its own move was still completing was undone). On a change
// and every 3 s   host -> guest
constexpr uint8_t kMsgGuestLoad = 30;
constexpr uint64_t kRestartDelayMs = 1500;  // the message goes out before this game closes
constexpr uint64_t kStuckLineMs = 150000;   // guest: Play pressed this long ago, no world: the waiting screen says what to do
constexpr uint64_t kStuckTellMs = 240000;   // guest: ... the host is told (its card in the world)
constexpr uint64_t kCountdownMs = 3000;
constexpr uint64_t kDifficultyWaitMs = 25000;  // the guest's new game waits this long for the host's difficulty
constexpr uint32_t kUnknown = UINT32_MAX;
constexpr uint32_t kNormal = 1;  // 0 Easy, 1 Normal, 2 Hard (the game's dialog, top to bottom)

enum class Phase { Menu, HostPrepare, HostSetup, Starting, GuestWait, NativeRestart };

std::mutex g_m;
LobbyInput g_in;
bool g_dismissed = false, g_was_at_title = false, g_choosing = false;
Phase g_phase = Phase::Menu;
LobbyPlan g_plan = LobbyPlan::None;
uint64_t g_go_at = 0;            // countdown end (both games press Play)
bool g_go_sent = false;          // host: the guest was told the run started
uint64_t g_new_go_since = 0;     // guest: the host's run started at (new save): our New Game follows
bool g_new_started = false;      // guest: our New Game was pressed
uint32_t g_gen_mark = 0;         // the run generation when the phase began: a later one = our run entered the world
std::vector<std::vector<uint8_t>> g_out;
std::atomic<uint32_t> g_own_diff{kUnknown};
uint32_t g_partner_diff = kUnknown, g_sent_diff = kUnknown;
std::atomic<uint16_t> g_diff_op{0};
// Native base.
bool g_native = false;           // lobby_native_init ran (coopplus.asi)
std::wstring g_native_ini, g_native_bin;
NativeResume g_resume;           // this start's restart state (mode Solo = none)
NativeMode g_native_now = NativeMode::Solo;  // the native cdmp.ini's mode at this start
uint64_t g_restart_at = 0;       // NativeRestart: when this game restarts
const char* g_restart_why = "";
uint64_t g_solo_restart_at = 0;  // Start Solo in a game still in co-op mode: when it restarts (tcB295)
bool g_switch_sent = false;      // host after its restart: the guest was told to switch
bool g_ready_sent = false;       // guest after its restart: the host was told
bool g_nosave_seen = false;      // guest: we have no save of our own; the host was told, this game goes back to solo
uint64_t g_guest_since = 0;      // guest after its restart: connected to the partner since
uint64_t g_nosave_next = 0;      // guest: when "no save" goes to the host again (gn4: the first one did not arrive)
uint64_t g_nosave_since = 0, g_nosave_first_sent = 0;  // guest: since when we know / since when the link carries it
bool g_partner_nosave = false;   // host: the guest said it has no save (handled once)
bool g_guest_ready = false;      // host: the guest is in guest mode
bool g_auto_started = false;     // host: the plan went on after the guest came back
bool g_resume_cleared = false;   // in the world: the next launch was set back to Solo
uint64_t g_resume_since = 0;     // a resumed start waiting for its partner since
std::string g_native_note;       // a line for the menu (e.g. the friend did not come back)
std::string g_peer_problem;      // the handshake's refusal (another build / game version): the menu's line while it holds
uint32_t g_field_key_sent = 0;   // host: the field key the guest was told (0 = none since the link came up)
uint64_t g_field_key_at = 0;     // host: when the base was last asked
bool g_busy_sent = false;        // host: the guest was told of a stall of our server that has not ended
uint64_t g_busy_at = 0, g_busy_sent_at = 0;
int g_load_sent = -2;            // host: the guest's own load state it was told last (-2 = nothing since the link)
uint64_t g_load_sent_at = 0;
bool g_refused_seen = false;     // B22a: the native base refused co-op for this launch (its save redirect failed)
// A start that did not work (a tester's session, 2026-11-12: the host's game never answered the guest's Play, and the
// second Start Co-op ran in the same two games: the guest's title was still waiting for the first answer, nothing
// could come of it). A second Start Co-op in a launch that already ran one restarts BOTH games again; a guest that
// does not get in says so on its screen and to the host. None of these is cleared by reset_phase.
bool g_host_restarting = false;  // guest: the host said it restarts into co-op during THIS launch of ours
uint64_t g_play_since = 0;       // guest: Play was pressed for the host's world at (0 = not)
bool g_stuck_told = false;       // guest: the host was told we did not get in
bool g_partner_stuck = false;    // host: the guest said so (the card in the world)
int g_dev_skip_play = 0;         // dev: the guest does not press Play, once (the "the host never let us in" case)
int g_dev_retry = 0;             // dev: the host's first automatic start is a second Start Co-op instead, once
uint64_t g_stuck_at = 0;         // host: the guest said so at
// dev: the whole recovery by itself, once: 10 s after the guest said it is stuck the host leaves the session (as
// Menu > Co-op > Leave the session), 25 s after it is back at the title it chooses Continue Our Co-op Save.
int g_dev_recover = 0;
int g_dev_recover_stage = 0;     // 0 not yet, 1 the Leave was asked for, 2 the choice was made
uint64_t g_dev_title_since = 0;

// B22a (2026-11-09): the native base's reason when it refused co-op for this launch (cdmp_coop_refused_reason in
// cdmp.asi), null when co-op is fine or the export is not there.
const char* native_refused_reason() {
    using Fn = const char* (*)();
    static Fn fn = nullptr;
    if (!fn) {
        if (HMODULE m = GetModuleHandleW(L"cdmp.asi")) fn = reinterpret_cast<Fn>(GetProcAddress(m, "cdmp_coop_refused_reason"));
    }
    return fn ? fn() : nullptr;
}

// gn1 (2026-11-11): what the native base found as this player's own save (cdmp_guest_own_save_state in cdmp.asi):
// 0 not known yet / no export, 1 a save, 2 no save at all, 3 a save that cannot be offered.
int native_own_save_state() {
    using Fn = int (*)();
    static Fn fn = nullptr;
    if (!fn) {
        if (HMODULE m = GetModuleHandleW(L"cdmp.asi")) fn = reinterpret_cast<Fn>(GetProcAddress(m, "cdmp_guest_own_save_state"));
    }
    return fn ? fn() : 0;
}

bool native_write_ok(const NativeModeSpec& spec);
bool native_write(NativeMode mode, LobbyPlan plan);

// A line for the title menu that has to survive the game's restart (the no-save guest goes back to solo by itself).
constexpr const wchar_t* kNoteSection = L"lobby";
constexpr const wchar_t* kNoteKey = L"start_note";
const char* const kNoSaveNote =
    "You have no character yet. Start Solo, begin a New Game, and join again once you stand in the world.";

// Co-op stops for this launch (ours refused, or the partner's): the next launch is solo, nothing more is sent.
void native_back_to_solo(const std::string& note) {
    NativeModeSpec solo;
    native_write_ok(solo);
    native_resume_clear(g_native_ini);
    g_resume = NativeResume{};
    g_native_note = note;
}

uint64_t now_ms() { return GetTickCount64(); }
void send(std::vector<uint8_t> m) { g_out.push_back(std::move(m)); }

void reset_phase() {
    g_phase = Phase::Menu;
    g_plan = LobbyPlan::None;
    g_go_at = 0;
    g_go_sent = false;
    g_new_go_since = 0;
    g_new_started = false;
    g_choosing = false;
    g_play_since = 0;
}

// A [dev] switch that applies once: taken out of the ini, so the game's next launch runs normally.
void dev_used(const wchar_t* key) {
    if (!g_native_ini.empty()) WritePrivateProfileStringW(L"dev", key, L"0", g_native_ini.c_str());
}

// Host: Start Co-op in a launch that is not in co-op yet, or that already ran its start: this game restarts into
// co-op with the plan, the guest's game follows when we are back (kMsgNative 1 now, 2 after the restart).
bool host_restart_into(LobbyPlan plan, const char* why) {
    if (!native_write(NativeMode::Host, plan)) {
        g_native_note = "Co-op could not be set up (see coopplus.log).";
        return false;
    }
    g_plan = plan;
    g_phase = Phase::NativeRestart;
    // rt3a (2026-11-12): a host that had been in the world (run_generation moved on) lost this phase in the next tick
    // to "our run entered the world: the lobby's work is done", and never restarted. The mark is NOW.
    g_gen_mark = g_in.run_generation;
    g_restart_at = g_in.now_ms + kRestartDelayMs;
    g_restart_why = why;
    send({kMsgNative, static_cast<uint8_t>(plan), 1});
    return true;
}

const char* plan_text(LobbyPlan p) {
    switch (p) {
        case LobbyPlan::NewSave: return "a new co-op save";
        case LobbyPlan::ContinueCoop: return "your co-op save";
        case LobbyPlan::FromSolo: return "the host's solo progress";
        default: return "nothing yet";
    }
}

bool native_write_ok(const NativeModeSpec& spec) { return native_mode_write(g_native_bin, spec); }

// The host's co-op save with the partner of g_in is there already (under g_m).
bool native_coop_exists() {
    if (!g_in.connected) return false;
    wchar_t local[MAX_PATH] = {};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;
    const std::string rel = native_coop_dir(NativeMode::Host, g_in.steam ? g_in.partner_steam_id : 0, g_in.partner_address);
    const std::wstring path = std::wstring(local) + L"\\Pearl Abyss\\CD\\" + std::wstring(rel.begin(), rel.end());
    const DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

const char* seed_for(LobbyPlan p) {
    switch (p) {
        case LobbyPlan::NewSave: return "new";
        case LobbyPlan::FromSolo: return "copy";
        default: return "keep";
    }
}

std::atomic<bool> g_shared_quest_credit{true};  // 2026-12-02: on by default (the owner)
std::atomic<int> g_death_penalty{0};  // [coop] death_penalty (T26)
std::atomic<int> g_death_penalty_session{-1};  // the first value set in this process = the one this launch used
int g_death_penalty_sent = -1;
std::atomic<bool> g_story_together{true};  // [coop] story_together (on by default since 2026-12-02)
std::atomic<bool> g_world_items_lootr{true};  // [coop] world_items  // B10 option 2 ([coop] shared_quest_credit)
std::string g_native_extra;                      // dev: [dev] native_extra (set once at start)
std::atomic<bool> g_native_record{false};        // dev: [dev] native_record

// The native ini for this mode with this partner (under g_m).
bool native_write(NativeMode mode, LobbyPlan plan) {
    NativeModeSpec spec;
    spec.mode = mode;
    spec.steam = g_in.steam;
    spec.partner_steam_id = g_in.steam ? g_in.partner_steam_id : 0;
    spec.partner_address = g_in.steam ? std::string() : g_in.partner_address;
    spec.player_name = g_in.own_name.empty() ? "Player" : g_in.own_name;
    spec.shared_quest_credit = g_shared_quest_credit.load();
    spec.death_penalty = g_death_penalty.load();
    spec.world_items_lootr = g_world_items_lootr.load();
    spec.story_together = g_story_together.load();
    spec.extra = g_native_extra;  // dev (research runs); the guest's too since 2026-11-14 (story_gate=client_probe)
    spec.record = g_native_record.load();
    // Over udp the Co-op+ link already has its port (Radmin VPN / Direct IP: 37015): the native tunnel takes the next.
    if (!spec.steam) spec.port = static_cast<uint16_t>((g_in.direct_port ? g_in.direct_port : 37015) + 1);
    if (mode != NativeMode::Solo && !(mode == NativeMode::Guest && test_role() == L"guest")) {
        // (Two copies on one PC: the guest keeps save_cdmp_guest, the harness's test save.)
        spec.coop_save_dir = native_coop_dir(mode, spec.partner_steam_id, g_in.partner_address);
        // The guest keeps its co-op character with this host (a first time: a copy of its own progress); the host's
        // world follows the plan.
        spec.coop_save_seed = mode == NativeMode::Host ? seed_for(plan) : "keep";
    }
    if (!native_write_ok(spec)) return false;
    NativeResume r;
    r.mode = mode;
    r.steam = spec.steam;
    r.partner_steam_id = spec.partner_steam_id;
    r.partner_address = spec.partner_address;
    r.plan = static_cast<uint8_t>(plan);
    r.direct = g_in.direct;
    r.direct_token = g_in.direct_token;
    r.direct_port = g_in.direct_port;
    if (mode == NativeMode::Solo) {
        native_resume_clear(g_native_ini);
    } else {
        native_resume_write(g_native_ini, r);
    }
    return true;
}

}  // namespace

void lobby_native_init(const std::wstring& coopplus_ini, const std::wstring& bin_dir) {
    std::lock_guard lock(g_m);
    g_native = true;
    g_native_ini = coopplus_ini;
    g_native_bin = bin_dir;
    g_native_now = native_mode_current(bin_dir);
    const NativeResume r = native_resume_read(coopplus_ini);
    {
        wchar_t note[32] = {};
        GetPrivateProfileStringW(kNoteSection, kNoteKey, L"", note, 32, coopplus_ini.c_str());
        if (note[0]) {
            WritePrivateProfileStringW(kNoteSection, kNoteKey, nullptr, coopplus_ini.c_str());
            if (std::wstring(note) == L"nosave" && g_native_now == NativeMode::Solo) {
                g_native_note = kNoSaveNote;
                log::info("Co-op lobby: back in solo after a join without a save of our own: the menu says what to do");
            }
        }
    }
    if (native_resume_fresh(r) && r.mode == g_native_now) {
        g_resume = r;
        g_resume_since = GetTickCount64();
        log::info("Co-op lobby: started in co-op as the {} (restart {} s ago): reconnecting to the partner",
                  native_mode_name(r.mode), r.written_unix ? "a few" : "?");
        return;
    }
    if (g_native_now != NativeMode::Solo || r.mode != NativeMode::Solo) {
        // A co-op launch nobody came back to (or a hand-set mode without its restart): the next launch is Solo again.
        NativeModeSpec solo;
        native_write_ok(solo);
        native_resume_clear(coopplus_ini);
        if (g_native_now != NativeMode::Solo) {
            g_native_note = "This game started in co-op mode from an earlier session.";
            log::warn("Co-op lobby: the native base started as the {} with no fresh restart: the next launch is Solo",
                      native_mode_name(g_native_now));
        }
    }
}


void lobby_native_reset_stale(const std::wstring& coopplus_ini, const std::wstring& bin_dir) {
    const NativeMode now = native_mode_current(bin_dir);
    const NativeResume r = native_resume_read(coopplus_ini);
    if (now == NativeMode::Solo && r.mode == NativeMode::Solo) return;
    NativeModeSpec solo;
    const bool ok = native_mode_write(bin_dir, solo);
    native_resume_clear(coopplus_ini);
    log::warn("Co-op lobby: co-op is off (or this game build is not supported) and the native base was set to "
              "start as the {}: the next launch is Solo{}",
              native_mode_name(now), ok ? "" : " (the mode file could not be written)");
}

void lobby_tick(const LobbyInput& in) {
    const WorldsLobbyInfo w = worlds_lobby_info();
    const bool save_ready = !w.enabled || (w.active && !w.switching);
    enum { None, PressNew, PressPlay, GuestNew } todo = None;
    bool todo_restart = false;
    bool dev_choose = false;
    uint32_t guest_diff = kNormal;
    {
        std::lock_guard lock(g_m);
        if (in.at_title && !g_was_at_title) g_dismissed = false;  // back at the title: the menu again
        if (g_dev_recover_stage == 1 && in.host && in.at_title && in.connected) {
            if (!g_dev_title_since) g_dev_title_since = in.now_ms;
            else if (in.now_ms - g_dev_title_since > 25000) {
                g_dev_recover_stage = 2;
                dev_choose = true;
            }
        }
        if (g_native && !g_refused_seen && g_resume.mode != NativeMode::Solo) {
            if (const char* why = native_refused_reason()) {
                g_refused_seen = true;
                log::warn("Co-op lobby: the native base refused co-op for this launch ({}): playing solo, the next "
                          "launch is solo, the partner is told", why);
                native_back_to_solo(std::string("Co-op could not start on this PC (") + why +
                                    "). You are playing solo and your saves are safe. Restart the game to try again.");
                send({kMsgNativeRefused});
                reset_phase();
            }
        }
        g_was_at_title = in.at_title;
        // The host's field for the guest's far travel: said when it changes, again after a reconnect, looked at
        // every 3 s while both are in the world.
        if (g_native && in.host && in.connected && in.in_world && in.now_ms - g_field_key_at >= 3000) {
            g_field_key_at = in.now_ms;
            const uint32_t key = revive_own_field_key();
            if (key && key != g_field_key_sent) {
                g_field_key_sent = key;
                std::vector<uint8_t> m(5);
                m[0] = kMsgFieldKey;
                std::memcpy(m.data() + 1, &key, 4);
                send(std::move(m));
            }
        }
        if (!in.connected) g_field_key_sent = 0;
        // Our server stalled (the native's watch): the guest's far travel waits for it (kMsgServerBusy). Looked at
        // every 0.5 s while both are in the world.
        if (g_native && in.host && in.connected && in.in_world && in.now_ms - g_busy_at >= 500) {
            g_busy_at = in.now_ms;
            const uint32_t ms = revive_server_stalled_ms();
            if (ms ? (!g_busy_sent || in.now_ms - g_busy_sent_at >= 2000) : g_busy_sent) {
                g_busy_sent = ms != 0;
                g_busy_sent_at = in.now_ms;
                std::vector<uint8_t> m(5);
                m[0] = kMsgServerBusy;
                std::memcpy(m.data() + 1, &ms, 4);
                send(std::move(m));
            }
            // The guest's own last load on our server (its join trip waits for it).
            const int load = revive_user2_load_settled();
            if (load != g_load_sent || in.now_ms - g_load_sent_at >= 3000) {
                if (load != g_load_sent) {
                    log::info("Co-op lobby: the guest's own load on our server is {} (told it)",
                              load == 1 ? "done" : load == 0 ? "under way" : "not seen yet");
                }
                g_load_sent = load;
                g_load_sent_at = in.now_ms;
                send({kMsgGuestLoad, static_cast<uint8_t>(static_cast<int8_t>(load))});
            }
        }
        if (!in.connected) {
            g_busy_sent = false;
            g_load_sent = -2;
        }
        // T26: the host's death penalty in force (none while the money item is unknown: kDeathPenaltyItem 0).
        if (g_native && in.host && in.in_world) {
            int p = 0;
            if constexpr (kDeathPenaltyItem != 0) p = g_death_penalty_session.load() > 0 ? g_death_penalty_session.load() : 0;
            revive_set_death_penalty(p);
            if (in.connected && p != g_death_penalty_sent) {
                g_death_penalty_sent = p;
                send({kMsgDeathPenalty, static_cast<uint8_t>(p)});
            }
        }
        if (!in.connected) g_death_penalty_sent = -1;
        if (g_native && g_phase == Phase::GuestWait && g_play_since && in.connected && !in.in_world && !g_stuck_told &&
            in.now_ms - g_play_since > kStuckTellMs) {
            g_stuck_told = true;
            send({kMsgGuestStuck});
            log::warn("Co-op lobby: Play was pressed {} s ago and the host's world has not come: the host is told (a "
                      "second Start Co-op restarts both games)", (in.now_ms - g_play_since) / 1000);
        }
        if (!in.connected) {
            if (g_phase != Phase::Menu && g_phase != Phase::HostSetup) log::info("Co-op lobby: the party broke up");
            if (g_phase != Phase::HostSetup) reset_phase();
            g_partner_diff = g_sent_diff = kUnknown;
        }
        // Our run entered the world (a new character capture since the phase began): the lobby's work is done. The host
        // in its setup first tells the guest (HostSetup below).
        if (g_phase != Phase::Menu && g_phase != Phase::HostSetup && in.run_generation > g_gen_mark) reset_phase();
        g_in = in;
        if (g_native) {
            if (g_solo_restart_at && in.now_ms >= g_solo_restart_at) {
                g_solo_restart_at = 0;
                g_restart_why = "Start Solo after a co-op session";
                todo_restart = true;
            }
            if (g_phase == Phase::NativeRestart && g_restart_at && in.now_ms >= g_restart_at) {
                g_restart_at = 0;
                todo_restart = true;
            }
            if (g_resume.mode == NativeMode::Host && in.connected && !g_switch_sent) {
                // Back after the host's restart, the guest linked again: its turn.
                g_switch_sent = true;
                send({kMsgNative, g_resume.plan, 2});
                g_plan = static_cast<LobbyPlan>(g_resume.plan);
                log::info("Co-op lobby: back in co-op as the host; {}'s game restarts into co-op now", in.partner_name);
            }
            // gn1-gn3 (2026-11-11/12): a guest who has never played has no save. The base then has nothing to load for
            // it in the host's world and its game sits at the title's logo for ever behind "Waiting for Host" (a
            // New Game there does nothing: tried). So: say so. The host is told, this game restarts into solo by
            // itself and its title menu carries the instruction. Decided before "ready" is sent, so the host does
            // not load into its world alone. State 0 = the base has not looked yet: wait for it (10 s at most).
            if (g_resume.mode == NativeMode::Guest && in.connected && !g_guest_since) g_guest_since = in.now_ms;
            const int own_save = g_resume.mode == NativeMode::Guest && !g_ready_sent ? native_own_save_state() : 1;
            if (g_resume.mode == NativeMode::Guest && in.connected && !g_ready_sent && !g_nosave_seen && own_save == 2) {
                g_nosave_seen = true;
                log::warn("Co-op lobby: this player has no save of their own: co-op cannot start for them yet; the host "
                          "is told and this game restarts into solo with the instruction");
                native_back_to_solo(kNoSaveNote);
                WritePrivateProfileStringW(kNoteSection, kNoteKey, L"nosave", g_native_ini.c_str());
                reset_phase();
                g_nosave_since = g_nosave_next = in.now_ms;
            }
            // gn4 / gn5 (2026-11-12): the host was not told. The link sends queued messages only once it is "ready"
            // (about 14 s after the game starts); this game restarted after 4. So: the message goes out (again every
            // half second) once the link is ready, and the restart follows 2.5 s after the first one that could go
            // (45 s at most).
            if (g_nosave_seen && g_nosave_since && !g_solo_restart_at) {
                if (in.connected && coop_link_ready() && in.now_ms >= g_nosave_next) {
                    send({kMsgGuestNoSave});
                    g_nosave_next = in.now_ms + 500;
                    if (!g_nosave_first_sent) g_nosave_first_sent = in.now_ms;
                }
                if ((g_nosave_first_sent && in.now_ms - g_nosave_first_sent > 2500) || in.now_ms - g_nosave_since > 45000) {
                    g_nosave_since = 0;
                    g_solo_restart_at = in.now_ms + 300;
                    log::info("Co-op lobby: the host was sent the reason{}: restarting into solo",
                              g_nosave_first_sent ? "" : " (NOT: the link never became ready)");
                }
            }
            if (g_resume.mode == NativeMode::Guest && in.connected && !g_ready_sent && !g_nosave_seen &&
                (own_save != 0 || in.now_ms - g_guest_since > 10000)) {
                g_ready_sent = true;
                send({kMsgNativeReady});
                g_plan = static_cast<LobbyPlan>(g_resume.plan);
                g_phase = Phase::GuestWait;
                g_gen_mark = in.run_generation;
                log::info("Co-op lobby: back in co-op as the guest; the host starts the journey");
            }
            if (in.connected) g_resume_since = 0;  // the partner came back: a later Leave is not "did not come back"
            if (g_resume.mode != NativeMode::Solo && !in.connected && g_resume_since &&
                in.now_ms - g_resume_since > 5 * 60 * 1000 && g_native_note.empty()) {
                g_native_note = "Your friend did not come back. Restart the game to play solo.";
                NativeModeSpec solo;
                native_write_ok(solo);
                native_resume_clear(g_native_ini);
                log::warn("Co-op lobby: the partner did not come back in 5 minutes: the next launch is Solo");
            }
            if (g_resume.mode == NativeMode::Host && g_guest_ready && !g_auto_started && in.connected &&
                in.at_title && g_phase == Phase::Menu) {
                g_auto_started = true;
                if (g_dev_retry) {
                    g_dev_retry = 0;
                    dev_used(L"lobby_retry");
                    log::warn("Co-op lobby: [dev] lobby_retry: instead of starting, a second Start Co-op ({}): both "
                              "games restart again", plan_text(static_cast<LobbyPlan>(g_resume.plan)));
                    host_restart_into(static_cast<LobbyPlan>(g_resume.plan), "a second Start Co-op ([dev] lobby_retry)");
                } else {
                    g_phase = Phase::HostPrepare;
                    g_plan = static_cast<LobbyPlan>(g_resume.plan);
                    g_gen_mark = in.run_generation;
                    log::info("Co-op lobby: both games are in co-op: starting {}", plan_text(g_plan));
                }
            }
            // In the world: this launch's co-op is under way; the next launch is the player's own game again (the
            // native base read its ini at this start).
            if (g_resume.mode != NativeMode::Solo && in.in_world && !g_resume_cleared) {
                g_resume_cleared = true;
                NativeModeSpec solo;
                native_write_ok(solo);
                native_resume_clear(g_native_ini);
                log::info("Co-op lobby: in the shared world; the next launch is solo again");
                if (!in.host && in.connected) send({kMsgGuestIn});
            }
        }
        const uint32_t own = g_own_diff.load();
        if (in.connected && own != kUnknown && own != g_sent_diff) {
            std::vector<uint8_t> m{kMsgDifficulty, 0, 0, 0, 0};
            std::memcpy(m.data() + 1, &own, 4);
            send(std::move(m));
            g_sent_diff = own;
        }
        switch (g_phase) {
            case Phase::HostPrepare:
                // Ready when the co-op save the host chose is the one in use (a new one: its new game not begun yet).
                if (save_ready && in.at_title && (g_plan != LobbyPlan::NewSave || w.new_game_pending || g_native)) {
                    if (g_plan == LobbyPlan::NewSave || w.new_game_pending) {
                        g_phase = Phase::HostSetup;
                        g_gen_mark = in.run_generation;
                        todo = PressNew;
                        log::info("Co-op lobby: our co-op save is ready: New Game (the host picks the difficulty)");
                    } else if (g_native) {
                        // Shared world (2026-11-09, tcB174-B183): the host's game loads first and the guest's follows
                        // once the host is in the world, as in a normal join. Both pressing Play together let the
                        // guest's character enter while the host's client still loaded, and the host's load never
                        // finished (the NPC hold releasing the host's NPCs to user 2 meanwhile).
                        g_phase = Phase::HostSetup;
                        g_gen_mark = in.run_generation;
                        todo = PressPlay;
                        log::info("Co-op lobby: both games are ready: our game loads the shared world first; {}'s "
                                  "follows once we are in", in.partner_name);
                    } else {
                        g_phase = Phase::Starting;
                        g_go_at = in.now_ms + kCountdownMs;
                        std::vector<uint8_t> m{kMsgGo, 0, 0, 0};
                        const uint16_t ms = static_cast<uint16_t>(kCountdownMs);
                        std::memcpy(m.data() + 2, &ms, 2);
                        send(std::move(m));
                        log::info("Co-op lobby: both games start in {} ms", ms);
                    }
                }
                break;
            case Phase::HostSetup:
                // The host went through the game's own setup (agreement, difficulty): when its run enters the world, the
                // guest's game follows.
                if (in.run_generation > g_gen_mark && (!g_native || in.in_world)) {
                    send({kMsgGo, 1, 0, 0});
                    log::info("Co-op lobby: our run entered the world: the guest's game follows");
                    reset_phase();
                }
                break;
            case Phase::Starting:
                if (g_go_at && in.now_ms >= g_go_at) {
                    g_go_at = 0;
                    g_phase = Phase::Menu;
                    todo = PressPlay;
                }
                break;
            case Phase::GuestWait:
                if (g_go_at && in.now_ms >= g_go_at) {
                    g_go_at = 0;
                    todo = PressPlay;
                } else if (g_native && g_new_go_since && !g_new_started && in.at_title) {
                    g_new_started = true;
                    g_play_since = in.now_ms;
                    if (g_dev_skip_play) {
                        g_dev_skip_play = 0;
                        dev_used(L"lobby_skip_play");
                        log::warn("Co-op lobby: the host's world is up: [dev] lobby_skip_play: Play is NOT pressed "
                                  "(as when the host's game does not let us in)");
                    } else {
                        todo = PressPlay;
                        log::info("Co-op lobby: the host's world is up: Play (our character joins it)");
                    }
                } else if (g_new_go_since && !g_new_started && save_ready && in.at_title &&
                           (g_partner_diff != kUnknown || in.now_ms - g_new_go_since > kDifficultyWaitMs)) {
                    g_new_started = true;
                    guest_diff = g_partner_diff != kUnknown && g_partner_diff <= 2 ? g_partner_diff : kNormal;
                    todo = GuestNew;
                    log::info("Co-op lobby: the host's run started: our New Game on difficulty {}", guest_diff);
                }
                break;
            case Phase::Menu:
            case Phase::NativeRestart:
                break;
        }
    }
    if (todo_restart) {
        if (!native_restart_game(g_restart_why)) {
            std::lock_guard lock(g_m);
            g_native_note = "The game could not restart by itself: close it and start it again from Steam.";
            reset_phase();
        }
    }
    if (dev_choose) {
        log::warn("Co-op lobby: [dev] lobby_recover: back at the title with the friend in the party: Start Co-op, "
                  "Continue Our Co-op Save");
        lobby_choose(LobbyPlan::ContinueCoop);
    }
    if (todo == PressNew) worlds_lobby_press(true);
    if (todo == PressPlay) worlds_lobby_press(false);
    if (todo == GuestNew) worlds_lobby_guest_new(static_cast<int>(guest_diff));
}

LobbyView lobby_view() {
    const WorldsLobbyInfo w = worlds_lobby_info();
    std::lock_guard lock(g_m);
    LobbyView v;
    v.at_title = g_in.at_title;
    v.dismissed = g_in.at_title && g_dismissed;
    v.host = g_in.host;
    v.connected = g_in.connected;
    v.worlds_on = w.enabled;
    v.own_name = g_in.own_name.empty() ? "You" : g_in.own_name;
    v.partner_name = g_in.partner_name.empty() ? "your friend" : g_in.partner_name;
    v.can_continue = w.exists && w.has_saves && !w.new_game_pending;
    if (g_native) {
        // The native base keeps the co-op save (native_mode.h): this friend's folder exists = Continue.
        v.worlds_on = true;
        v.can_continue = native_coop_exists();
    }
    v.plan = g_plan;
    v.choosing = g_choosing;
    v.countdown = g_go_at ? static_cast<int>((g_go_at - std::min(g_go_at, now_ms()) + 999) / 1000) : -1;
    v.guest_wait = !g_in.host && g_phase == Phase::GuestWait;
    v.driving = w.switching;
    v.show = g_in.at_title && !g_dismissed && g_phase != Phase::HostSetup && !v.guest_wait;
    const std::string& f = v.partner_name;
    if (v.guest_wait && g_native && g_play_since && g_in.now_ms - g_play_since > kStuckLineMs) {
        const std::string who = f.empty() ? std::string("the host") : f;
        v.wait_line = (f.empty() ? std::string("The host") : f) + "'s game has not let you in yet.";
        v.wait_hint = "If this stays: ask " + who + " to open Menu > Co-op > Leave the session, then choose Start Co-op again.";
    } else if (v.guest_wait) {
        // "The start of the story" only when it is one (New Co-op Save, and the non-native flow's New Game): on
        // Continue / From my progress the guest joins the host's world where it is (read wrong on screenshots
        // through three checklist passes, 2026-11-12).
        v.wait_line = g_new_started ? (g_plan == LobbyPlan::NewSave || !g_native
                                           ? std::string("Joining the start of the story...")
                                           : "Joining " + (f.empty() ? std::string("the host") : f) + "'s world...")
                      : g_plan == LobbyPlan::NewSave
                          ? f + " is setting up the game. You join at the start of the story."
                          : g_native ? f + " is loading the shared world. You join right after."
                                     : f + " is getting ready. You both start together.";
    }
    // This game still runs in co-op mode (host or guest) but its session is over: solo needs a restart.
    v.solo_restarts = g_native && g_native_now != NativeMode::Solo && g_resume.mode == NativeMode::Solo;
    if (g_phase == Phase::NativeRestart) v.status = "Restarting into co-op...";
    if (g_solo_restart_at) v.status = "Restarting into solo...";
    if (v.status.empty() && g_native && g_resume.mode == NativeMode::Host && !g_guest_ready && !g_auto_started) {
        v.status = v.connected ? f + "'s game is restarting into co-op..." : "In co-op mode: waiting for " + f + "...";
    }
    if (!g_peer_problem.empty()) v.status = g_peer_problem;  // the friend cannot be played with: before anything else
    if (!v.status.empty()) {
    } else if (!g_native_note.empty()) {
        v.status = g_native_note;
    } else if (v.countdown >= 0) {
        v.status = "Both games start together...";
    } else if (g_phase == Phase::HostPrepare) {
        v.status = "Preparing your co-op save with " + f + "...";
    } else if (v.host) {
        v.status = v.connected ? f + " is in your party. Start Co-op when you are both ready."
                               : "Invite a friend to begin a co-op journey, or start solo.";
    } else {
        v.status = v.connected ? "You are in " + f + "'s party. " + f + " starts the journey."
                               : "Waiting for the host: accept their Steam invite, or use Join Game on them in Steam.";
    }
    return v;
}

void lobby_start_coop() {
    std::lock_guard lock(g_m);
    if (!g_in.host || !g_in.connected || g_phase != Phase::Menu) return;
    // x1-nosave (2026-11-12): after "your friend has no character yet" the card only repeated the round trip (both
    // games restart, the same refusal). The note under the menu stays; this game must restart into solo first.
    if (g_partner_nosave) return;
    g_choosing = true;
}

void lobby_choose(LobbyPlan plan) {
    {
        std::lock_guard lock(g_m);
        g_choosing = false;
        if (plan == LobbyPlan::None || !g_in.host || !g_in.connected) return;
    }
    if (g_native) {
        std::lock_guard lock(g_m);
        // This launch already ran its start (the plan went on, maybe into the world and back to the title): the
        // save folder, the base's session and the guest's game all belong to that start. Again from the beginning.
        const bool again = g_resume.mode == NativeMode::Host && g_auto_started;
        if (g_resume.mode == NativeMode::Host && !g_guest_ready && !again) {
            log::info("Co-op lobby: Start Co-op waits: {}'s game is not in co-op yet", g_in.partner_name);
            return;
        }
        if (g_resume.mode != NativeMode::Host || again) {
            if (host_restart_into(plan, again ? "the host starts co-op again" : "the host starts co-op")) {
                g_partner_stuck = false;
                log::info("Co-op lobby: the host chose {}{}: this game restarts into co-op first", plan_text(plan),
                          again ? " (a second start in this launch: both games restart again)" : "");
            }
            return;
        }
    }
    // The co-op save first (the network loop must not see the old one as ready), then the phase.
    std::string why;
    bool ok = true;
    if (plan == LobbyPlan::NewSave) ok = worlds_lobby_fresh(&why);
    else if (plan == LobbyPlan::FromSolo) ok = worlds_lobby_from_solo(&why);
    else worlds_lobby_continue();
    if (!ok) log::warn("Co-op lobby: the co-op save could not be prepared: {}", why);
    std::lock_guard lock(g_m);
    g_plan = plan;
    g_phase = Phase::HostPrepare;
    g_gen_mark = g_in.run_generation;
    send({kMsgPlan, static_cast<uint8_t>(plan)});
    if (plan == LobbyPlan::NewSave) send({kMsgFresh});
    log::info("Co-op lobby: the host chose {}", plan_text(plan));
}

void lobby_start_solo() {
    {
        std::lock_guard lock(g_m);
        if (g_native && g_native_now != NativeMode::Solo && g_resume.mode == NativeMode::Solo) {
            if (!g_solo_restart_at) {
                NativeModeSpec solo;
                native_write_ok(solo);
                g_solo_restart_at = now_ms() + kRestartDelayMs;
                log::info("Co-op lobby: Start Solo in a game still in co-op mode: it restarts into solo");
            }
            return;
        }
    }
    lobby_dismiss();
}

void lobby_dismiss() {
    std::lock_guard lock(g_m);
    if (g_native && g_native_now != NativeMode::Solo && g_resume.mode == NativeMode::Solo) return;  // Esc: stay
    g_dismissed = true;
    g_choosing = false;
    log::info("Co-op lobby: closed (the game's own title)");
}

void lobby_session_ended() {
    std::lock_guard lock(g_m);
    if (!g_native) return;
    g_resume_since = 0;
    if (g_in.host && g_in.connected) send({kMsgSessionEnded});  // a guest at the title stays in the party
    native_back_to_solo("The co-op session has ended.");
    g_partner_stuck = false;
    reset_phase();
    g_dismissed = false;
    log::info("Co-op lobby: the session ended by a Leave: the next launch is Solo");
}

// Host: the friend said it did not get in (and has not come since). A Leave then goes back to the title at once: there
// is no user 2 on our server to wait for.
bool lobby_partner_stuck() {
    std::lock_guard lock(g_m);
    return g_native && g_in.host && g_partner_stuck && g_in.connected;
}

// Guest: the host ended the session while this game is still at the title (it never got in, or the host left before
// our Play). Nothing of ours is in the host's world, so there is no goodbye to say and no reason to leave the party:
// the lobby goes back to its menu, the two stay together, and the host's next Start Co-op restarts both games (this
// game's next launch is solo until then). False = in the world: the caller does the full Leave.
bool bye_at_title_locked() {
    if (!g_native || g_in.host || g_in.in_world || !g_in.at_title) return false;
    const std::string who = g_in.partner_name.empty() ? std::string("The host") : g_in.partner_name;
    native_back_to_solo(who + " ended the session. You are still in the party: when they start co-op again, both "
                              "games restart.");
    reset_phase();
    g_dismissed = false;
    g_host_restarting = false;
    g_stuck_told = false;
    log::info("Co-op lobby: the host ended the session while we were at the title: back to the menu, still in the "
              "party; the next launch is solo");
    return true;
}
bool lobby_bye_at_title() {
    std::lock_guard lock(g_m);
    return bye_at_title_locked();
}

// dev: true once, when [dev] lobby_recover wants the host's Leave now.
// which: 1 = the mod's Leave the session; 2 = the game's own Return to Title (no goodbye, the lobby is not told: what
// a host does who uses the game's menu instead of ours).
bool dev_recover_due(int which) {
    if (g_dev_recover != which || g_dev_recover_stage != 0 || !g_partner_stuck || !g_in.host || !g_in.in_world ||
        now_ms() - g_stuck_at < 10000)
        return false;
    g_dev_recover_stage = 1;
    dev_used(L"lobby_recover");
    log::warn("Co-op lobby: [dev] lobby_recover={}: the friend did not get in: {} now", which,
              which == 1 ? "Leave the session" : "the game's own Return to Title");
    return true;
}
bool lobby_dev_take_leave() {
    std::lock_guard lock(g_m);
    return dev_recover_due(1);
}
bool lobby_dev_take_title() {
    std::lock_guard lock(g_m);
    return dev_recover_due(2);
}

// The handshake refused the friend (ClientSession::peer_problem; "" = fine again): the title menu says so.
void lobby_set_peer_problem(const std::string& problem) {
    std::lock_guard lock(g_m);
    if (problem == g_peer_problem) return;
    g_peer_problem = problem;
    if (!problem.empty()) log::warn("Co-op lobby: {}", problem);
}

void lobby_reopen() {
    std::lock_guard lock(g_m);
    g_dismissed = false;
}

std::vector<std::vector<uint8_t>> lobby_take_outgoing() {
    std::lock_guard lock(g_m);
    std::vector<std::vector<uint8_t>> out;
    out.swap(g_out);
    return out;
}

void lobby_on_message(const std::vector<uint8_t>& b) {
    if (b.empty()) return;
    bool fresh = false;
    {
        std::lock_guard lock(g_m);
        switch (b[0]) {
            case kMsgPlan:
                if (b.size() >= 2 && !g_in.host) {
                    reset_phase();
                    g_plan = static_cast<LobbyPlan>(b[1]);
                    g_phase = Phase::GuestWait;
                    g_gen_mark = g_in.run_generation;
                    log::info("Co-op lobby: the host chose {}: waiting for the host", plan_text(g_plan));
                }
                break;
            case kMsgGo:
                if (b.size() >= 4 && !g_in.host) {
                    if (b[1]) {
                        g_new_go_since = now_ms();
                        log::info("Co-op lobby: the host's run started");
                    } else {
                        uint16_t ms = 0;
                        std::memcpy(&ms, b.data() + 2, 2);
                        g_go_at = now_ms() + std::min<uint16_t>(ms, 10000);
                        log::info("Co-op lobby: the host starts in {} ms", ms);
                    }
                    if (g_phase != Phase::GuestWait) g_gen_mark = g_in.run_generation;
                    g_phase = Phase::GuestWait;
                }
                break;
            case kMsgNativeRefused:
                if (g_native) {  // also before our own restart (the host refused right after its restart)
                    log::warn("Co-op lobby: {}'s game could not start co-op (its save protection did not install): "
                              "the next launch is solo", g_in.partner_name);
                    native_back_to_solo(g_in.partner_name.empty() ? std::string("Your friend's game could not start co-op. Restart the game to play solo.")
                                        : g_in.partner_name + "'s game could not start co-op. Restart the game to play solo.");
                    reset_phase();
                }
                break;
            case kMsgGuestNoSave:
                if (g_native && g_in.host && !g_partner_nosave) {
                    g_partner_nosave = true;
                    const std::string who = g_in.partner_name.empty() ? std::string("Your friend") : g_in.partner_name;
                    log::warn("Co-op lobby: {} has no save of their own: co-op cannot start with them yet; the next "
                              "launch is solo", who);
                    native_back_to_solo(who + " has no character yet and must start a New Game alone first. Restart the "
                                        "game to play solo.");
                    reset_phase();
                }
                break;
            case kMsgFresh:
                fresh = !g_in.host && !g_native;
                break;
            case kMsgNative:
                if (b.size() >= 3 && !g_in.host && g_native) {
                    g_plan = static_cast<LobbyPlan>(b[1]);
                    if (b[2] == 1) {
                        reset_phase();
                        g_plan = static_cast<LobbyPlan>(b[1]);
                        g_phase = Phase::GuestWait;
                        g_gen_mark = g_in.run_generation;
                        g_host_restarting = true;
                        log::info("Co-op lobby: the host restarts into co-op; we follow when it is back");
                    } else if (b[2] == 2 && (g_resume.mode != NativeMode::Guest || g_host_restarting)) {
                        // Already a guest AND the host announced a restart during this launch: this game belongs to
                        // the host's earlier start (its title may still wait for that one's answer). Restart too.
                        // A guest that was started for THIS host launch never saw the "1": it stays.
                        g_host_restarting = false;
                        if (native_write(NativeMode::Guest, g_plan)) {
                            g_phase = Phase::NativeRestart;
                            g_restart_at = now_ms() + kRestartDelayMs;
                            g_restart_why = "joining the host's co-op world";
                            log::info("Co-op lobby: the host is back in co-op: this game restarts as its guest");
                        } else {
                            g_native_note = "Co-op could not be set up (see coopplus.log).";
                        }
                    }
                }
                break;
            case kMsgNativeReady:
                if (g_in.host && g_native) {
                    g_guest_ready = true;
                    log::info("Co-op lobby: {}'s game is in co-op as our guest", g_in.partner_name);
                }
                break;
            case kMsgFieldKey:
                if (b.size() >= 5 && !g_in.host) {
                    uint32_t key = 0;
                    std::memcpy(&key, b.data() + 1, 4);
                    revive_set_field_key(key);
                }
                break;
            case kMsgDeathPenalty:
                if (b.size() >= 2 && !g_in.host) revive_set_death_penalty(b[1]);
                break;
            case kMsgServerBusy:
                if (b.size() >= 5 && !g_in.host) {
                    uint32_t ms = 0;
                    std::memcpy(&ms, b.data() + 1, 4);
                    revive_set_host_server_busy(ms);
                }
                break;
            case kMsgGuestLoad:
                if (b.size() >= 2 && !g_in.host) revive_set_own_load_settled(static_cast<int8_t>(b[1]));
                break;
            case kMsgSessionEnded:
                if (!g_in.host) bye_at_title_locked();  // in the world: the activity goodbye does the full Leave
                break;
            case kMsgGuestIn:
                if (g_in.host && g_partner_stuck) {
                    g_partner_stuck = false;
                    log::info("Co-op lobby: {} got into our world after all: the card is down", g_in.partner_name);
                }
                break;
            case kMsgGuestStuck:
                if (g_native && g_in.host && !g_partner_stuck) {
                    g_partner_stuck = true;
                    g_stuck_at = now_ms();
                    log::warn("Co-op lobby: {}'s game pressed Play {} s ago and is still not in our world",
                              g_in.partner_name, kStuckTellMs / 1000);
                }
                break;
            case kMsgDifficulty:
                if (b.size() >= 5) {
                    std::memcpy(&g_partner_diff, b.data() + 1, 4);
                    log::info("Co-op lobby: {}'s difficulty is {}", g_in.partner_name, g_partner_diff);
                }
                break;
        }
    }
    if (fresh) {
        std::string why;
        if (!worlds_lobby_fresh(&why)) log::warn("Co-op lobby: the host's fresh save could not start here: {}", why);
    }
}

void lobby_observe_c2s(const uint8_t* packet, size_t size) {
    uint16_t op = g_diff_op.load(std::memory_order_relaxed);
    if (!op) {
        op = opcode_for("ChangeGameDifficultyReq", 0xFFFF);
        g_diff_op = op;
    }
    if (size < 9 || op == 0xFFFF || static_cast<uint16_t>(packet[0] | (packet[1] << 8)) != op) return;
    uint32_t d = 0;
    std::memcpy(&d, packet + 5, 4);
    if (d != g_own_diff.exchange(d)) log::info("Co-op lobby: our difficulty is {}", d);
}

std::string lobby_difficulty_card() {
    const uint32_t own = g_own_diff.load();
    std::lock_guard lock(g_m);
    // First: a friend who did not get in (the host plays on alone and would never know why).
    if (g_partner_stuck && g_in.host && g_in.connected && g_in.in_world) {
        const std::string who = g_in.partner_name.empty() ? std::string("Your friend") : g_in.partner_name;
        return who + " could not join your world\nMenu > Co-op > Leave the session, then choose Start Co-op again.";
    }
    if (!g_in.connected || !g_in.in_world || own == kUnknown || g_partner_diff == kUnknown || own == g_partner_diff) return {};
    static const char* const kNames[] = {"Easy", "Normal", "Hard"};
    const auto name = [](uint32_t d) { return d <= 2 ? std::string(kNames[d]) : std::format("difficulty {}", d + 1); };
    return std::format("Choose the same difficulty\nYou play on {} and {} on {}. Pick the same one in the game's "
                       "Settings so the fights are as hard for both of you.",
                       name(own), g_in.partner_name.empty() ? "your friend" : g_in.partner_name, name(g_partner_diff));
}

void lobby_set_shared_quest_credit(bool on) { g_shared_quest_credit = on; }
void lobby_set_death_penalty(int percent) {
    g_death_penalty = percent;
    int unset = -1;
    g_death_penalty_session.compare_exchange_strong(unset, percent);
}
void lobby_set_story_together(bool on) { g_story_together = on; }
void lobby_set_world_items_lootr(bool on) { g_world_items_lootr = on; }
bool lobby_native_guest() { return g_native && g_native_now == NativeMode::Guest; }

void lobby_dev(int skip_play, int retry, int recover) {
    g_dev_skip_play = skip_play;
    g_dev_retry = retry;
    g_dev_recover = recover;
    if (recover) log::warn("Lobby: [dev] lobby_recover={}: as the host, a stuck friend is answered with {} and a new Start Co-op",
                           recover, recover == 2 ? "the game's own Return to Title" : "a Leave");
    if (skip_play) log::warn("Lobby: [dev] lobby_skip_play=1: as the guest, Play is not pressed once");
    if (retry) log::warn("Lobby: [dev] lobby_retry=1: as the host, the first start is a second Start Co-op");
}

void lobby_set_native_extra(const std::string& kv) {
    g_native_extra = kv;
    if (!kv.empty()) log::info("Lobby: [dev] native_extra '{}' is added to the host's native ini", kv);
}

void lobby_set_native_record(bool on) {
    g_native_record = on;
    if (on) log::warn("Lobby: [dev] native_record=1: the native base records every packet to bin64 (research run)");
}

}  // namespace cdmp::net
