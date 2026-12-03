// Co-op+ (2026-11-11, build 1.0.0.3576): ai_handoff.h.
#include "mod/session2/ai_handoff.h"
#include "mod/session2/guest_s3.h"

#include "mod/session2/anti_grief.h"

#include <windows.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <format>
#include <unordered_map>
#include <vector>

#include "mod/game/actor_lookup.h"
#include "mod/log.h"
#include "mod/net/remote_puppet.h"
#include "mod/net/troc_sniffer.h"
#include "mod/session2/damage_range.h"
#include "mod/session2/lootr_logic.h"
#include "mod/session2/server.h"

namespace cdmp::session2 {
namespace {

enum class Mode : uint8_t { Off, Probe, On };
Mode g_mode = Mode::Off;
bool g_guest = false;
bool g_fight = false;  // the fight rule (ai_handoff.h)

constexpr uint32_t kHostCharacter = 0xA0100001;
constexpr uint16_t kOpChangeAiControlAck = 2296;
constexpr uint32_t kPrivateMagic = 0xC0DEA1C7;   // our 12-byte form of 2660: magic | actor key | new controller
constexpr uint32_t kTickEntry = 0xC0DE0008;      // trade_probe's entry for the server-thread check
constexpr uintptr_t kServerActorMgrSlot = 0x73F11E0;
constexpr uintptr_t kClientWorldSlot = 0x73F0CD0;
constexpr uintptr_t kFnPosition = 0x60C480;      // (transform comp, buf)
constexpr uintptr_t kFnAiSessionBump = 0x2D036A0, kFnMoveSessionBump = 0x2D04E70, kFnActionReset = 0x2367190;
constexpr uintptr_t kFnClientControlMode = 0x60EAF0;  // (client actor): recomputes the control mode byte actor+0xC8
constexpr float kSector = 0.015625f;             // 1 / 64 m
constexpr float kFarM = 60.0f, kNearM = 30.0f;   // controller farther than kFarM, another player within kNearM
constexpr int kNeedChecks = 2;                   // the same answer on two checks in a row (about 2 s)
constexpr int kMaxPerTick = 48;
constexpr float kFightM = 20.0f;                   // the fight rule: the fighter within 20 m of the NPC
constexpr uint64_t kFightRecentMs = 4000, kFightQuietMs = 6000, kFightCooldownMs = 10000;
// The gimmick rule (ai_handoff.h, 2026-12-03): its own mode, distances and pace.
Mode g_gim = Mode::Off;
// Out: the host farther than kGimFarM, the other player within kGimNearM (wider than the NPCs' 30 m: the dock's fish
// summoner fires when its controller's player ARRIVES in its area, so it must be the other player's before it gets
// there). Back: the host within kGimBackM (as wide, for the same reason on the host's side) and the other player
// farther than kGimFarM. The two never overlap (out needs the host beyond kGimFarM). Never a gimmick within kGimDockM
// of a player's character (docked to it: the rod, the grappling device), nor one that moved between the two checks
// (docked to a moving NPC or a cart).
constexpr float kGimFarM = 60.0f, kGimNearM = 50.0f, kGimBackM = 50.0f, kGimDockM = 4.0f, kGimStillM = 0.5f;
constexpr int kGimMaxPerTick = 32;
constexpr size_t kGimMovedMax = 4096;  // above this, entries no longer with the other player are pruned
std::atomic<uint64_t> c_gim_out{0}, c_gim_back{0}, c_gim_would{0}, c_gim_failed{0}, c_gim_swept{0}, c_gim_seen{0},
    c_gim_queue_full{0}, c_gim_moved_n{0};  // c_gim_moved_n: g_gim_moved's size (the map is the server thread's)

std::atomic<uint64_t> c_ticks{0}, c_npcs{0}, c_orphans{0}, c_handed{0}, c_would{0}, c_failed{0}, c_back{0};
std::atomic<uint64_t> c_client_took{0}, c_client_gave{0}, c_client_unknown{0}, c_client_dropped{0};
std::atomic<uint64_t> c_fight_out{0}, c_fight_back{0}, c_fight_seen{0};
// The departure sweep (2026-11-21): the far-controller rule is off in the release (mode 0) and the checks below run
// only while a second player is in the world, so an NPC the other player's game ran (a fight, a ride, a catch, a talk,
// or born near that player) when it LEFT (its goodbye under way, or its session gone: a lost link, a crash) or began
// a LOAD (fast travel, a respawn: its move phase in a real load) keeps a controller whose game no longer has it: it
// would stand still for the host. Then one server check gives every such NPC in the host's own 3x3 block of 64 m sectors (what the
// host's client surely has, ai_handoff.h) back to the host, kMaxPerTick a second; after a departure (not a load) a
// check every 10 s while the host is alone, at most 10 minutes, until none is left anywhere (the host may walk up to
// the others). Only the host's block: NPCs born under the other player at the destination of its load, given to a
// host whose game does not have them, would stand still for it when it arrives. The other rules never run while the
// other player is not in the world (as before the sweep).
std::atomic<bool> g_left_sweep{false}, g_left_watch{false};
std::atomic<uint64_t> c_left_back{0}, c_left_sweeps{0}, c_left_failed{0};
std::atomic<uint32_t> g_local_user{0};
// The ride rule's table (ai_handoff_note_ride): (mount key << 32) | rider key, 0 = free. Lock-free, any thread.
constexpr size_t kRides = 8;
std::array<std::atomic<uint64_t>, kRides> g_rides{};
std::atomic<uint64_t> c_ride_noted{0}, c_ride_out{0}, c_ride_full{0};
uint32_t ridden_by(uint32_t mount_key) noexcept {
    for (const auto& r : g_rides) {
        const uint64_t v = r.load(std::memory_order_relaxed);
        if (v && static_cast<uint32_t>(v >> 32) == mount_key) return static_cast<uint32_t>(v);
    }
    return 0;
}
// The catch rule's table (ai_handoff_note_catch): (NPC key << 32) | catcher key, and when it was noted (ms).
// Borque 18 Nov (host log): interactions 0xF42BE / 0xF42CD on small animals, accepted for user 2, the animal's AI
// still on the host 1-1.5 s later.
constexpr uint32_t kCatchInteractions[] = {0xF42BE, 0xF42CD};
constexpr uint64_t kCatchMs = 30000;
std::array<std::atomic<uint64_t>, kRides> g_catches{}, g_catch_ms{};
std::atomic<uint64_t> c_catch_noted{0}, c_catch_out{0}, c_catch_full{0};
// The talk rule's table (ai_handoff_note_catch, the interactions that are not catches): (NPC key << 32) | talker key,
// when it was noted (ms), and the controller the NPC had before the talker's game took it (0 = not handed yet).
constexpr uint64_t kTalkGraceMs = 4000, kTalkMaxMs = 600000;
constexpr float kTalkEndM = 6.0f;  // the talker this far from the NPC (after the grace): the talk is over
std::array<std::atomic<uint64_t>, kRides> g_talks{}, g_talk_ms{};
std::array<std::atomic<uint32_t>, kRides> g_talk_from{};
std::atomic<uint64_t> c_talk_noted{0}, c_talk_out{0}, c_talk_back{0}, c_talk_ended{0}, c_talk_full{0}, c_talk_skip{0};
std::atomic<bool> g_talk_on{true};
size_t talk_slot(uint32_t npc_key) noexcept {
    for (size_t i = 0; i < kRides; ++i) {
        const uint64_t v = g_talks[i].load(std::memory_order_acquire);
        if (v && static_cast<uint32_t>(v >> 32) == npc_key) return i;
    }
    return kRides;
}
// The gimmick USE rule (ai_handoff.h, 2026-12-03, [session2] gimmick_use): a world gimmick the other player's
// interaction was accepted on runs on that player's game while it stays beside it. A table as the talk rule's (the
// same notes, ai_handoff_note_catch): (key << 32) | the user's character key, and when it was noted (ms); the server
// check drops the keys that are not world gimmicks (the NPC talks). Lock-free, any thread.
std::atomic<bool> g_gim_use{false};
constexpr uint64_t kGimUseGraceMs = 4000, kGimUseMaxMs = 600000;
constexpr float kGimUseEndM = 8.0f;  // the player this far from the gimmick (after the grace): the use is over
std::array<std::atomic<uint64_t>, kRides> g_guse{}, g_guse_ms{};
std::atomic<uint64_t> c_guse_noted{0}, c_guse_out{0}, c_guse_back{0}, c_guse_ended{0}, c_guse_full{0}, c_guse_kept{0},
    c_guse_far{0};
// The HOST's own accepted interactions (2026-12-03 review of the use rule): a world gimmick one of the rules gave to the
// other player's game goes back to the host's at the next check when the host uses it (else the host's own frame-event
// runner refuses the host's use: the same bug on the host's side). Gimmick keys, 0 = free; any thread.
std::array<std::atomic<uint32_t>, kRides> g_huse{};
std::atomic<uint64_t> c_huse_noted{0}, c_huse_back{0}, c_huse_full{0}, c_kept_back{0};
bool gim_rules_on() noexcept { return g_gim != Mode::Off || g_gim_use.load(std::memory_order_relaxed); }
void guse_clear() noexcept {
    for (auto& s : g_guse) s.store(0, std::memory_order_relaxed);
}
// The minigame rule's table (ai_handoff_note_minigame): (opponent key << 32) | player key, 0 = free.
std::array<std::atomic<uint64_t>, kRides> g_games{};
// 2026-11-22 (pp45 armwrest: the HOST's game crashed, exe+0x8257C6 reading 0x116, 0.5 s after the hand-over): the
// opponent was handed to the other player's game 89 ms after the server spawned it, before its action layer was set
// up (HorseDiag: a0 / a8 / cur / play all false); cs95b / cs103 handed it over after 744 / 634 ms and never crashed.
// The hand-over now waits until the opponent has existed kGameSettleMs (the match's intro runs ~10 s before the grip,
// so the opponent is still on the other player's game well before the match). The table's other uses (keeping the
// NPC out of the other rules) start at once.
constexpr uint64_t kGameSettleMs = 1500;
std::array<std::atomic<uint64_t>, kRides> g_game_ms{};
std::atomic<uint64_t> c_game_noted{0}, c_game_out{0}, c_game_full{0}, c_game_off{0}, c_game_waited{0};
std::atomic<bool> g_game_on{true};
uint32_t played_by(uint32_t npc_key) noexcept {
    for (const auto& g : g_games) {
        const uint64_t v = g.load(std::memory_order_relaxed);
        if (v && static_cast<uint32_t>(v >> 32) == npc_key) return static_cast<uint32_t>(v);
    }
    return 0;
}
// The player whose minigame opponent this NPC is, once the NPC has existed kGameSettleMs; else 0.
uint32_t played_settled(uint32_t npc_key, uint64_t now) noexcept {
    for (size_t i = 0; i < kRides; ++i) {
        const uint64_t v = g_games[i].load(std::memory_order_acquire);
        if (!v || static_cast<uint32_t>(v >> 32) != npc_key) continue;
        if (now - g_game_ms[i].load(std::memory_order_relaxed) < kGameSettleMs) {
            c_game_waited.fetch_add(1, std::memory_order_relaxed);
            return 0;
        }
        return static_cast<uint32_t>(v);
    }
    return 0;
}
// Passengers (ai_handoff_note_passenger): (vehicle key << 32) | rider key, 0 = free.
std::array<std::atomic<uint64_t>, kRides> g_passengers{};
std::atomic<uint64_t> c_pass_noted{0}, c_pass_skip{0}, c_pass_full{0};
uint32_t passenger_vehicle(uint32_t rider_key) noexcept {
    for (const auto& p : g_passengers) {
        const uint64_t v = p.load(std::memory_order_relaxed);
        if (v && static_cast<uint32_t>(v) == rider_key) return static_cast<uint32_t>(v >> 32);
    }
    return 0;
}
void drop_passenger(uint32_t rider_key) noexcept {
    for (auto& p : g_passengers) {
        uint64_t v = p.load(std::memory_order_relaxed);
        if (v && static_cast<uint32_t>(v) == rider_key) p.compare_exchange_strong(v, 0);
    }
}
constexpr float kPassengerM = 6.0f;  // a seated passenger is within this of its vehicle's origin
uint32_t caught_by(uint32_t npc_key, uint64_t now) noexcept {
    for (size_t i = 0; i < kRides; ++i) {
        const uint64_t v = g_catches[i].load(std::memory_order_acquire);
        if (v && static_cast<uint32_t>(v >> 32) == npc_key && now - g_catch_ms[i].load(std::memory_order_relaxed) < kCatchMs)
            return static_cast<uint32_t>(v);
    }
    return 0;
}

// The departure sweep: the other player's entries in the ride / catch / passenger tables (their low 32 bits are the
// player's character key). A load or a departure ends a ride, a catch and a seat, and a stale ride entry would hand a
// mount nobody rides to its game again when it comes back with the same key. Talks are left to the talk rule (its
// "the talker left" / "walked off" ends them, and after a short load the talk's NPC can still go back). Any thread.
int forget_other_player() noexcept {
    int n = 0;
    for (size_t i = 0; i < kRides; ++i) {
        uint64_t v = g_rides[i].load(std::memory_order_acquire);
        if (v && static_cast<uint32_t>(v) != kHostCharacter && g_rides[i].compare_exchange_strong(v, 0)) ++n;
        v = g_catches[i].load(std::memory_order_acquire);
        if (v && static_cast<uint32_t>(v) != kHostCharacter && g_catches[i].compare_exchange_strong(v, 0)) ++n;
        v = g_passengers[i].load(std::memory_order_acquire);
        if (v && static_cast<uint32_t>(v) != kHostCharacter && g_passengers[i].compare_exchange_strong(v, 0)) ++n;
        v = g_games[i].load(std::memory_order_acquire);
        if (v && static_cast<uint32_t>(v) != kHostCharacter && g_games[i].compare_exchange_strong(v, 0)) ++n;
    }
    return n;
}

struct PlayerAt {
    uint32_t key = 0, user = 0;
    int sx = 0, sz = 0;
    float x = 0, y = 0, z = 0;
};
// Facts for the log (2026-11-11: the sector rule was a guess; what do the NPCs around the second player look like on
// the server): the NPCs nearest to one player.
struct Near {
    uint32_t key = 0, ctrl = 0;
    uint8_t type = 0, dead = 0;
    float d_here = 0, d_host = 0, x = 0, z = 0;
};
struct Cand {
    uintptr_t actor = 0;
    uint32_t key = 0, from = 0, to = 0;
    uint8_t type = 0;
    float x = 0, z = 0;
};
// The fight rule's view of an NPC near a player: who drives it, how far the host and the other player are.
struct Fight {
    uintptr_t actor = 0;
    uint32_t key = 0, ctrl = 0, other_user = 0;
    uint8_t type = 0;
    float x = 0, z = 0, d_host = 1e9f, d_other = 1e9f;
};

int sector(float v) { return static_cast<int>(std::floor(v * kSector)); }

bool actor_xyz(uintptr_t base, uintptr_t actor, float& x, float& y, float& z) noexcept {
    const uintptr_t comps = *reinterpret_cast<uintptr_t*>(actor + 0x68);
    const uintptr_t ts = comps ? *reinterpret_cast<uintptr_t*>(comps + 0x1A0) : 0;
    if (!ts) return false;
    alignas(16) uint8_t buf[0x80] = {};
    reinterpret_cast<void* (__fastcall*)(uintptr_t, void*)>(base + kFnPosition)(ts, buf);
    const float* f = reinterpret_cast<const float*>(buf);
    x = f[0] + 1000.0f * static_cast<float>(*reinterpret_cast<int16_t*>(buf + 0xC));
    y = f[1];
    z = f[2] + 1000.0f * static_cast<float>(*reinterpret_cast<int16_t*>(buf + 0xE));
    return true;
}

bool actor_xz(uintptr_t base, uintptr_t actor, float& x, float& z) noexcept {
    const uintptr_t comps = *reinterpret_cast<uintptr_t*>(actor + 0x68);
    const uintptr_t ts = comps ? *reinterpret_cast<uintptr_t*>(comps + 0x1A0) : 0;
    if (!ts) return false;
    alignas(16) uint8_t buf[0x80] = {};
    reinterpret_cast<void* (__fastcall*)(uintptr_t, void*)>(base + kFnPosition)(ts, buf);
    const float* f = reinterpret_cast<const float*>(buf);
    x = f[0] + 1000.0f * static_cast<float>(*reinterpret_cast<int16_t*>(buf + 0xC));
    z = f[2] + 1000.0f * static_cast<float>(*reinterpret_cast<int16_t*>(buf + 0xE));
    return true;
}

// The departure sweep's list: NPCs (0xB, no owner user, a controller that is not `host_user`), with what the AI restart
// needs. Plain data only (SEH).
struct Left {
    uintptr_t actor = 0;
    uint32_t key = 0, ctrl = 0;
    float d = 0;  // from the host's character
};
int scan_left(uint32_t host_user, float hx, float hz, int hsx, int hsz, Left* out, int cap, int& n_far,
              bool& ok) noexcept {
    int n = 0;
    n_far = 0;
    ok = true;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    __try {
        const uintptr_t slot = *reinterpret_cast<uintptr_t*>(base + kServerActorMgrSlot);
        const uintptr_t sam = slot ? *reinterpret_cast<uintptr_t*>(slot) : 0;
        const uint32_t cnt = sam ? *reinterpret_cast<uint32_t*>(sam + 0x9C) : 0;
        const uintptr_t arr = sam ? *reinterpret_cast<uintptr_t*>(sam + 0xB0) : 0;
        if (!sam || !arr || cnt > 200000) {
            ok = false;  // no list to judge by: the watch goes on
            return 0;
        }
        for (uint32_t i = 0; i < cnt && n < cap; ++i) {
            const uintptr_t e = *reinterpret_cast<uintptr_t*>(arr + 8ull * i);
            const uintptr_t actor = e ? *reinterpret_cast<uintptr_t*>(e + 8) : 0;
            if (!actor) continue;
            const uint32_t key = *reinterpret_cast<uint32_t*>(actor + 0x60);
            if ((key >> 28) != 0xB || *reinterpret_cast<uintptr_t*>(actor + 0xA0)) continue;
            const uint32_t ctrl = *reinterpret_cast<uint32_t*>(actor + 0x90);
            if (!ctrl || ctrl == host_user) continue;
            const uintptr_t info = *reinterpret_cast<uintptr_t*>(actor + 0x88);
            const uint8_t type = info ? *reinterpret_cast<uint8_t*>(info + 1) : 0;
            if (type != 3 && type != 4 && type != 5 && type != 6 && type != 8 && type != 9) continue;
            const uintptr_t comps = *reinterpret_cast<uintptr_t*>(actor + 0x68);
            if (!comps) continue;
            const uintptr_t status = *reinterpret_cast<uintptr_t*>(comps + 0x20);
            const uintptr_t aic = *reinterpret_cast<uintptr_t*>(comps + 0x40);
            const uintptr_t ai = *reinterpret_cast<uintptr_t*>(comps + 0x58);
            const uintptr_t mv = *reinterpret_cast<uintptr_t*>(comps + 0x1A0);
            if (!status || !aic || !ai || !mv || !*reinterpret_cast<uintptr_t*>(aic + 0x40)) continue;
            if (*reinterpret_cast<uint8_t*>(status + 0x293)) continue;  // a dead body
            float x = 0, z = 0;
            if (!actor_xz(base, actor, x, z)) continue;
            const int sx = sector(x), sz = sector(z);
            if (sx < hsx - 1 || sx > hsx + 1 || sz < hsz - 1 || sz > hsz + 1) {
                ++n_far;
                continue;
            }
            const float d = std::sqrt((x - hx) * (x - hx) + (z - hz) * (z - hz));
            out[n++] = Left{actor, key, ctrl, d};
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;  // a partial list: the watch must not end on it
        return n;
    }
    return n;
}

// The server's actor list: the players (out) and every NPC nobody who controls it can see while another player can.
// Plain data only (SEH). Returns the number of candidates; n_players and n_npcs are filled.
int scan(PlayerAt* pl, int pl_cap, int& n_players, Cand* out, int cap, int& n_npcs, int& n_orphans, Fight* fout,
         int fcap, int& n_fight) noexcept {
    int n = 0;
    n_players = n_npcs = n_orphans = n_fight = 0;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    __try {
        const uintptr_t slot = *reinterpret_cast<uintptr_t*>(base + kServerActorMgrSlot);
        const uintptr_t sam = slot ? *reinterpret_cast<uintptr_t*>(slot) : 0;
        if (!sam) return 0;
        const uint32_t cnt = *reinterpret_cast<uint32_t*>(sam + 0x9C);
        const uintptr_t arr = *reinterpret_cast<uintptr_t*>(sam + 0xB0);
        if (!arr || cnt > 200000) return 0;
        for (uint32_t i = 0; i < cnt && n_players < pl_cap; ++i) {  // pass 1: the users' characters
            const uintptr_t e = *reinterpret_cast<uintptr_t*>(arr + 8ull * i);
            const uintptr_t actor = e ? *reinterpret_cast<uintptr_t*>(e + 8) : 0;
            if (!actor) continue;
            const uint32_t key = *reinterpret_cast<uint32_t*>(actor + 0x60);
            const uintptr_t user = *reinterpret_cast<uintptr_t*>(actor + 0xA0);
            if ((key >> 28) != 0xA || !user) continue;
            float x = 0, y = 0, z = 0;
            if (!actor_xyz(base, actor, x, y, z)) continue;
            PlayerAt p;
            p.key = key;
            p.user = *reinterpret_cast<uint32_t*>(user + 0x60);
            p.sx = sector(x);
            p.sz = sector(z);
            p.x = x;
            p.y = y;
            p.z = z;
            if (p.user) pl[n_players++] = p;
        }
        if (n_players < 2) return 0;
        for (uint32_t i = 0; i < cnt; ++i) {  // pass 2: the NPCs
            const uintptr_t e = *reinterpret_cast<uintptr_t*>(arr + 8ull * i);
            const uintptr_t actor = e ? *reinterpret_cast<uintptr_t*>(e + 8) : 0;
            if (!actor) continue;
            const uint32_t key = *reinterpret_cast<uint32_t*>(actor + 0x60);
            if ((key >> 28) != 0xB || *reinterpret_cast<uintptr_t*>(actor + 0xA0)) continue;  // an NPC nobody owns
            const uint32_t ctrl = *reinterpret_cast<uint32_t*>(actor + 0x90);
            if (!ctrl) continue;
            const uintptr_t info = *reinterpret_cast<uintptr_t*>(actor + 0x88);
            const uint8_t type = info ? *reinterpret_cast<uint8_t*>(info + 1) : 0;
            // the kinds the game's own AI restart accepts, without players (1) and gimmicks (7)
            if (type != 3 && type != 4 && type != 5 && type != 6 && type != 8 && type != 9) continue;
            const uintptr_t comps = *reinterpret_cast<uintptr_t*>(actor + 0x68);
            if (!comps) continue;
            const uintptr_t status = *reinterpret_cast<uintptr_t*>(comps + 0x20);
            const uintptr_t aic = *reinterpret_cast<uintptr_t*>(comps + 0x40);
            const uintptr_t ai = *reinterpret_cast<uintptr_t*>(comps + 0x58);
            const uintptr_t mv = *reinterpret_cast<uintptr_t*>(comps + 0x1A0);
            // everything the restart steps touch must be there; not a dead body
            if (!status || !aic || !ai || !mv || !*reinterpret_cast<uintptr_t*>(aic + 0x40)) continue;
            if (*reinterpret_cast<uint8_t*>(status + 0x293)) continue;
            float x = 0, z = 0;
            if (!actor_xz(base, actor, x, z)) continue;
            ++n_npcs;
            if (n_fight < fcap) {  // the fight rule (ai_handoff.h): every NPC with a player within kFightM
                Fight f;
                for (int k = 0; k < n_players; ++k) {
                    const float d = std::sqrt((x - pl[k].x) * (x - pl[k].x) + (z - pl[k].z) * (z - pl[k].z));
                    if (pl[k].key == kHostCharacter) {
                        f.d_host = d;
                    } else if (d < f.d_other) {
                        f.d_other = d;
                        f.other_user = pl[k].user;
                    }
                }
                if ((f.d_host <= kFightM || f.d_other <= kFightM) && f.other_user) {
                    f.actor = actor;
                    f.key = key;
                    f.ctrl = ctrl;
                    f.type = type;
                    f.x = x;
                    f.z = z;
                    fout[n_fight++] = f;
                }
            }
            // ff4 (2026-11-11): the sector rule was wrong as a test of "driven": the host's client still moves NPCs two
            // sectors (105-119 m) away. What matters to players is WHO the NPC's AI plays against: it runs on the
            // controller's client, around that client's own character. So: the controller's character is far from
            // the NPC (more than kFarM) and another player's is close (within kNearM). The gap between the two
            // distances keeps an NPC from going back and forth.
            int a = -1, b = -1;
            float best = kNearM;
            for (int k = 0; k < n_players; ++k) {
                const float d = std::sqrt((x - pl[k].x) * (x - pl[k].x) + (z - pl[k].z) * (z - pl[k].z));
                if (pl[k].user == ctrl) {
                    a = d <= kFarM ? k : -2;  // -2: the controller is here but far
                } else if (d <= best) {
                    best = d;
                    b = k;
                }
            }
            if (a >= 0 || b < 0 || n >= cap) continue;  // its controller is near enough, or nobody else is close
            ++n_orphans;
            Cand c;
            c.actor = actor;
            c.key = key;
            c.from = ctrl;
            c.to = pl[b].user;
            c.type = type;
            c.x = x;
            c.z = z;
            out[n++] = c;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return n;
    }
    return n;
}

// The `cap` NPCs (no owner user) nearest to (x, z), nearest first. Plain data only (SEH).
int nearest(float px, float pz, float hx, float hz, Near* out, int cap) noexcept {
    int n = 0;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    __try {
        const uintptr_t slot = *reinterpret_cast<uintptr_t*>(base + kServerActorMgrSlot);
        const uintptr_t sam = slot ? *reinterpret_cast<uintptr_t*>(slot) : 0;
        if (!sam) return 0;
        const uint32_t cnt = *reinterpret_cast<uint32_t*>(sam + 0x9C);
        const uintptr_t arr = *reinterpret_cast<uintptr_t*>(sam + 0xB0);
        if (!arr || cnt > 200000) return 0;
        for (uint32_t i = 0; i < cnt; ++i) {
            const uintptr_t e = *reinterpret_cast<uintptr_t*>(arr + 8ull * i);
            const uintptr_t actor = e ? *reinterpret_cast<uintptr_t*>(e + 8) : 0;
            if (!actor) continue;
            const uint32_t key = *reinterpret_cast<uint32_t*>(actor + 0x60);
            if ((key >> 28) != 0xB || *reinterpret_cast<uintptr_t*>(actor + 0xA0)) continue;
            const uintptr_t info = *reinterpret_cast<uintptr_t*>(actor + 0x88);
            const uint8_t type = info ? *reinterpret_cast<uint8_t*>(info + 1) : 0;
            if (type == 7 || type == 0) continue;  // gimmicks
            float x = 0, z = 0;
            if (!actor_xz(base, actor, x, z)) continue;
            Near r;
            r.key = key;
            r.ctrl = *reinterpret_cast<uint32_t*>(actor + 0x90);
            r.type = type;
            const uintptr_t comps = *reinterpret_cast<uintptr_t*>(actor + 0x68);
            const uintptr_t status = comps ? *reinterpret_cast<uintptr_t*>(comps + 0x20) : 0;
            r.dead = status ? *reinterpret_cast<uint8_t*>(status + 0x293) : 2;
            r.x = x;
            r.z = z;
            r.d_here = std::sqrt((x - px) * (x - px) + (z - pz) * (z - pz));
            r.d_host = std::sqrt((x - hx) * (x - hx) + (z - hz) * (z - hz));
            int at = n < cap ? n : cap - 1;  // insertion sort by d_here, the farthest falls out
            if (n == cap && r.d_here >= out[cap - 1].d_here) continue;
            while (at > 0 && out[at - 1].d_here > r.d_here) {
                out[at] = out[at - 1];
                --at;
            }
            out[at] = r;
            if (n < cap) ++n;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return n;
    }
    return n;
}

// The gimmick rule's view of a world gimmick (type 7, no owner user): who drives it, how far the host and the nearest
// other player are.
struct Gim {
    uintptr_t actor = 0;
    uint32_t key = 0, ctrl = 0, other_user = 0;
    float d_host = 1e9f, d_other = 1e9f, x = 0, z = 0;
};
// The world gimmicks the rule may move: within kGimNearM of a player that is not the host's, or within kGimBackM of the
// host's character with another controller. Plain data only (SEH). pl: the players from scan().
int scan_gimmicks(const PlayerAt* pl, int n_players, Gim* out, int cap) noexcept {
    int n = 0;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    __try {
        const uintptr_t slot = *reinterpret_cast<uintptr_t*>(base + kServerActorMgrSlot);
        const uintptr_t sam = slot ? *reinterpret_cast<uintptr_t*>(slot) : 0;
        if (!sam) return 0;
        const uint32_t cnt = *reinterpret_cast<uint32_t*>(sam + 0x9C);
        const uintptr_t arr = *reinterpret_cast<uintptr_t*>(sam + 0xB0);
        if (!arr || cnt > 200000) return 0;
        for (uint32_t i = 0; i < cnt && n < cap; ++i) {
            const uintptr_t e = *reinterpret_cast<uintptr_t*>(arr + 8ull * i);
            const uintptr_t actor = e ? *reinterpret_cast<uintptr_t*>(e + 8) : 0;
            if (!actor) continue;
            const uint32_t key = *reinterpret_cast<uint32_t*>(actor + 0x60);
            if ((key >> 28) != 0xB || *reinterpret_cast<uintptr_t*>(actor + 0xA0)) continue;
            const uint32_t ctrl = *reinterpret_cast<uint32_t*>(actor + 0x90);
            if (!ctrl) continue;
            const uintptr_t info = *reinterpret_cast<uintptr_t*>(actor + 0x88);
            if (!info || *reinterpret_cast<uint8_t*>(info + 1) != 7) continue;
            float x = 0, z = 0;
            if (!actor_xz(base, actor, x, z)) continue;  // lootr's chest scan reads gimmicks' positions the same way
            Gim g;
            uint32_t host_u = 0;
            for (int k = 0; k < n_players; ++k) {
                const float d = std::sqrt((x - pl[k].x) * (x - pl[k].x) + (z - pl[k].z) * (z - pl[k].z));
                if (pl[k].key == kHostCharacter) {
                    g.d_host = d;
                    host_u = pl[k].user;
                } else if (d < g.d_other) {
                    g.d_other = d;
                    g.other_user = pl[k].user;
                }
            }
            if (!g.other_user || !host_u) continue;
            if (g.d_other > kGimNearM && !(ctrl != host_u && g.d_host <= kGimBackM)) continue;
            // A gimmick at a player's character is most likely docked to it (the rod, the grappling device: their
            // controller follows the character's own rules, notes_gimmick_handoff.md 4.1.5): never this rule's. (Only
            // the way out needs it: a gimmick goes back only from g_gim_moved, which never takes one.)
            if (ctrl == host_u && g.d_other < kGimDockM) continue;
            g.actor = actor;
            g.key = key;
            g.ctrl = ctrl;
            g.x = x;
            g.z = z;
            out[n++] = g;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return n;
    }
    return n;
}
// The gimmicks this rule gave to another game, by key, with that game's user. Server thread only.
std::unordered_map<uint32_t, uint32_t> g_gim_moved;
// The rule's candidates between checks: where it goes, checks in a row, and where the gimmick was at the first one.
// Server thread only; cleared whenever the rules stop (the other player not in the world), as the NPC rule's.
struct GimPend {
    uint32_t to = 0;
    int checks = 0;
    float x = 0, z = 0;
};
std::unordered_map<uint32_t, GimPend> g_gim_pend;
// The departure sweep's gimmick part: every world gimmick (type 7, no owner user) whose controller is not `host_user`.
// The caller keeps only the ones in g_gim_moved (this rule's own). Plain data only (SEH).
int scan_gimmicks_not_host(uint32_t host_user, Gim* out, int cap) noexcept {
    int n = 0;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    __try {
        const uintptr_t slot = *reinterpret_cast<uintptr_t*>(base + kServerActorMgrSlot);
        const uintptr_t sam = slot ? *reinterpret_cast<uintptr_t*>(slot) : 0;
        if (!sam) return 0;
        const uint32_t cnt = *reinterpret_cast<uint32_t*>(sam + 0x9C);
        const uintptr_t arr = *reinterpret_cast<uintptr_t*>(sam + 0xB0);
        if (!arr || cnt > 200000) return 0;
        for (uint32_t i = 0; i < cnt && n < cap; ++i) {
            const uintptr_t e = *reinterpret_cast<uintptr_t*>(arr + 8ull * i);
            const uintptr_t actor = e ? *reinterpret_cast<uintptr_t*>(e + 8) : 0;
            if (!actor) continue;
            const uint32_t key = *reinterpret_cast<uint32_t*>(actor + 0x60);
            if ((key >> 28) != 0xB || *reinterpret_cast<uintptr_t*>(actor + 0xA0)) continue;
            const uint32_t ctrl = *reinterpret_cast<uint32_t*>(actor + 0x90);
            if (!ctrl || ctrl == host_user) continue;
            const uintptr_t info = *reinterpret_cast<uintptr_t*>(actor + 0x88);
            if (!info || *reinterpret_cast<uint8_t*>(info + 1) != 7) continue;
            Gim g;
            g.actor = actor;
            g.key = key;
            g.ctrl = ctrl;
            out[n++] = g;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return n;
    }
    return n;
}
// The use rule's lookup: the world gimmick (type 7, no owner user) with this key on the host's server, with where it is.
// False: none (an NPC's key, or gone). Plain data only (SEH).
bool find_gimmick(uint32_t want, Gim& g) noexcept {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    __try {
        const uintptr_t slot = *reinterpret_cast<uintptr_t*>(base + kServerActorMgrSlot);
        const uintptr_t sam = slot ? *reinterpret_cast<uintptr_t*>(slot) : 0;
        if (!sam) return false;
        const uint32_t cnt = *reinterpret_cast<uint32_t*>(sam + 0x9C);
        const uintptr_t arr = *reinterpret_cast<uintptr_t*>(sam + 0xB0);
        if (!arr || cnt > 200000) return false;
        for (uint32_t i = 0; i < cnt; ++i) {
            const uintptr_t e = *reinterpret_cast<uintptr_t*>(arr + 8ull * i);
            const uintptr_t actor = e ? *reinterpret_cast<uintptr_t*>(e + 8) : 0;
            if (!actor || *reinterpret_cast<uint32_t*>(actor + 0x60) != want) continue;
            if (*reinterpret_cast<uintptr_t*>(actor + 0xA0)) return false;
            const uintptr_t info = *reinterpret_cast<uintptr_t*>(actor + 0x88);
            if (!info || *reinterpret_cast<uint8_t*>(info + 1) != 7) return false;
            float x = 0, z = 0;
            if (!actor_xz(base, actor, x, z)) return false;
            g.actor = actor;
            g.key = want;
            g.ctrl = *reinterpret_cast<uint32_t*>(actor + 0x90);
            g.x = x;
            g.z = z;
            return g.ctrl != 0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return false;
}
// A gimmick's hand-over on the server: the controller key only (notes_gimmick_handoff.md section 1.2: the AI restart
// steps read components a gimmick may lack, and its client part does nothing for type 7).
bool hand_gimmick(uintptr_t actor, uint32_t key, uint32_t from, uint32_t to) noexcept {
    __try {
        if (*reinterpret_cast<uint32_t*>(actor + 0x60) != key || *reinterpret_cast<uint32_t*>(actor + 0x90) != from ||
            *reinterpret_cast<uintptr_t*>(actor + 0xA0))
            return false;
        const uintptr_t info = *reinterpret_cast<uintptr_t*>(actor + 0x88);
        if (!info || *reinterpret_cast<uint8_t*>(info + 1) != 7) return false;
        *reinterpret_cast<uint32_t*>(actor + 0x90) = to;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The hand-over on the server: the controller key, then the game's own restart steps (as its own request handler
// 0x2F52C.. runs them: both session bumps, then the action reset). No = not done (the actor changed since the scan, or
// a fault before the key was written: nothing changed); Done; Faulted = the key is written but a restart step faulted.
// Brycecco + Arcticwolf 2026-11-25 (614591d0, two PCs): the talk rule's hand-over of NPC 0xB0101FAE, in the other
// player's interaction 0xF4263, faulted in the action reset (its inner 0x229D960 read the AI's action object again
// after the reset's first steps and called through a stale one: exe+0x6287580, data, executed). The SEH caught it, and
// the old "false" told nobody: the server had a controller neither game knew of (the old one's packets refused by
// the bumped sessions: the NPC stands still). A Faulted hand-over is told like a done one.
enum class Handed { No, Done, Faulted };
thread_local uintptr_t t_fault_at = 0;  // the last fault's address (hand_over, this thread)
int fault_filter(EXCEPTION_POINTERS* ep) noexcept {
    t_fault_at = ep && ep->ExceptionRecord ? reinterpret_cast<uintptr_t>(ep->ExceptionRecord->ExceptionAddress) : 0;
    return EXCEPTION_EXECUTE_HANDLER;
}
Handed hand_over(uintptr_t actor, uint32_t key, uint32_t from, uint32_t to) noexcept {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    volatile bool written = false;
    __try {
        // still the same actor in the same state (the scan was a moment ago, on this thread)
        if (*reinterpret_cast<uint32_t*>(actor + 0x60) != key || *reinterpret_cast<uint32_t*>(actor + 0x90) != from ||
            *reinterpret_cast<uintptr_t*>(actor + 0xA0))
            return Handed::No;
        *reinterpret_cast<uint32_t*>(actor + 0x90) = to;
        written = true;
        reinterpret_cast<void (__fastcall*)(uintptr_t)>(base + kFnAiSessionBump)(actor);
        reinterpret_cast<void (__fastcall*)(uintptr_t)>(base + kFnMoveSessionBump)(actor);
        const uintptr_t comps = *reinterpret_cast<uintptr_t*>(actor + 0x68);
        const uintptr_t ai = comps ? *reinterpret_cast<uintptr_t*>(comps + 0x58) : 0;
        int out = 0;
        if (ai) reinterpret_cast<void (__fastcall*)(uintptr_t, int*)>(base + kFnActionReset)(ai, &out);
        return Handed::Done;
    } __except (fault_filter(GetExceptionInformation())) {
        return written ? Handed::Faulted : Handed::No;
    }
}

// A Faulted hand-over (above): said (the first 20, then every 100th) with where it faulted; counted.
std::atomic<uint64_t> c_restart_faults{0};
void note_restart_fault(const char* rule, uint32_t key, uint32_t from, uint32_t to) {
    const uint64_t n = c_restart_faults.fetch_add(1) + 1;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const uintptr_t at = t_fault_at;
    if (n <= 20 || n % 100 == 0)
        log::warn("AiHandoff: {}NPC 0x{:08X}: the game's AI restart faulted at {} after the control change (0x{:08X} -> "
                  "0x{:08X}); both games are told the new controller all the same ({} so far)", rule, key,
                  at >= base && at - base < 0x10000000 ? std::format("exe+0x{:X}", at - base) : std::format("0x{:X}", at),
                  from, to, n);
}

// A server packet for one user's client: the host's own client through the injection queue (delivered on its packet
// thread), the second user's through the extra-packet queue of its session.
// False: the second user's outgoing queue was over half its budget and the packet was not queued (the gimmick rule
// undoes its server write then; the NPC rules have always ignored it).
bool tell(uint32_t user, uint32_t host_user, std::span<const uint8_t> payload) {
    if (user == host_user) {
        net::puppet_inject_s2c(kOpChangeAiControlAck, std::vector<uint8_t>(payload.begin(), payload.end()), 0);
        return true;
    }
    const std::vector<uint8_t> p = lrl::make(kOpChangeAiControlAck, payload);
    return server_push_extra(p);
}

uint32_t local_user_key() noexcept {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    __try {
        const uintptr_t ws = *reinterpret_cast<uintptr_t*>(base + kClientWorldSlot);
        const uintptr_t mgr = ws ? *reinterpret_cast<uintptr_t*>(ws + 0x30) : 0;
        const uintptr_t me = mgr ? *reinterpret_cast<uintptr_t*>(mgr + 0x50) : 0;
        return me ? *reinterpret_cast<uint32_t*>(me + 0x90) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

// The client part: 1 = we took control, 2 = we noted another controller, 0 = a fault.
int client_apply(uintptr_t actor, uint32_t key, uint32_t now_ctrl, uint32_t me) noexcept {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    __try {
        if (*reinterpret_cast<uint32_t*>(actor + 0x60) != key) return 0;
        *reinterpret_cast<uint32_t*>(actor + 0x90) = now_ctrl;
        if (now_ctrl != me) return 2;  // our AI task drops it by itself on its next run
        reinterpret_cast<void (__fastcall*)(uintptr_t)>(base + kFnClientControlMode)(actor);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

}  // namespace

void ai_handoff_start(std::string_view mode, bool guest, bool fight) {
    g_mode = mode == "1" ? Mode::On : mode == "probe" ? Mode::Probe : Mode::Off;
    g_guest = guest;
    g_fight = fight && !guest;
    if (g_fight)
        log::info("AiHandoff: the fight rule is ON (ai_handoff_fight=1): an enemy the other player fights (hit in the "
                  "last 4 s, the host not for 6 s, that player within 20 m and nearer) runs on that player's game; "
                  "the same back for the host; one hand-over per enemy in 10 s");
    log::info("AiHandoff {} (ai_handoff={}{}): {}", g_mode == Mode::On ? "ON" : g_mode == Mode::Probe ? "probe" : "off",
              mode, guest ? ", guest" : "",
              g_mode == Mode::Off ? "an NPC keeps the controller it was born with"
              : guest             ? "this client takes over an NPC's AI when the host's server says so"
                                  : "an NPC whose controller's player is more than 60 m away goes to a player within 30 m "
                                    "of it (two checks in a row)");
}

void ai_handoff_tick() noexcept {
    if ((g_mode == Mode::Off && !damage_range_on() && !g_fight && !gim_rules_on()) || g_guest) return;
    try {
        static uint64_t next = 0, next_state = 0, next_watch = 0, watch_until = 0;
        static bool in = false, was_present = false, was_loading = false, host_in = false, departed = false,
                    in_since = false;
        const uint64_t now = GetTickCount64();
        // The other player's state, four times a second (each read takes a lock and a copy in server.cpp).
        if (now >= next_state) {
            next_state = now + 250;
            // One phase read: "in the world" (server_user2_in_world's test), the load and the goodbye all from it.
            const MovePhase ph = server_user2_phase().phase();
            const bool present = server_user2_present();
            const bool logout = server_logout_requested();
            in = present && !logout && ph == MovePhase::Stable;
            // A real load: past the move's 2549 (move_phase_loading; a move can stop before it, and the phase is not
            // Stable at times with both players in the world, cs8a).
            const bool loading = present && move_phase_loading(ph);
            // Its goodbye under way (asked, or the host's for a lost link: the final save, then the 2001). A crash
            // reaches this ~10 s after the link went quiet, the session's end 15 s later.
            const bool leaving = present && logout;
            uintptr_t host = 0;
            host_in = server_host_user(host) && host;
            if (in || (!was_present && present)) departed = false;  // in the world again, or a new session
            if (in) in_since = true;
            const bool rules = g_mode != Mode::Off || g_fight || g_gim == Mode::On || g_gim_use;  // hand-overs: the sweep
            if (rules && !departed && !in && ((was_present && !present) || leaving)) {
                departed = true;
                in_since = false;
                // Gone: its ride / catch / passenger entries first, then a server check, then the watch.
                if (const int f = forget_other_player())
                    log::info("AiHandoff: the other player left: {} ride / catch / passenger entr{} of its forgotten", f,
                              f == 1 ? "y" : "ies");
                g_left_sweep.store(true);
                g_left_watch.store(true);
                next_watch = now + 10000;
                watch_until = now + 600000;
            } else if (rules && loading && !was_loading && in_since) {
                // A load (fast travel, a respawn): a load ends a ride, a catch and a seat too; one check, no watch.
                in_since = false;
                if (const int f = forget_other_player())
                    log::info("AiHandoff: the other player is loading: {} ride / catch / passenger entr{} of its "
                              "forgotten", f, f == 1 ? "y" : "ies");
                g_left_sweep.store(true);
            }
            was_loading = loading;
            if (in) {
                g_left_sweep.store(false);  // back in the world: its game runs its NPCs again
                g_left_watch.store(false);
            } else if (g_left_watch.load() && now >= next_watch) {
                next_watch = now + 10000;
                if ((present && !leaving) || !host_in || now >= watch_until) {
                    g_left_watch.store(false);  // came back, or the host left its world too, or 10 minutes
                } else {
                    g_left_sweep.store(true);
                }
            }
            was_present = present;
        }
        if (now < next || (!in && !(g_left_sweep.load() && host_in))) return;
        next = now + 1000;
        std::vector<uint8_t> pl(30, 0);  // the host's own trade request with our entry: the server thread runs the check
        std::memcpy(&pl[14], &kHostCharacter, 4);
        std::memcpy(&pl[18], &kHostCharacter, 4);
        std::memcpy(&pl[26], &kTickEntry, 4);
        net::sniffer_inject_c2s(lrl::make(2238, pl, 0x00));
    } catch (...) {
    }
}

void ai_handoff_server_tick() noexcept {
    if ((g_mode == Mode::Off && !damage_range_on() && !g_fight && !gim_rules_on()) || g_guest) return;
    try {
        static std::unordered_map<uint32_t, std::pair<uint32_t, int>> pending;  // actor key -> (to, checks in a row)
        static std::unordered_map<uint32_t, uint32_t> born;                     // actor key -> its first controller
        PlayerAt pl[4];
        static Cand cand[512];
        static Fight fights[256];
        static std::unordered_map<uint32_t, uint64_t> moved;  // actor key -> when it was last handed over (ms)
        const bool sweep_now = g_left_sweep.exchange(false);  // taken here: no early return below leaves it set
        int n_players = 0, n_npcs = 0, n_orphans = 0, n_fight = 0;
        const int n_all = scan(pl, 4, n_players, cand, 512, n_npcs, n_orphans, fights, 256, n_fight);
        const int n = g_mode == Mode::Off ? 0 : n_all;  // the distance rule only with ai_handoff = probe / 1
        {  // damage_range.h: where the users' characters are now
            float xyz[4 * 3];
            for (int k = 0; k < n_players && k < 4; ++k) {
                xyz[k * 3] = pl[k].x;
                xyz[k * 3 + 1] = pl[k].y;
                xyz[k * 3 + 2] = pl[k].z;
            }
            damage_range_players(xyz, n_players);
        }
        if (g_mode == Mode::Off && !g_fight && !gim_rules_on()) return;
        c_ticks.fetch_add(1);
        c_npcs.store(static_cast<uint64_t>(n_npcs));
        c_orphans.store(static_cast<uint64_t>(n_orphans));
        uint32_t host_user = 0;
        for (int k = 0; k < n_players; ++k) {
            if (pl[k].key == kHostCharacter) host_user = pl[k].user;
        }
        const bool user2_in = server_user2_in_world();
        if (sweep_now && !host_user && !user2_in) g_left_sweep.store(true);  // the host's own load: the next check
        if (sweep_now && host_user && !user2_in) {
            float hx = 0, hz = 0;
            int hsx = 0, hsz = 0;
            for (int k = 0; k < n_players; ++k) {
                if (pl[k].key == kHostCharacter) {
                    hx = pl[k].x;
                    hz = pl[k].z;
                    hsx = pl[k].sx;
                    hsz = pl[k].sz;
                }
            }
            static Left left[512];
            int n_far = 0;
            bool ok = true;
            // The NPC part only with an NPC rule on (the gimmick rule alone must not start the NPC restarts).
            const int m = g_mode != Mode::Off || g_fight ? scan_left(host_user, hx, hz, hsx, hsz, left, 512, n_far, ok) : 0;
            int back = 0, failed = 0;
            std::string keys;  // the first few, for the log
            for (int i = 0; i < m && back < kMaxPerTick; ++i) {
                const Handed hv = hand_over(left[i].actor, left[i].key, left[i].ctrl, host_user);
                if (hv == Handed::No) {
                    ++failed;
                    continue;
                }
                if (hv == Handed::Faulted) note_restart_fault("departure sweep: ", left[i].key, left[i].ctrl, host_user);
                if (++back <= 8)
                    keys += std::format(" 0x{:08X} (from 0x{:08X}, {:.0f} m)", left[i].key, left[i].ctrl, left[i].d);
                uint8_t priv[12];
                std::memcpy(priv, &kPrivateMagic, 4);
                std::memcpy(priv + 4, &left[i].key, 4);
                std::memcpy(priv + 8, &host_user, 4);
                uint8_t real[4];
                std::memcpy(real, &left[i].key, 4);
                // A player still listed (during its load) notes the new controller, as with the other rules.
                for (int k = 0; k < n_players; ++k) {
                    if (pl[k].user != host_user) tell(pl[k].user, host_user, priv);
                }
                tell(host_user, host_user, priv);
                tell(host_user, host_user, real);
                moved[left[i].key] = GetTickCount64();
            }
            if (m > back + failed) g_left_sweep.store(true);  // the rest at the next check (a second)
            if (ok && m == 0 && n_far == 0) g_left_watch.store(false);  // none anywhere: no more checks
            const uint64_t sw = c_left_sweeps.fetch_add(1) + 1;
            c_left_back.fetch_add(static_cast<uint64_t>(back));
            c_left_failed.fetch_add(static_cast<uint64_t>(failed));
            if (back || sw <= 3 || (failed && sw % 30 == 0))
                log::info("AiHandoff: departure sweep {}: the other player is not in the world; {} NPC(s) another game ran "
                          "back to the host's game ({} found in the host's 3x3 sectors, {} did not go through, {} farther "
                          "wait for the host to come near){}{}", sw, back, m, failed, n_far,
                          ok && m == 0 && n_far == 0 ? "; none left" : ok ? "" : "; the scan faulted",
                          keys.empty() ? "" : ":" + keys);
            // The gimmick rule's part: every gimmick it gave to the other game goes back to the host's, wherever it is
            // (the server runs a gimmick for whoever its controller is; with that game gone it would run for nobody).
            if (!g_gim_moved.empty()) {
                constexpr int kCap = 2048;
                static Gim gm[kCap];
                static int only_failed = 0;  // sweeps in a row where every write failed (a stuck entry stops re-arming)
                const int gn = scan_gimmicks_not_host(host_user, gm, kCap);
                int gb = 0, gleft = 0, gfail = 0;
                // Ours and still with the other game after this sweep (not reached, or the write failed). Entries the
                // scan did not find (unloaded from the server, or another controller now) are dropped, unless the scan
                // was cut at its cap.
                std::unordered_map<uint32_t, uint32_t> keep;
                if (gn >= kCap) keep = g_gim_moved;
                for (int i = 0; i < gn; ++i) {
                    const auto it = g_gim_moved.find(gm[i].key);
                    if (it == g_gim_moved.end() || it->second != gm[i].ctrl) continue;
                    if (gb >= kGimMaxPerTick) {
                        ++gleft;
                        keep[it->first] = it->second;
                        continue;
                    }
                    if (!hand_gimmick(gm[i].actor, gm[i].key, gm[i].ctrl, host_user)) {
                        ++gfail;
                        keep[it->first] = it->second;
                        continue;
                    }
                    ++gb;
                    keep.erase(it->first);
                    uint8_t priv[12];
                    std::memcpy(priv, &kPrivateMagic, 4);
                    std::memcpy(priv + 4, &gm[i].key, 4);
                    std::memcpy(priv + 8, &host_user, 4);
                    for (int k = 0; k < n_players; ++k) {
                        if (pl[k].user != host_user) (void)tell(pl[k].user, host_user, priv);  // a loading player
                    }
                    tell(host_user, host_user, priv);  // the private notice only: never the game's own 2660 for a gimmick
                }
                g_gim_moved.swap(keep);
                c_gim_moved_n.store(g_gim_moved.size());
                only_failed = gfail && !gb && !gleft ? only_failed + 1 : 0;
                if (gleft || (gfail && only_failed < 5)) g_left_sweep.store(true);
                c_gim_swept.fetch_add(static_cast<uint64_t>(gb));
                if (gb || gleft || gfail)
                    log::info("AiHandoff: departure sweep: {} gimmick(s) the other player's game ran back to the host's "
                              "game{}{}", gb, gleft ? std::format(" ({} at the next check)", gleft) : std::string(),
                              gfail ? std::format(" ({} writes failed, kept)", gfail) : std::string());
            }
        }
        // (The use rule's notes are NOT cleared here (2026-12-03 review): a passing state would drop the entry of a
        // gimmick already on the other player's game; the use loop's own "over" path drops them after a leave.)
        if (!user2_in) {  // the rules below only while the other player is in the world (as before the sweep)
            pending.clear();
            g_gim_pend.clear();
            return;
        }
        if (n_players < 2 || !host_user) {
            pending.clear();
            g_gim_pend.clear();
            return;
        }
        // Facts, every 10 s (the first 40 times): the 10 NPCs nearest to the other player, as the server has them.
        static uint64_t next_dump = 0;
        static int dumps = 0;
        if (const uint64_t now = GetTickCount64(); g_mode != Mode::Off && now >= next_dump && dumps < 40) {
            next_dump = now + 10000;
            ++dumps;
            float hx = 0, hz = 0;
            for (int k = 0; k < n_players; ++k) {
                if (pl[k].key == kHostCharacter) {
                    hx = pl[k].x;
                    hz = pl[k].z;
                }
            }
            for (int k = 0; k < n_players; ++k) {
                if (pl[k].key == kHostCharacter) continue;
                Near rows[10];
                const int m = nearest(pl[k].x, pl[k].z, hx, hz, rows, 10);
                std::string line;
                for (int i = 0; i < m; ++i)
                    line += std::format(" | 0x{:08X} t{} ctrl 0x{:08X}{} {:.0f} m (host {:.0f} m) at ({:.1f}, {:.1f})",
                                        rows[i].key, rows[i].type, rows[i].ctrl, rows[i].dead ? " DEAD" : "",
                                        rows[i].d_here, rows[i].d_host, rows[i].x, rows[i].z);
                log::info("AiHandoff facts: player 0x{:08X} (user 0x{:08X}) at ({:.1f}, {:.1f}) sector ({}, {}), the host at "
                          "({:.1f}, {:.1f}) sector ({}, {}), host user 0x{:08X}; nearest NPCs:{}",
                          pl[k].key, pl[k].user, pl[k].x, pl[k].z, pl[k].sx, pl[k].sz, hx, hz, sector(hx), sector(hz),
                          host_user, line);
            }
        }
        std::unordered_map<uint32_t, std::pair<uint32_t, int>> still;
        int done = 0;
        for (int i = 0; i < n; ++i) {
            const Cand& c = cand[i];
            int checks = 1;
            if (const auto it = pending.find(c.key); it != pending.end() && it->second.first == c.to)
                checks = it->second.second + 1;
            if (checks < kNeedChecks || done >= kMaxPerTick) {
                still[c.key] = {c.to, checks};
                continue;
            }
            if (g_mode == Mode::Probe) {
                const uint64_t w = c_would.fetch_add(1) + 1;
                if (w <= 40 || w % 200 == 0)
                    log::info("AiHandoff: [would] NPC 0x{:08X} (type {}) at ({:.0f}, {:.0f}): controller 0x{:08X} is far, "
                              "0x{:08X} is close ({} so far)", c.key, c.type, c.x, c.z, c.from, c.to, w);
                still[c.key] = {c.to, checks};  // counted once per stretch
                still[c.key].second = -100000;
                continue;
            }
            const Handed hv = hand_over(c.actor, c.key, c.from, c.to);
            if (hv == Handed::No) {
                const uint64_t f = c_failed.fetch_add(1) + 1;
                if (f <= 10) log::warn("AiHandoff: NPC 0x{:08X}: the hand-over did not go through (state changed or a fault)", c.key);
                continue;
            }
            if (hv == Handed::Faulted) note_restart_fault("", c.key, c.from, c.to);
            ++done;
            moved[c.key] = GetTickCount64();
            uint8_t priv[12];
            std::memcpy(priv, &kPrivateMagic, 4);
            std::memcpy(priv + 4, &c.key, 4);
            std::memcpy(priv + 8, &c.to, 4);
            uint8_t real[4];
            std::memcpy(real, &c.key, 4);
            // The old controller's client (if it still has the actor) only notes the new one; the new controller's
            // takes over, then gets the game's own notice (action reset, "OnAi").
            for (int k = 0; k < n_players; ++k) {
                if (pl[k].user != c.to) tell(pl[k].user, host_user, priv);
            }
            tell(c.to, host_user, priv);
            tell(c.to, host_user, real);
            const auto [b, first] = born.try_emplace(c.key, c.from);
            const bool back = !first && b->second == c.to;
            if (back) c_back.fetch_add(1);
            const uint64_t h = c_handed.fetch_add(1) + 1;
            if (h <= 60 || h % 100 == 0)
                log::info("AiHandoff: NPC 0x{:08X} (type {}) at ({:.0f}, {:.0f}): controller 0x{:08X} -> 0x{:08X}{} ({} so far)",
                          c.key, c.type, c.x, c.z, c.from, c.to,
                          back ? " (back to its first controller)" : c.to == host_user ? " (the host)" : " (the other player)", h);
        }
        pending.swap(still);
        if (born.size() > 20000) born.clear();
        // The ride rule (ai_handoff.h, 2026-11-18): a ridden NPC runs on its rider's game.
        {
            const uint64_t now = GetTickCount64();
            for (int i = 0; i < n_fight && done < kMaxPerTick; ++i) {
                const Fight& f = fights[i];
                uint32_t rider = ridden_by(f.key);
                const bool caught = !rider && (rider = caught_by(f.key, now)) != 0;
                const bool played = !rider && (rider = played_settled(f.key, now)) != 0;  // the minigame rule
                if (!rider) continue;
                uint32_t to = 0;
                for (int k = 0; k < n_players; ++k) {
                    if (pl[k].key == rider) to = pl[k].user;
                }
                if (!to || to == f.ctrl) continue;
                const Handed hv = hand_over(f.actor, f.key, f.ctrl, to);
                if (hv == Handed::No) {
                    const uint64_t fl = c_failed.fetch_add(1) + 1;
                    if (fl <= 10) log::warn("AiHandoff: ride rule: NPC 0x{:08X}: the hand-over did not go through", f.key);
                    continue;
                }
                if (hv == Handed::Faulted) note_restart_fault("ride rule: ", f.key, f.ctrl, to);
                ++done;
                moved[f.key] = now;
                uint8_t priv[12];
                std::memcpy(priv, &kPrivateMagic, 4);
                std::memcpy(priv + 4, &f.key, 4);
                std::memcpy(priv + 8, &to, 4);
                uint8_t real[4];
                std::memcpy(real, &f.key, 4);
                for (int k = 0; k < n_players; ++k) {
                    if (pl[k].user != to) tell(pl[k].user, host_user, priv);
                }
                tell(to, host_user, priv);
                tell(to, host_user, real);
                const uint64_t h = (caught ? c_catch_out : played ? c_game_out : c_ride_out).fetch_add(1) + 1;
                if (h <= 60 || h % 100 == 0)
                    log::info("AiHandoff: {} rule: NPC 0x{:08X} (type {}) {} 0x{:08X} -> its game (0x{:08X} -> "
                              "0x{:08X}; {} so far)", caught ? "catch" : played ? "minigame" : "ride", f.key, f.type,
                              caught ? "caught by" : played ? "the minigame opponent of" : "ridden by", rider, f.ctrl, to, h);
            }
        }
        // The talk rule (ai_handoff.h, 2026-11-21): a person the other player talks to runs on the talker's game.
        {
            const uint64_t now = GetTickCount64();
            // A talk whose NPC is no longer within kFightM of any player (both walked off) is over: dropped, the NPC
            // stays where it is (the far-controller rule above looks after it).
            for (size_t s = 0; s < kRides; ++s) {
                uint64_t v = g_talks[s].load(std::memory_order_acquire);
                if (!v || now - g_talk_ms[s].load(std::memory_order_relaxed) < kTalkGraceMs) continue;
                bool seen = false;
                for (int i = 0; i < n_fight && !seen; ++i) seen = fights[i].key == static_cast<uint32_t>(v >> 32);
                if (!seen && g_talks[s].compare_exchange_strong(v, 0)) {
                    g_talk_from[s].store(0, std::memory_order_relaxed);
                    c_talk_ended.fetch_add(1);
                }
            }
            for (int i = 0; i < n_fight && done < kMaxPerTick; ++i) {
                const Fight& f = fights[i];
                const size_t s = talk_slot(f.key);
                if (s == kRides) continue;
                const uint64_t v = g_talks[s].load(std::memory_order_acquire);
                const uint32_t talker = static_cast<uint32_t>(v);
                const uint64_t age = now - g_talk_ms[s].load(std::memory_order_relaxed);
                uint32_t talker_user = 0;
                float d = 1e9f;
                for (int k = 0; k < n_players; ++k) {
                    if (pl[k].key != talker) continue;
                    talker_user = pl[k].user;
                    d = std::sqrt((f.x - pl[k].x) * (f.x - pl[k].x) + (f.z - pl[k].z) * (f.z - pl[k].z));
                }
                const bool over = !talker_user || age >= kTalkMaxMs || (age >= kTalkGraceMs && d > kTalkEndM) ||
                                  ridden_by(f.key) || caught_by(f.key, now);
                const uint32_t from = g_talk_from[s].load(std::memory_order_relaxed);
                uint32_t to = 0;
                if (over) {
                    uint64_t want = v;
                    if (!g_talks[s].compare_exchange_strong(want, 0)) continue;
                    g_talk_from[s].store(0, std::memory_order_relaxed);
                    c_talk_ended.fetch_add(1);
                    // Back to the game that ran it before, if that player is still in the world and the talker's game
                    // has it now (a ride / catch / fight rule may have moved it since).
                    bool from_here = false;
                    float d_from = 1e9f;
                    for (int k = 0; k < n_players; ++k) {
                        if (pl[k].user != from) continue;
                        from_here = true;
                        d_from = std::sqrt((f.x - pl[k].x) * (f.x - pl[k].x) + (f.z - pl[k].z) * (f.z - pl[k].z));
                    }
                    const bool from_far = from_here && d_from > kFarM;
                    if (!from || !from_here || f.ctrl != talker_user || from == f.ctrl || from_far) {
                        log::info("AiHandoff: talk rule: the talk with NPC 0x{:08X} is over ({}); it stays with 0x{:08X}{}",
                                  f.key, !talker_user ? "the talker left" : age >= kTalkMaxMs ? "10 min" :
                                  d > kTalkEndM ? "the talker walked off" : "ridden / caught", f.ctrl,
                                  from_far ? std::format(" (the game that ran it before is {:.0f} m away)", d_from)
                                           : std::string());
                        continue;
                    }
                    to = from;
                } else {
                    if (f.type != 3) {  // a person (or an animal) only
                        uint64_t want = v;
                        g_talks[s].compare_exchange_strong(want, 0);
                        c_talk_skip.fetch_add(1);
                        continue;
                    }
                    if (f.ctrl == talker_user) continue;  // its game has it already
                    if (!from) g_talk_from[s].store(f.ctrl, std::memory_order_relaxed);
                    to = talker_user;
                }
                const Handed hv = hand_over(f.actor, f.key, f.ctrl, to);
                if (hv == Handed::No) {
                    const uint64_t fl = c_failed.fetch_add(1) + 1;
                    if (fl <= 10) log::warn("AiHandoff: talk rule: NPC 0x{:08X}: the hand-over did not go through", f.key);
                    continue;
                }
                if (hv == Handed::Faulted) note_restart_fault("talk rule: ", f.key, f.ctrl, to);
                ++done;
                moved[f.key] = now;
                uint8_t priv[12];
                std::memcpy(priv, &kPrivateMagic, 4);
                std::memcpy(priv + 4, &f.key, 4);
                std::memcpy(priv + 8, &to, 4);
                uint8_t real[4];
                std::memcpy(real, &f.key, 4);
                for (int k = 0; k < n_players; ++k) {
                    if (pl[k].user != to) tell(pl[k].user, host_user, priv);
                }
                tell(to, host_user, priv);
                tell(to, host_user, real);
                const uint64_t h = (over ? c_talk_back : c_talk_out).fetch_add(1) + 1;
                if (h <= 60 || h % 100 == 0)
                    log::info("AiHandoff: talk rule: NPC 0x{:08X} (type {}) {} (0x{:08X} -> 0x{:08X}; the talker 0x{:08X} "
                              "{:.1f} m from it; {} so far)", f.key, f.type,
                              over ? "back to the game that ran it before the talk" : "-> the talker's game", f.ctrl, to,
                              talker, d, h);
            }
        }
        // The fight rule (ai_handoff.h, 2026-11-16, B18).
        if (g_fight) {
            const uint64_t now = GetTickCount64();
            // Passengers (ai_handoff_note_passenger): still seated only while the vehicle is beside the player (this
            // server check's NPC list); otherwise the RideOff went by another route and the entry is dropped.
            uint32_t passenger_user = 0;
            for (int k = 0; k < n_players; ++k) {
                if (pl[k].key == kHostCharacter) continue;
                const uint32_t veh = passenger_vehicle(pl[k].key);
                if (!veh) continue;
                bool beside = false;
                for (int i = 0; i < n_fight; ++i) {
                    if (fights[i].key == veh && fights[i].d_other <= kPassengerM) beside = true;
                }
                if (beside) {
                    passenger_user = pl[k].user;
                } else {
                    drop_passenger(pl[k].key);
                    log::info("AiHandoff: passenger: 0x{:08X} is no longer beside vehicle 0x{:08X}: dropped", pl[k].key, veh);
                }
            }
            if (moved.size() > 8000) moved.clear();
            for (int i = 0; i < n_fight && done < kMaxPerTick; ++i) {
                const Fight& f = fights[i];
                if (ridden_by(f.key) || caught_by(f.key, now) || played_by(f.key) || talk_slot(f.key) != kRides)
                    continue;  // the ride / catch / minigame / talk rule's
                uint64_t hm = 0, gm = 0;
                if (!anti_grief_last_hits(f.key, hm, gm)) continue;
                c_fight_seen.fetch_add(1);
                const bool g_recent = gm && now - gm < kFightRecentMs, h_recent = hm && now - hm < kFightRecentMs;
                const bool g_quiet = !gm || now - gm >= kFightQuietMs, h_quiet = !hm || now - hm >= kFightQuietMs;
                uint32_t to = 0;
                if (f.ctrl == host_user && g_recent && h_quiet && f.d_other <= kFightM && f.d_other < f.d_host)
                    to = f.other_user;
                if (to && to == f.other_user) {  // not to a passenger: its frame events are boarding, not blows
                    if (to == passenger_user) {
                        const uint64_t s = c_pass_skip.fetch_add(1) + 1;
                        if (s <= 20 || s % 100 == 0)
                            log::info("AiHandoff: fight rule: NPC 0x{:08X} (type {}) stays: the other player is a passenger "
                                      "({} so far)", f.key, f.type, s);
                        continue;
                    }
                }
                else if (f.ctrl == f.other_user && h_recent && g_quiet && f.d_host <= kFightM && f.d_host < f.d_other)
                    to = host_user;
                if (!to) continue;
                if (const auto it = moved.find(f.key); it != moved.end() && now - it->second < kFightCooldownMs) continue;
                const Handed hv = hand_over(f.actor, f.key, f.ctrl, to);
                if (hv == Handed::No) {
                    const uint64_t fl = c_failed.fetch_add(1) + 1;
                    if (fl <= 10) log::warn("AiHandoff: fight rule: NPC 0x{:08X}: the hand-over did not go through", f.key);
                    continue;
                }
                if (hv == Handed::Faulted) note_restart_fault("fight rule: ", f.key, f.ctrl, to);
                ++done;
                moved[f.key] = now;
                uint8_t priv[12];
                std::memcpy(priv, &kPrivateMagic, 4);
                std::memcpy(priv + 4, &f.key, 4);
                std::memcpy(priv + 8, &to, 4);
                uint8_t real[4];
                std::memcpy(real, &f.key, 4);
                for (int k = 0; k < n_players; ++k) {
                    if (pl[k].user != to) tell(pl[k].user, host_user, priv);
                }
                tell(to, host_user, priv);
                tell(to, host_user, real);
                const bool back = to == host_user;
                const uint64_t h = (back ? c_fight_back : c_fight_out).fetch_add(1) + 1;
                if (h <= 60 || h % 100 == 0)
                    log::info("AiHandoff: fight rule: NPC 0x{:08X} (type {}) -> {} (0x{:08X} -> 0x{:08X}; host {:.0f} m, "
                              "other player {:.0f} m; last hits: host {} ms ago, other player {} ms ago)",
                              f.key, f.type, back ? "back to the host" : "the other player", f.ctrl, to, f.d_host, f.d_other,
                              hm ? now - hm : 0, gm ? now - gm : 0);
            }
        }
        // The gimmick USE rule (ai_handoff.h, 2026-12-03): a world gimmick the other player uses runs on its game while
        // it stays beside it; then back to the host's if the host is within kGimBackM (else the distance rule's).
        // A gimmick one of the rules gave to another game, back to the host's (the host-use and kept passes below): the
        // other player's notice first, the server's write undone if it cannot be queued, as the rules' own hand-overs.
        auto give_back = [&](const Gim& g, const char* why) -> bool {
            if (!hand_gimmick(g.actor, g.key, g.ctrl, host_user)) {
                const uint64_t f = c_gim_failed.fetch_add(1) + 1;
                if (f <= 10) log::warn("AiHandoff: gimmick 0x{:08X}: the way back ({}) did not go through", g.key, why);
                return false;
            }
            uint8_t priv[12];
            std::memcpy(priv, &kPrivateMagic, 4);
            std::memcpy(priv + 4, &g.key, 4);
            std::memcpy(priv + 8, &host_user, 4);
            bool told = true;
            for (int k = 0; k < n_players; ++k) {
                if (pl[k].user != host_user && !tell(pl[k].user, host_user, priv)) told = false;
            }
            if (!told && hand_gimmick(g.actor, g.key, host_user, g.ctrl)) {
                const uint64_t q = c_gim_queue_full.fetch_add(1) + 1;
                if (q <= 10 || q % 100 == 0)
                    log::info("AiHandoff: gimmick 0x{:08X}: the way back ({}): the other player's queue is full; undone, "
                              "tried again later ({} so far)", g.key, why, q);
                return false;
            }
            // (An undo that did not go through leaves the server's controller the host's: the host's game is told so,
            // as after a way back that went through.)
            tell(host_user, host_user, priv);
            g_gim_moved.erase(g.key);
            return true;
        };
        if (gim_rules_on()) {
            int hdone = 0;
            for (auto& slot : g_huse) {
                const uint32_t key = slot.exchange(0, std::memory_order_acq_rel);
                if (!key) continue;
                const auto it = g_gim_moved.find(key);
                if (it == g_gim_moved.end()) continue;  // not one a rule moved (an NPC talk, or the host's own gimmick)
                Gim g;
                if (!find_gimmick(key, g) || g.ctrl != it->second) continue;
                if (hdone >= kGimMaxPerTick) {
                    slot.store(key, std::memory_order_release);  // the next check
                    continue;
                }
                const uint32_t had = g.ctrl;
                if (!give_back(g, "the host used it")) continue;  // a full queue: the host's next use tries again
                ++hdone;
                for (auto& u : g_guse) {  // a use of the other player's that was still noted ends here
                    uint64_t v = u.load(std::memory_order_acquire);
                    if (v && static_cast<uint32_t>(v >> 32) == key) u.compare_exchange_strong(v, 0);
                }
                const uint64_t h = c_huse_back.fetch_add(1) + 1;
                if (h <= 60 || h % 200 == 0)
                    log::info("AiHandoff: gimmick 0x{:08X} -> back to the host's game: the host used it (it ran on "
                              "0x{:08X}'s game; {} so far)", key, had, h);
            }
        }
        if (g_gim_use.load(std::memory_order_relaxed)) {
            const uint64_t now = GetTickCount64();
            int udone = 0;
            for (size_t s = 0; s < kRides && udone < kGimMaxPerTick; ++s) {
                uint64_t v = g_guse[s].load(std::memory_order_acquire);
                if (!v) continue;
                const uint32_t key = static_cast<uint32_t>(v >> 32), user_char = static_cast<uint32_t>(v);
                Gim g;
                if (!find_gimmick(key, g)) {  // not a world gimmick (an NPC's talk), or gone from the server
                    g_guse[s].compare_exchange_strong(v, 0);
                    continue;
                }
                const uint64_t noted = g_guse_ms[s].load(std::memory_order_relaxed);
                const uint64_t age = noted > now ? 0 : now - noted;  // a note newer than this check's clock
                uint32_t user = 0;
                float d = 1e9f, d_host = 1e9f;
                for (int k = 0; k < n_players; ++k) {
                    const float dk = std::sqrt((g.x - pl[k].x) * (g.x - pl[k].x) + (g.z - pl[k].z) * (g.z - pl[k].z));
                    if (pl[k].key == user_char) {
                        user = pl[k].user;
                        d = dk;
                    }
                    if (pl[k].key == kHostCharacter) d_host = dk;
                }
                const bool over = !user || user == host_user || age >= kGimUseMaxMs || (age >= kGimUseGraceMs && d > kGimUseEndM);
                uint32_t to = 0;
                if (over) {
                    if (!g_guse[s].compare_exchange_strong(v, 0)) continue;
                    c_guse_ended.fetch_add(1);
                    const auto it = g_gim_moved.find(key);
                    const bool ours = user && g.ctrl == user && it != g_gim_moved.end() && it->second == user;
                    if (!ours || d_host > kGimBackM) {
                        if (ours) {
                            const uint64_t kc = c_guse_kept.fetch_add(1) + 1;
                            if (kc <= 20)
                                log::info("AiHandoff: gimmick use rule: the use of gimmick 0x{:08X} is over; it stays on the "
                                          "other player's game (the host {:.0f} m away; back when the host uses it or comes "
                                          "within {:.0f} m, or at the other player's leave / load)", key, d_host, kGimBackM);
                        }
                        continue;
                    }
                    to = host_user;
                } else {
                    if (g.ctrl == user) continue;       // its game has it already
                    if (g.ctrl != host_user) continue;  // only from the host's game
                    // Only a use at hand (2026-12-03 review): the user within kGimUseEndM of the gimmick, and never one at
                    // the host's character (docked to it: the host's rod or grapple, as the distance rule's kGimDockM).
                    if (d > kGimUseEndM || d_host < kGimDockM) {
                        c_guse_far.fetch_add(1);
                        continue;
                    }
                    to = user;
                }
                if (!hand_gimmick(g.actor, key, g.ctrl, to)) {
                    const uint64_t f = c_gim_failed.fetch_add(1) + 1;
                    if (f <= 10) log::warn("AiHandoff: gimmick use rule: gimmick 0x{:08X}: the hand-over did not go through", key);
                    continue;
                }
                uint8_t priv[12];
                std::memcpy(priv, &kPrivateMagic, 4);
                std::memcpy(priv + 4, &key, 4);
                std::memcpy(priv + 8, &to, 4);
                bool told = true;  // the other player's game first; undone if its notice cannot be queued (as below)
                for (int k = 0; k < n_players; ++k) {
                    if (pl[k].user != host_user && !tell(pl[k].user, host_user, priv)) told = false;
                }
                if (!told) {
                    if (!hand_gimmick(g.actor, key, to, g.ctrl)) {
                        // The undo did not go through (most unlikely: this thread wrote it a moment ago). The server keeps
                        // `to`: on the way back the host's game is told (it agrees with the server again); on the way out
                        // the entry is kept so the kept pass / the sweeps bring it back.
                        log::warn("AiHandoff: gimmick use rule: gimmick 0x{:08X}: the other player's queue was full and the "
                                  "undo did not go through (the server keeps 0x{:08X})", key, to);
                        if (to == host_user) {
                            tell(host_user, host_user, priv);
                            g_gim_moved.erase(key);
                        } else {
                            g_gim_moved[key] = to;
                        }
                        continue;
                    }
                    const uint64_t q = c_gim_queue_full.fetch_add(1) + 1;
                    if (q <= 10 || q % 100 == 0)
                        log::info("AiHandoff: gimmick use rule: gimmick 0x{:08X}: the other player's queue is full; undone "
                                  "({}; {} so far)", key, to == host_user ? "the way back, tried again at the next check"
                                                                          : "the way out, at the next check", q);
                    if (to == host_user) {  // the way back: keep the entry (as over), tried again at the next check
                        uint64_t zero = 0;
                        if (g_guse[s].compare_exchange_strong(zero, v))  // (0 on a PC up less than the cap: still past the grace)
                            g_guse_ms[s].store(now > kGimUseMaxMs ? now - kGimUseMaxMs : 0, std::memory_order_relaxed);
                    }
                    continue;
                }
                tell(host_user, host_user, priv);
                ++udone;
                const bool back = to == host_user;
                if (back) {
                    g_gim_moved.erase(key);
                } else {
                    g_gim_moved[key] = to;
                }
                const uint64_t h = (back ? c_guse_back : c_guse_out).fetch_add(1) + 1;
                if (h <= 60 || h % 200 == 0)
                    log::info("AiHandoff: gimmick use rule: gimmick 0x{:08X} -> {} (0x{:08X} -> 0x{:08X}; the user {:.1f} m "
                              "from it, the host {:.0f} m; {} so far)", key,
                              back ? "back to the host's game (the use is over)" : "the user's game", g.ctrl, to, d, d_host, h);
            }
            // Kept gimmicks (2026-12-03 review): with the distance rule off nothing else brings back one whose use ended
            // with the host far. Every 2 s, one no noted use holds goes back once the host is within kGimBackM and the
            // game running it is farther than kGimUseEndM from it (the host's own use brings it back at once, above).
            static uint64_t next_kept = 0;
            if (g_gim == Mode::Off && !g_gim_moved.empty() && now >= next_kept) {
                next_kept = now + 2000;
                std::vector<uint32_t> keys;
                keys.reserve(g_gim_moved.size());
                for (const auto& kv : g_gim_moved) keys.push_back(kv.first);
                int looked = 0;
                for (const uint32_t key : keys) {
                    if (looked >= 16 || udone >= kGimMaxPerTick) break;
                    bool in_use = false;
                    for (const auto& u : g_guse) {
                        const uint64_t v = u.load(std::memory_order_acquire);
                        in_use = in_use || (v && static_cast<uint32_t>(v >> 32) == key);
                    }
                    if (in_use) continue;
                    ++looked;
                    const auto it = g_gim_moved.find(key);
                    if (it == g_gim_moved.end()) continue;
                    Gim g;
                    if (!find_gimmick(key, g)) continue;  // not on the server now: the sweeps' business
                    if (g.ctrl != it->second) {           // no longer where the rule put it
                        g_gim_moved.erase(it);
                        continue;
                    }
                    float d_host = 1e9f, d_user = 1e9f;
                    for (int k = 0; k < n_players; ++k) {
                        const float dk = std::sqrt((g.x - pl[k].x) * (g.x - pl[k].x) + (g.z - pl[k].z) * (g.z - pl[k].z));
                        if (pl[k].key == kHostCharacter) {
                            d_host = dk;
                        } else if (pl[k].user == g.ctrl) {
                            d_user = dk;
                        }
                    }
                    if (d_host > kGimBackM || d_user <= kGimUseEndM) continue;
                    const uint32_t had = g.ctrl;
                    if (!give_back(g, "kept, the host near")) continue;
                    ++udone;
                    const uint64_t h = c_kept_back.fetch_add(1) + 1;
                    if (h <= 60 || h % 200 == 0)
                        log::info("AiHandoff: gimmick use rule: kept gimmick 0x{:08X} -> back to the host's game (it ran on "
                                  "0x{:08X}'s game; the host {:.0f} m, that player {:.0f} m; {} so far)", key, had, d_host,
                                  d_user, h);
                }
            }
        }
        // The gimmick rule (ai_handoff.h, 2026-12-03): a world gimmick runs on the game of the player beside it when the
        // host is far, and back on the host's when the host is beside it and the other player far.
        if (g_gim != Mode::Off) {
            static Gim gims[1024];
            const int gn = scan_gimmicks(pl, n_players, gims, 1024);
            c_gim_seen.store(static_cast<uint64_t>(gn));
            std::unordered_map<uint32_t, GimPend> gstill;
            int gdone = 0;
            for (int i = 0; i < gn; ++i) {
                const Gim& g = gims[i];
                uint32_t to = 0;
                if (g.ctrl == host_user && g.d_host > kGimFarM && g.d_other <= kGimNearM) {
                    to = g.other_user;
                } else if (g.ctrl == g.other_user && g.d_host <= kGimBackM && g.d_other > kGimFarM) {
                    const auto it = g_gim_moved.find(g.key);
                    if (it != g_gim_moved.end() && it->second == g.ctrl) to = host_user;  // only what this rule moved
                }
                if (!to) continue;
                GimPend p{to, 1, g.x, g.z};
                if (const auto it = g_gim_pend.find(g.key); it != g_gim_pend.end() && it->second.to == to) {
                    p = it->second;
                    ++p.checks;
                    // It moved since the first check: docked to something that moves (an NPC, a cart). Start over.
                    if (std::abs(g.x - p.x) > kGimStillM || std::abs(g.z - p.z) > kGimStillM) p = GimPend{to, 1, g.x, g.z};
                }
                if (p.checks < kNeedChecks || gdone >= kGimMaxPerTick) {
                    gstill[g.key] = p;
                    continue;
                }
                if (g_gim == Mode::Probe) {
                    const uint64_t w = c_gim_would.fetch_add(1) + 1;
                    if (w <= 60 || w % 200 == 0)
                        log::info("AiHandoff: gimmick rule [would]: gimmick 0x{:08X} 0x{:08X} -> 0x{:08X} (host {:.0f} m, "
                                  "other player {:.0f} m; {} so far)", g.key, g.ctrl, to, g.d_host, g.d_other, w);
                    p.checks = -100000;  // counted once per stretch
                    gstill[g.key] = p;
                    continue;
                }
                if (!hand_gimmick(g.actor, g.key, g.ctrl, to)) {
                    const uint64_t f = c_gim_failed.fetch_add(1) + 1;
                    if (f <= 10) log::warn("AiHandoff: gimmick rule: gimmick 0x{:08X}: the hand-over did not go through", g.key);
                    continue;
                }
                uint8_t priv[12];
                std::memcpy(priv, &kPrivateMagic, 4);
                std::memcpy(priv + 4, &g.key, 4);
                std::memcpy(priv + 8, &to, 4);
                // The other player's game first: if its queue is full the notice is not sent, and the server's write
                // is undone at once (a controller one game does not know of would run the gimmick for nobody, or for
                // both). Then the host's game (its injection always goes through). Never the game's own 2660.
                bool told = true;
                for (int k = 0; k < n_players; ++k) {
                    if (pl[k].user != host_user && !tell(pl[k].user, host_user, priv)) told = false;
                }
                if (!told) {
                    (void)hand_gimmick(g.actor, g.key, to, g.ctrl);
                    const uint64_t q = c_gim_queue_full.fetch_add(1) + 1;
                    if (q <= 10 || q % 100 == 0)
                        log::info("AiHandoff: gimmick rule: gimmick 0x{:08X}: the other player's queue is full; undone, "
                                  "tried again at a later check ({} so far)", g.key, q);
                    continue;
                }
                tell(host_user, host_user, priv);
                ++gdone;
                const bool back = to == host_user;
                if (back) {
                    g_gim_moved.erase(g.key);
                } else {
                    g_gim_moved[g.key] = to;
                }
                const uint64_t h = (back ? c_gim_back : c_gim_out).fetch_add(1) + 1;
                if (h <= 60 || h % 200 == 0)
                    log::info("AiHandoff: gimmick rule: gimmick 0x{:08X} -> {} (0x{:08X} -> 0x{:08X}; host {:.0f} m, other "
                              "player {:.0f} m; {} so far)", g.key, back ? "back to the host's game" : "the other player's game",
                              g.ctrl, to, g.d_host, g.d_other, h);
            }
            g_gim_pend.swap(gstill);
            if (g_gim_moved.size() > kGimMovedMax) {
                // Keep only the entries still with the game this rule gave them to (the rest went back or unloaded).
                static Gim gm[2048];
                const int m = scan_gimmicks_not_host(host_user, gm, 2048);
                std::unordered_map<uint32_t, uint32_t> keep;
                for (int i = 0; i < m; ++i) {
                    const auto it = g_gim_moved.find(gm[i].key);
                    if (it != g_gim_moved.end() && it->second == gm[i].ctrl) keep.emplace(it->first, it->second);
                }
                log::info("AiHandoff: gimmick rule: {} entries pruned to the {} still with the other player",
                          g_gim_moved.size(), keep.size());
                g_gim_moved.swap(keep);
            }
            c_gim_moved_n.store(g_gim_moved.size());
        }
    } catch (...) {
    }
}

bool ai_handoff_client_recv(const uint8_t* packet, size_t size) noexcept {
    // Whatever our own setting says: the notice only comes when the host's server runs the hand-over, and the guest
    // has no say in that.
    if (!packet || size < lrl::kHeader + 4) return false;
    if (static_cast<uint16_t>(packet[0] | (packet[1] << 8)) != kOpChangeAiControlAck) return false;
    try {
        const uint8_t* pl = packet + lrl::kHeader;
        const size_t n = size - lrl::kHeader;
        if (n == 12 && lrl::rd32(pl) == kPrivateMagic) {
            const uint32_t key = lrl::rd32(pl + 4), now_ctrl = lrl::rd32(pl + 8);
            uint32_t me = g_local_user.load();
            if (!me) {
                me = local_user_key();
                g_local_user = me;
            }
            const auto actor = game::find_actor(key);
            // Own user not known yet (0): the controller is still written (a gimmick needs only that; the review of
            // 2026-12-03); "took" then counts as "noted".
            const int r = actor ? client_apply(*actor, key, now_ctrl, me) : -1;
            if (r == 1) {
                const uint64_t t = c_client_took.fetch_add(1) + 1;
                if (t <= 40 || t % 100 == 0) log::info("AiHandoff: this client now runs NPC 0x{:08X} ({} so far)", key, t);
            } else if (r == 2) {
                c_client_gave.fetch_add(1);
            } else {
                c_client_unknown.fetch_add(1);
            }
            return true;  // never for the game
        }
        if (n == 4) {
            // The game's handler acts on whatever actor it looked up LAST when the key is unknown here: never let
            // that happen.
            if (!game::find_actor(lrl::rd32(pl))) {
                c_client_dropped.fetch_add(1);
                return true;
            }
        }
    } catch (...) {
    }
    return false;
}

std::atomic<bool> g_catch_on{true};
void ai_handoff_set_catch(bool on) noexcept {
    g_catch_on.store(on);
    if (!on) log::info("AiHandoff: catch rule OFF ([session2] ai_handoff_catch=0)");
}

void ai_handoff_set_talk(bool on) noexcept {
    g_talk_on.store(on);
    if (!on) log::info("AiHandoff: talk rule OFF ([session2] ai_handoff_talk=0)");
}

void ai_handoff_set_gimmicks(std::string_view mode) noexcept {
    if (g_guest) return;  // the host's server decides; the guest only applies the private notice
    g_gim = mode == "1" ? Mode::On : mode == "probe" ? Mode::Probe : Mode::Off;
    if (g_gim != Mode::Off)
        log::info("AiHandoff: gimmick rule {} (gimmick_handoff={}): a world gimmick with the host more than {:.0f} m away "
                  "and the other player within {:.0f} m runs on the other player's game (two checks in a row; back with "
                  "the host within {:.0f} m and the other player farther than {:.0f} m, and at its leave / load)",
                  g_gim == Mode::On ? "ON" : "probe", mode, kGimFarM, kGimNearM, kGimBackM, kGimFarM);
}

void ai_handoff_set_gimmick_use(bool on) noexcept {
    if (g_guest) return;  // the host's server decides; the guest only applies the private notice
    g_gim_use.store(on);
    if (!on) guse_clear();
    if (on)
        log::info("AiHandoff: gimmick use rule ON (gimmick_use=1): a world gimmick the other player's interaction was "
                  "accepted on (within {:.0f} m of it) runs on its game while it stays within {:.0f} m of it (at most {} "
                  "min); then back to the host's game if the host is within {:.0f} m, else when the host comes within "
                  "{:.0f} m or uses it", kGimUseEndM, kGimUseEndM, kGimUseMaxMs / 60000, kGimBackM, kGimBackM);
}

void ai_handoff_note_host_use(uint32_t key) noexcept {
    if (g_guest || !key || (key >> 28) != 0xB || !gim_rules_on()) return;
    for (auto& s : g_huse) {  // the same key twice: one entry
        if (s.load(std::memory_order_relaxed) == key) return;
    }
    for (auto& s : g_huse) {
        uint32_t zero = 0;
        if (s.compare_exchange_strong(zero, key, std::memory_order_acq_rel)) {
            c_huse_noted.fetch_add(1, std::memory_order_relaxed);
            return;
        }
    }
    c_huse_full.fetch_add(1, std::memory_order_relaxed);
}

void ai_handoff_note_catch(uint32_t catcher_key, uint32_t npc_key, uint32_t interaction) noexcept {
    if (g_guest || !npc_key || (npc_key >> 28) != 0xB) return;
    if ((catcher_key >> 28) != 0xA || catcher_key == kHostCharacter) return;  // the other player's character only
    bool is_catch = false;
    for (uint32_t c : kCatchInteractions) is_catch = is_catch || c == interaction;
    if (is_catch && !g_catch_on.load(std::memory_order_relaxed)) return;
    if (!is_catch && g_gim_use) {
        // The gimmick use rule (ai_handoff.h): every such interaction is noted; the server check keeps the world gimmicks.
        const uint64_t t = GetTickCount64();
        const uint64_t want = (static_cast<uint64_t>(npc_key) << 32) | catcher_key;
        size_t slot = kRides;
        for (size_t i = 0; i < kRides && slot == kRides; ++i) {
            if (static_cast<uint32_t>(g_guse[i].load(std::memory_order_acquire) >> 32) == npc_key) slot = i;
        }
        if (slot == kRides) {
            for (size_t i = 0; i < kRides && slot == kRides; ++i) {
                uint64_t v = g_guse[i].load(std::memory_order_relaxed);
                if (v && t - g_guse_ms[i].load(std::memory_order_relaxed) < kGimUseMaxMs + 60000) continue;
                if (g_guse[i].compare_exchange_strong(v, 0)) slot = i;
            }
        }
        if (slot == kRides) {
            c_guse_full.fetch_add(1);
        } else {
            g_guse_ms[slot].store(t, std::memory_order_relaxed);
            g_guse[slot].store(want, std::memory_order_release);
            c_guse_noted.fetch_add(1);
        }
    }
    if (!is_catch) {
        // The talk rule (ai_handoff.h): the same NPC again refreshes its time; else a free or stale slot.
        if (!g_talk_on.load(std::memory_order_relaxed)) return;
        const uint64_t t = GetTickCount64();
        const uint64_t want = (static_cast<uint64_t>(npc_key) << 32) | catcher_key;
        size_t slot = talk_slot(npc_key);
        if (slot != kRides) {
            g_talk_ms[slot].store(t, std::memory_order_relaxed);
            g_talks[slot].store(want, std::memory_order_release);
            return;
        }
        for (size_t i = 0; i < kRides && slot == kRides; ++i) {
            uint64_t v = g_talks[i].load(std::memory_order_relaxed);
            if (v && t - g_talk_ms[i].load(std::memory_order_relaxed) < kTalkMaxMs + 60000) continue;
            if (g_talks[i].compare_exchange_strong(v, 0)) slot = i;
        }
        if (slot == kRides) {
            c_talk_full.fetch_add(1);
            return;
        }
        g_talk_from[slot].store(0, std::memory_order_relaxed);
        g_talk_ms[slot].store(t, std::memory_order_relaxed);
        g_talks[slot].store(want, std::memory_order_release);
        const uint64_t n = c_talk_noted.fetch_add(1) + 1;
        if (n <= 40 || n % 100 == 0)
            log::info("AiHandoff: talk rule: the other player's 0x{:08X} interacts with NPC 0x{:08X} (interaction 0x{:X}): "
                      "a person near a player goes to the talker's game at the next server check ({} so far)", catcher_key, npc_key,
                      interaction, n);
        return;
    }
    const uint64_t now = GetTickCount64();
    const uint64_t want = (static_cast<uint64_t>(npc_key) << 32) | catcher_key;
    size_t slot = kRides;
    for (size_t i = 0; i < kRides && slot == kRides; ++i) {  // the same NPC again, else a free or expired slot
        const uint64_t v = g_catches[i].load(std::memory_order_relaxed);
        if (v && static_cast<uint32_t>(v >> 32) == npc_key) slot = i;
    }
    for (size_t i = 0; i < kRides && slot == kRides; ++i) {
        const uint64_t v = g_catches[i].load(std::memory_order_relaxed);
        if (!v || now - g_catch_ms[i].load(std::memory_order_relaxed) >= kCatchMs) slot = i;
    }
    if (slot == kRides) {
        c_catch_full.fetch_add(1);
        return;
    }
    g_catch_ms[slot].store(now, std::memory_order_relaxed);
    g_catches[slot].store(want, std::memory_order_release);
    const uint64_t n = c_catch_noted.fetch_add(1) + 1;
    if (n <= 40 || n % 100 == 0)
        log::info("AiHandoff: catch rule: the other player's 0x{:08X} catches NPC 0x{:08X} (interaction 0x{:X}): it goes "
                  "to the catcher's game at the next server check ({} so far)", catcher_key, npc_key, interaction, n);
}

void ai_handoff_set_minigame(bool on) noexcept {
    g_game_on.store(on);
    if (!on) log::info("AiHandoff: minigame rule OFF ([session2] ai_handoff_minigame=0)");
}

void ai_handoff_note_minigame(uint32_t player_key, uint32_t npc_key, bool on) noexcept {
    if (g_guest || !npc_key || (npc_key >> 28) != 0xB) return;
    if ((player_key >> 28) != 0xA || player_key == kHostCharacter) return;  // the other player's matches only
    if (!on) {
        for (auto& g : g_games) {
            uint64_t v = g.load(std::memory_order_relaxed);
            if (v && static_cast<uint32_t>(v >> 32) == npc_key && g.compare_exchange_strong(v, 0)) {
                c_game_off.fetch_add(1);
                log::info("AiHandoff: minigame rule: NPC 0x{:08X}, the opponent of 0x{:08X}, unspawned: the rule ends",
                          npc_key, player_key);
            }
        }
        return;
    }
    if (!g_game_on.load(std::memory_order_relaxed) || played_by(npc_key)) return;
    const uint64_t want = (static_cast<uint64_t>(npc_key) << 32) | player_key;
    for (size_t i = 0; i < kRides; ++i) {
        if (g_games[i].load(std::memory_order_acquire) != 0) continue;  // another match's slot: its time stays
        g_game_ms[i].store(GetTickCount64(), std::memory_order_relaxed);  // before the entry: a reader sees its time
        uint64_t v = 0;
        if (g_games[i].compare_exchange_strong(v, want)) {
            const uint64_t n = c_game_noted.fetch_add(1) + 1;
            if (n <= 40 || n % 100 == 0)
                log::info("AiHandoff: minigame rule: the server spawned NPC 0x{:08X} as the minigame opponent of the other "
                          "player's 0x{:08X}: it goes to that player's game once it has existed {} ms ({} so far)", npc_key,
                          player_key, kGameSettleMs, n);
            return;
        }
    }
    c_game_full.fetch_add(1);
}

uint32_t ai_handoff_ridden_by(uint32_t mount_key) noexcept { return mount_key ? ridden_by(mount_key) : 0; }

void ai_handoff_note_ride(uint32_t rider_key, uint32_t mount_key, bool on) noexcept {
    if (g_guest || !mount_key || (mount_key >> 28) != 0xB) return;
    if (!on) {
        for (auto& r : g_rides) {
            uint64_t v = r.load(std::memory_order_relaxed);
            if (v && static_cast<uint32_t>(v >> 32) == mount_key) r.compare_exchange_strong(v, 0);
        }
        return;
    }
    if ((rider_key >> 28) != 0xA || rider_key == kHostCharacter) return;  // the other player's character only
    const uint64_t want = (static_cast<uint64_t>(mount_key) << 32) | rider_key;
    for (auto& r : g_rides) {  // the same mount again: the new rider
        uint64_t v = r.load(std::memory_order_relaxed);
        if (v && static_cast<uint32_t>(v >> 32) == mount_key) {
            r.store(want, std::memory_order_relaxed);
            c_ride_noted.fetch_add(1);
            return;
        }
    }
    for (auto& r : g_rides) {
        uint64_t zero = 0;
        if (r.compare_exchange_strong(zero, want)) {
            c_ride_noted.fetch_add(1);
            return;
        }
    }
    c_ride_full.fetch_add(1);
}

void ai_handoff_note_passenger(uint32_t rider_key, uint32_t vehicle_key, bool on) noexcept {
    if (g_guest || (rider_key >> 28) != 0xA || rider_key == kHostCharacter) return;
    if (!on) {
        for (auto& p : g_passengers) {
            uint64_t v = p.load(std::memory_order_relaxed);
            if (v && static_cast<uint32_t>(v) == rider_key) p.compare_exchange_strong(v, 0);
        }
        return;
    }
    if (!vehicle_key || (vehicle_key >> 28) != 0xB) return;
    const uint64_t want = (static_cast<uint64_t>(vehicle_key) << 32) | rider_key;
    for (auto& p : g_passengers) {  // the same rider again: its new vehicle
        uint64_t v = p.load(std::memory_order_relaxed);
        if (v && static_cast<uint32_t>(v) == rider_key) {
            p.store(want, std::memory_order_relaxed);
            c_pass_noted.fetch_add(1);
            return;
        }
    }
    for (auto& p : g_passengers) {
        uint64_t zero = 0;
        if (p.compare_exchange_strong(zero, want)) {
            c_pass_noted.fetch_add(1);
            log::info("AiHandoff: passenger: 0x{:08X} rides in NPC vehicle 0x{:08X}: the fight rule gives it nothing meanwhile",
                      rider_key, vehicle_key);
            return;
        }
    }
    c_pass_full.fetch_add(1);
}

std::string ai_handoff_describe() {
    if (g_mode == Mode::Off && !g_fight && !gim_rules_on() && !c_client_took.load() && !c_client_gave.load() &&
        !c_client_unknown.load())
        return {};
    // The gimmick rules' counts, before the NPC rules' line (empty when both are off).
    const std::string gim =
        (g_gim == Mode::Off
             ? std::string()
             : std::format("AiHandoff gimmick rule {}: candidates (last check) {} | to the other player {} back to the host "
                           "{} would {} failed {} undone for a full queue {} swept back at a leave / load {} | with the other "
                           "player's game now {} || ",
                           g_gim == Mode::On ? "on" : "probe", c_gim_seen.load(), c_gim_out.load(), c_gim_back.load(),
                           c_gim_would.load(), c_gim_failed.load(), c_gim_queue_full.load(), c_gim_swept.load(),
                           c_gim_moved_n.load())) +
        (!g_gim_use ? std::string()
                    : std::format("AiHandoff gimmick use rule: uses noted {} | to the user's game {} back to the host {} | "
                                  "over {} (kept by the user's game {}, kept ones back later {}) | not at hand {} | table "
                                  "full {} || ",
                                  c_guse_noted.load(), c_guse_out.load(), c_guse_back.load(), c_guse_ended.load(),
                                  c_guse_kept.load(), c_kept_back.load(), c_guse_far.load(), c_guse_full.load())) +
        (c_huse_noted.load() == 0 ? std::string()
                                  : std::format("AiHandoff host uses: noted {} | moved gimmicks back to the host by its use "
                                                "{} | table full {} || ",
                                                c_huse_noted.load(), c_huse_back.load(), c_huse_full.load()));

    if (g_mode == Mode::Off && g_fight)
        return gim + std::format("AiHandoff: fight rule on | server checks {} | fought NPCs looked at {} | to the other player {} "
                           "back to the host {} failed {}",
                           c_ticks.load(), c_fight_seen.load(), c_fight_out.load(), c_fight_back.load(), c_failed.load()) +
               std::format(" | ride rule: rides noted {} handed to the rider {} table full {}", c_ride_noted.load(),
                           c_ride_out.load(), c_ride_full.load()) +
               std::format(" | catch rule: catches noted {} handed to the catcher {} table full {}", c_catch_noted.load(),
                           c_catch_out.load(), c_catch_full.load()) +
               std::format(" | minigame rule{}: opponents noted {} handed to the player {} ended {} table full {} "
                           "(checks that waited for a new opponent to settle {})",
                           g_game_on.load() ? "" : " (OFF)", c_game_noted.load(), c_game_out.load(), c_game_off.load(),
                           c_game_full.load(), c_game_waited.load()) +
               std::format(" | host movement guard skips {}", host_move_guard_skips()) +
               std::format(" | talk rule{}: talks noted {} handed to the talker {} back {} ended {} not a person {} table "
                           "full {}", g_talk_on.load() ? "" : " (OFF)", c_talk_noted.load(), c_talk_out.load(),
                           c_talk_back.load(), c_talk_ended.load(), c_talk_skip.load(), c_talk_full.load()) +
               std::format(" | departures: sweeps {} NPCs back to the host {} failed {}", c_left_sweeps.load(),
                           c_left_back.load(), c_left_failed.load()) +
               std::format(" | passengers noted {} fight hand-overs skipped {} table full {}", c_pass_noted.load(),
                           c_pass_skip.load(), c_pass_full.load()) +
               std::format(" | AI restart faults (told anyway) {}", c_restart_faults.load());
    return gim + std::format("AiHandoff: {} | server checks {} | NPCs looked at {} (controller far, another player close: {}) | "
                       "handed over {} (of them back to the first controller {}) would {} failed {} | this client: took {} "
                       "noted {} not loaded {} notices dropped {}",
                       g_mode == Mode::On ? "on" : g_mode == Mode::Probe ? "probe" : "client part only", c_ticks.load(), c_npcs.load(), c_orphans.load(), c_handed.load(),
                       c_back.load(), c_would.load(), c_failed.load(), c_client_took.load(), c_client_gave.load(),
                       c_client_unknown.load(), c_client_dropped.load()) +
           std::format(" | ride rule: rides noted {} handed to the rider {} table full {}", c_ride_noted.load(),
                       c_ride_out.load(), c_ride_full.load()) +
           std::format(" | departures: sweeps {} NPCs back to the host {} failed {}", c_left_sweeps.load(),
                       c_left_back.load(), c_left_failed.load()) +
           std::format(" | AI restart faults (told anyway) {}", c_restart_faults.load());
}

}  // namespace cdmp::session2
