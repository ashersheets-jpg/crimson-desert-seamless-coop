#include "mod/net/dev_script.h"
#include "mod/input/pad_input.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <optional>
#include <sstream>
#include <thread>
#include <vector>

#include "mod/game/actor_lookup.h"
#include "mod/game/offsets.h"
#include "mod/game/safe_memory.h"
#include "mod/log.h"
#include "mod/net/local_capture.h"
#include "mod/net/player_hits.h"
#include "mod/net/remote_puppet.h"
#include "mod/net/revive_prompt.h"
#include "mod/net/time_sync.h"
#include "mod/net/dev_watch.h"
#include "mod/net/dev_memscan.h"
#include "mod/net/quest_events.h"
#include "mod/net/coop_hunt.h"
#include "mod/net/coop_race.h"
#include "mod/net/enemy_relay.h"
#include "mod/net/troc_sniffer.h"
#include "mod/net/prologue_hold.h"
#include "mod/net/quest_advance.h"
#include "mod/net/guest_hits.h"
#include "mod/net/coop_activity.h"

namespace cdmp::net {

// [dev] "npcs": what this client has loaded around our character (2026-11-11, ff1: a test needs to SEE whether
// enemies near a far guest exist, come closer and lose health; blind swings told nothing). Key, kind, distance, HP.
struct NpcRow {
    float d;
    uint32_t key, variant;
    float hp, hp_max;
    proto::Vec3 at;
    uint8_t type = 0;  // the actor's info +1 (native ai_handoff's reading: 3 people, 5 / 6 vehicles and mounts, ...)
};
// The loaded NPC actors between `from` and `radius` m of our character, nearest first.
static std::vector<NpcRow> npcs_near(float radius, float from, std::optional<proto::Vec3>& me, int& loaded) {
    using Row = NpcRow;
    std::vector<Row> rows;
    loaded = 0;
    me = game::actor_world_position(capture_own_player_key());
    if (!me) return rows;
    const auto exe = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    // cs27d (2026-11-16): the single-record 2005s only (enemy_loaded_variants) missed the host server's batched records
    // on the guest; every announced 0xB key is a candidate too (variant 0 when not known), counted only when the game
    // has the actor (its position reads).
    // 2026-11-23 (cs105g): the batched records' variants too (enemy_any_variants), so the guest's geese have one.
    std::vector<std::pair<uint32_t, uint32_t>> cands = enemy_any_variants();
    {
        std::vector<uint32_t> have;
        have.reserve(cands.size());
        for (const auto& c : cands) have.push_back(c.first);
        std::sort(have.begin(), have.end());
        for (const uint32_t k : enemy_announced_world_keys()) {
            if (!std::binary_search(have.begin(), have.end(), k)) cands.emplace_back(k, 0u);
        }
    }
    for (const auto& [key, variant] : cands) {
        if ((key >> 28) != 0xB) continue;
        const auto at = game::actor_world_position(key);
        if (!at) continue;
        ++loaded;
        const float dx = at->x - me->x, dy = at->y - me->y, dz = at->z - me->z;
        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d > radius || d < from) continue;
        Row r{d, key, variant, -1.0f, -1.0f, *at};
        // health: actor -> components -> status -> stat container (as for our own character, player_reader.cpp)
        if (const auto actor = game::find_actor(key)) {
            if (const auto info = game::read_ptr(*actor + 0x88)) {
                if (const auto t = game::read<uint8_t>(*info + 1)) r.type = *t;
            }
            const auto comps = game::read_ptr(*actor + game::build_3850::kActor_ComponentTable);
            const auto status = comps ? game::read_ptr(*comps + game::build_3850::kComponents_Status) : std::nullopt;
            const auto vt = status ? game::read_ptr(*status) : std::nullopt;
            if (status && vt && *vt == exe + game::build_3850::kVtStatusComponent) {
                const auto cont = game::read_ptr(*status + game::build_3850::kStatus_StatContainer);
                const auto entries = cont ? game::read_ptr(*cont + game::build_3850::kStatContainer_Entries) : std::nullopt;
                const auto count = cont ? game::read<uint32_t>(*cont + game::build_3850::kStatContainer_Count) : std::nullopt;
                if (entries && count && *count <= game::build_3850::kMaxStatEntries) {
                    for (uint32_t i = 0; i < *count; ++i) {
                        const uintptr_t e = *entries + static_cast<uintptr_t>(i) * game::build_3850::kStatEntry_Size;
                        const auto id = game::read<uint64_t>(e + game::build_3850::kStatEntry_Id);
                        if (!id || *id != game::build_3850::kStatId_Health) continue;
                        const auto cur = game::read<int64_t>(e + game::build_3850::kStatEntry_Current);
                        const auto max = game::read<int64_t>(e + game::build_3850::kStatEntry_Max);
                        if (cur && max) {
                            r.hp = static_cast<float>(*cur) / 1000.0f;
                            r.hp_max = static_cast<float>(*max) / 1000.0f;
                        }
                        break;
                    }
                }
            }
        }
        rows.push_back(r);
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.d < b.d; });
    return rows;
}

// [dev] "killnear [radius]": KillCheatReq on the nearest living person (not a wild animal, 40+ max HP) within
// `radius` m; "lootlast": LootingDropFromDeadBodyReq (2491: u32 body | u8 remove | u8 send list) on that body. Both as
// our own requests. For the checklist's enemy-loot step (pp4-loot, 2026-11-11: the old trigger, "any hit the host's
// client reports kills its target", fired only when such a hit happened to come and failed twice in a row).
static std::atomic<uint32_t> g_last_killnear{0};
static std::vector<uint8_t> dev_c2s(uint16_t op, const std::vector<uint8_t>& payload) {  // header: op | slot 0 | length
    std::vector<uint8_t> pkt(5 + payload.size());
    const uint16_t len = static_cast<uint16_t>(payload.size());
    std::memcpy(pkt.data(), &op, 2);
    pkt[2] = 0;
    std::memcpy(pkt.data() + 3, &len, 2);
    if (!payload.empty()) std::memcpy(pkt.data() + 5, payload.data(), payload.size());
    return pkt;
}
static void kill_nearest_person(float radius) {
    std::optional<proto::Vec3> me;
    int loaded = 0;
    for (const NpcRow& r : npcs_near(radius, 0.0f, me, loaded)) {
        if (hunt_animal_name(r.variant) || r.hp_max < 40.0f || r.hp <= 0.0f) continue;
        std::vector<uint8_t> pl(8, 0);
        std::memcpy(pl.data(), &r.key, 4);
        const bool ok = sniffer_inject_c2s(dev_c2s(2303, pl));
        g_last_killnear = r.key;
        log::info("Dev script: killnear: KillCheatReq on 0x{:08X} (variant 0x{:08X}, {:.1f} m, hp {:.0f}/{:.0f}){}", r.key,
                  r.variant, r.d, r.hp, r.hp_max, ok ? "" : " NOT sent");
        return;
    }
    log::info("Dev script: killnear: no living person within {:.0f} m ({} NPC actors loaded)", radius, loaded);
}
static void loot_last_killed() {
    const uint32_t key = g_last_killnear.load();
    if (!key) {
        log::info("Dev script: lootlast: nothing was killed by killnear yet");
        return;
    }
    std::vector<uint8_t> pl = {0, 0, 0, 0, 0, 1};
    std::memcpy(pl.data(), &key, 4);
    constexpr uint16_t kLootReq = 2998;  // 3732 (2976: 2491)
    const bool ok = sniffer_inject_c2s(dev_c2s(kLootReq, pl));
    log::info("Dev script: lootlast: the body 0x{:08X} looted as our own request ({}){}", key, kLootReq,
              ok ? "" : " NOT sent");
}

static void log_npcs_near(float radius, float from) {
    using Row = NpcRow;
    std::optional<proto::Vec3> me;
    int loaded = 0;
    const std::vector<Row> rows = npcs_near(radius, from, me, loaded);
    if (!me) {
        log::info("Dev script: npcs: our own position is not known");
        return;
    }
    log::info("Dev script: npcs {:.0f}-{:.0f} m from ({:.1f}, {:.1f}, {:.1f}): {} of {} loaded NPC actors", from, radius,
              me->x, me->y, me->z, rows.size(), loaded);
    for (size_t i = 0; i < rows.size() && i < 14; ++i) {
        const Row& r = rows[i];
        const char* animal = hunt_animal_name(r.variant);
        log::info("Dev script: npc 0x{:08X} type {} variant 0x{:08X}{}{} | {:.1f} m | hp {:.0f}/{:.0f} | at ({:.1f}, {:.1f}, {:.1f})",
                  r.key, r.type, r.variant, animal ? " " : "", animal ? animal : "", r.d, r.hp, r.hp_max, r.at.x, r.at.y,
                  r.at.z);
    }
    // Every key in range on one line (the two games' sets compared by key), 120 at most.
    std::string all;
    for (size_t i = 0; i < rows.size() && i < 120; ++i) all += std::format("{}{:X}", i ? " " : "", rows[i].key);
    log::info("Dev script: npc keys {:.0f}-{:.0f} m ({}): {}", from, radius, rows.size(), all);
}
// [dev] "vehicles [radius]" (2026-11-21, the wild-horse hunt for the taming freeze): every loaded NPC mount / vehicle
// (type 5) and type 6 actor in range, nearest first, up to 40 lines; log only.
static void log_vehicles_near(float radius) {
    std::optional<proto::Vec3> me;
    int loaded = 0;
    const std::vector<NpcRow> rows = npcs_near(radius, 0.0f, me, loaded);
    if (!me) {
        log::info("Dev script: vehicles: our own position is not known");
        return;
    }
    int n = 0;
    for (const NpcRow& r : rows) {
        if (r.type != 5 && r.type != 6) continue;
        if (n++ >= 40) break;
        log::info("Dev script: vehicle 0x{:08X} type {} variant 0x{:08X} | {:.1f} m | hp {:.0f}/{:.0f} | at ({:.1f}, {:.1f}, {:.1f})",
                  r.key, r.type, r.variant, r.d, r.hp, r.hp_max, r.at.x, r.at.y, r.at.z);
    }
    log::info("Dev script: vehicles within {:.0f} m of ({:.1f}, {:.1f}, {:.1f}): {} (of {} loaded NPC actors)", radius, me->x,
              me->y, me->z, n, loaded);
}
// [dev] "gimmicks [radius]" (2026-12-03, T23: levers, gates, movable / thrown objects and breakables seen by both need
// their places first): every announced world actor in range whose 2005 record is NOT a person or a mount (record type
// other than 3 / 6; the server's on-demand objects are type 7), nearest first, up to 40 lines; log only. A probe then
// goes beside each (tpactor <key>) with a screenshot to see what it is. cs162: npcs_near's candidates are the NPC
// record kinds only (0 objects listed with 114 actors loaded), so this reads the whole announcement table.
static void log_gimmicks_near(float radius, std::optional<proto::Vec3> center) {
    const std::optional<proto::Vec3> me = center ? center : game::actor_world_position(capture_own_player_key());
    if (!me) {
        log::info("Dev script: gimmicks: our own position is not known");
        return;
    }
    struct Row {
        float d;
        uint32_t key;
        uint8_t rec, info;
        proto::Vec3 at;
        uint32_t ctl;  // actor +0x90: the controlling user (the 2005 record's +0x12; the native's docked_gimmicks)
    };
    std::vector<Row> rows;
    int loaded = 0, announced = 0;
    for (const auto& [key, rec] : enemy_announced_world_keys_typed()) {
        ++announced;
        const auto at = game::actor_world_position(key);
        if (!at) continue;
        ++loaded;
        if (rec == 3 || rec == 6) continue;
        const float dx = at->x - me->x, dy = at->y - me->y, dz = at->z - me->z;
        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d > radius) continue;
        Row r{d, key, rec, 0, *at, 0};
        if (const auto actor = game::find_actor(key)) {
            if (const auto info = game::read_ptr(*actor + 0x88)) {
                if (const auto t = game::read<uint8_t>(*info + 1)) r.info = *t;
            }
            // 2026-12-03 (cs165b, T23 breaks): who controls it on this game; a client applies a gimmick's updates
            // only when its own user is this (native research gimmicks-dueno.md 1.2)
            if (const auto c = game::read<uint32_t>(*actor + 0x90)) r.ctl = *c;
        }
        rows.push_back(r);
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.d < b.d; });
    int n = 0, per_type[256] = {};
    for (const Row& r : rows) {
        ++per_type[r.rec];
        if (n++ >= 40) continue;
        log::info("Dev script: gimmick 0x{:08X} type {} info {} ctl 0x{:08X} | {:.1f} m | at ({:.1f}, {:.1f}, {:.1f})",
                  r.key, r.rec, r.info, r.ctl, r.d, r.at.x, r.at.y, r.at.z);
    }
    std::string types;
    for (int t = 0; t < 256; ++t) {
        if (per_type[t]) types += std::format("{}type {}: {}", types.empty() ? "" : ", ", t, per_type[t]);
    }
    log::info("Dev script: gimmicks within {:.0f} m of ({:.1f}, {:.1f}, {:.1f}): {} ({}) of {} loaded world actors ({} announced){}",
              radius, me->x, me->y, me->z, n, types.empty() ? "none" : types, loaded, announced,
              center ? ", around a fixed point" : "");
}
namespace {

struct Step {
    enum Kind { C2S, S2C, Wait, Teleport, Poke, Time, Watch, Day, Pad, KillGame, KillFriend, KillHorse, KillAll, MemScan, MemDiff, MemWatch, Advance, FScan, FFilter, FWatch, WaitFile, DScan, DFilter, DWatch, GSnap, GDiff, VtScan, PtrScan, WatchStatus, Key, ClockScan, RideHorse, PrologueDone, GrantXp, GuestHit, DumpItemMove, TpActor, Npcs, KillNear, LootLast, TpWaypoint, DuelHit, ChInvite, ChAccept } kind;
    uintptr_t addr = 0;
    float to[3] = {};
    uint16_t op = 0;
    std::vector<uint8_t> payload;
    uint32_t variant = 0;  // tpanimal: only this variant (0 = any wild animal)
    uint32_t wait_ms = 0;
    std::optional<proto::Vec3> at;  // gimmicks: a fixed center instead of our own position
};

std::string hex_of(const void* p, size_t n) {
    static const char* d = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; ++i) {
        const uint8_t b = static_cast<const uint8_t*>(p)[i];
        s += d[b >> 4];
        s += d[b & 15];
    }
    return s;
}

void replace_all(std::string& s, const std::string& from, const std::string& to) {
    for (size_t at = s.find(from); at != std::string::npos; at = s.find(from, at + to.size())) s.replace(at, from.size(), to);
}

bool parse_hex(const std::string& in, std::vector<uint8_t>& out) {
    std::string h;
    for (char c : in)
        if (std::isxdigit(static_cast<unsigned char>(c))) h += c;
        else if (!std::isspace(static_cast<unsigned char>(c))) return false;
    if (h.size() % 2) return false;
    for (size_t i = 0; i < h.size(); i += 2) out.push_back(static_cast<uint8_t>(std::stoul(h.substr(i, 2), nullptr, 16)));
    return true;
}

std::vector<uint8_t> make_c2s(uint16_t op, const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> pkt(5 + payload.size());
    const uint16_t len = static_cast<uint16_t>(payload.size());
    std::memcpy(pkt.data(), &op, 2);
    pkt[2] = 0;
    std::memcpy(pkt.data() + 3, &len, 2);
    if (!payload.empty()) std::memcpy(pkt.data() + 5, payload.data(), payload.size());
    return pkt;
}

void key_tap(BYTE vk, uint32_t hold_ms) {
    const auto scan = static_cast<BYTE>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    keybd_event(vk, scan, 0, 0);
    Sleep(hold_ms);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

float flat_distance(const proto::Vec3& a, const proto::Vec3& b) {
    const float dx = a.x - b.x, dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

// Co-op+ test kit (user 2026-11-06: "the horse walks up nearby: look around, find it, walk to it and get on"). After
// the script called the horse (a key step before this one), wait until our horse is in the world and has stopped
// coming, step to its side (a teleport ~1.8 m from it, on our side), press the mount key and check our Moves now name
// the horse as their parent. Up to 3 tries, each from where the horse stands then. Logs "ridehorse: MOUNTED" or why not.
void ride_horse(uint32_t timeout_s, BYTE mount_vk) {
    const uint64_t until = GetTickCount64() + uint64_t{timeout_s} * 1000;
    const uint32_t own = capture_own_player_key();
    uint32_t horse = 0;
    proto::Vec3 last{};
    int still = 0, logged = 0;
    while (GetTickCount64() < until) {  // 1. find it, wait until it stands (it walks up after the call)
        horse = capture_horse_present();
        const auto me = game::actor_world_position(own);
        const auto at = horse ? game::actor_world_position(horse) : std::nullopt;
        if (at && me) {
            const float moved = flat_distance(*at, last), away = flat_distance(*at, *me);
            last = *at;
            still = moved < 0.15f ? still + 1 : 0;  // 4 x 250 ms almost still
            if (logged++ % 4 == 0) {
                log::info("Dev script: ridehorse: horse 0x{:08X} {:.1f} m away, moving {:.2f} m / 250 ms", horse, away,
                          moved);
            }
            if (still >= 4 && away < 80.0f) break;
        } else if (logged++ % 8 == 0) {
            log::info("Dev script: ridehorse: no horse of ours in the world yet (template {}, us {})",
                      horse ? "yes" : "no", me ? "found" : "not found");
        }
        Sleep(250);
    }
    if (!horse) {
        log::warn("Dev script: ridehorse: NO HORSE (it never came; was it called?)");
        return;
    }
    for (int attempt = 1; attempt <= 3; ++attempt) {  // 2. go to it and get on
        const auto me = game::actor_world_position(own);
        const auto at = game::actor_world_position(horse);
        if (!me || !at) break;
        const float away = flat_distance(*at, *me);
        if (away > 2.5f) {
            const float k = 1.8f / std::max(away, 0.01f);
            const float x = at->x + (me->x - at->x) * k, z = at->z + (me->z - at->z) * k;
            const bool ok = revive_teleport_to(x, at->y + 0.2f, z);
            log::info("Dev script: ridehorse: try {}: stepping next to the horse ({:.1f} m away){}", attempt, away,
                      ok ? "" : " (teleport NOT done)");
            Sleep(1500);
        }
        key_tap(mount_vk, 120);
        for (int i = 0; i < 40 && !capture_riding(); ++i) Sleep(100);  // the mount animation takes ~2 s
        if (capture_riding()) {
            log::info("Dev script: ridehorse: MOUNTED (try {})", attempt);
            return;
        }
        log::info("Dev script: ridehorse: try {}: not riding after key 0x{:02X}", attempt, mount_vk);
    }
    log::warn("Dev script: ridehorse: NOT MOUNTED after 3 tries");
}

}  // namespace

int dev_script_run(const std::string& path, uint32_t own_player, float x, float y, float z) {
    std::ifstream f(path);
    if (!f) {
        log::warn("Dev script: cannot read {}", path);
        return -1;
    }
    const uint32_t user = capture_own_user_key();
    const float pos[3] = {x, y, z};
    std::vector<Step> steps;
    std::string line;
    int lineno = 0;
    while (std::getline(f, line)) {
        ++lineno;
        if (const auto hash = line.find('#'); hash != std::string::npos) line.resize(hash);
        std::istringstream in(line);
        std::string kind;
        if (!(in >> kind)) continue;
        Step st{};
        if (kind == "wait") {
            in >> st.wait_ms;
            st.kind = Step::Wait;
            st.wait_ms = std::min<uint32_t>(st.wait_ms, 10000);
            steps.push_back(st);
            continue;
        }
        if (kind == "watch") {
            std::string a;
            int len = 4, hits = 8;
            in >> a >> len >> hits;
            st.kind = Step::Watch;
            st.addr = static_cast<uintptr_t>(std::stoull(a, nullptr, 16));
            st.to[0] = static_cast<float>(len ? len : 4);
            st.to[1] = static_cast<float>(hits ? hits : 8);
            steps.push_back(st);
            continue;
        }
        if (kind == "pad") {  // pad <hex buttons (input/pad_input.h)> <ms> [rx ry]: a simulated pad press, with the
                              // right stick held at (rx, ry) if given (XInput range, +y up); hex bits 16 / 17 = LT / RT
            std::string b;
            in >> b >> st.wait_ms;
            int rx = 0, ry = 0;
            if (in >> rx >> ry) {
                st.to[0] = static_cast<float>(rx);
                st.to[1] = static_cast<float>(ry);
                st.to[2] = 1.0f;
            }
            st.kind = Step::Pad;
            try {  // a typo here threw on the network loop and ended the co-op loop (review, 2026-12-02)
                st.addr = static_cast<uintptr_t>(std::stoul(b, nullptr, 16));
            } catch (...) {
                log::warn("Dev script: pad: '{}' is not hex buttons: line skipped", b);
                continue;
            }
            steps.push_back(st);
            continue;
        }
        if (kind == "killgame") {  // killgame [animal name]: KillCheatReq on a loaded wild animal (coop_hunt.h)
            st.kind = Step::KillGame;
            std::string name;
            std::getline(in >> std::ws, name);
            while (!name.empty() && (name.back() == '\r' || name.back() == ' ')) name.pop_back();
            st.payload.assign(name.begin(), name.end());
            steps.push_back(st);
            continue;
        }
        // killfriend: KillCheatReq on the other player's character (the key the server gave it in this session, from
        // its character load; 2026-11-22: pp44-loot had 0xA0100067, the checklist's revive step named 0xA0100066).
        if (kind == "killfriend") {
            st.kind = Step::KillFriend;
            steps.push_back(st);
            continue;
        }
        if (kind == "duelhit") {  // duelhit: one duel hit on our own player through the real path (TEST ONLY)
            st.kind = Step::DuelHit;
            steps.push_back(st);
            continue;
        }
        // B13 (TEST ONLY): challenge <stage, decimal>: an invite as the picker sends it; acceptch: accept the one received.
        if (kind == "challenge") {
            uint32_t stage = 0;
            in >> stage;
            st.kind = Step::ChInvite;
            st.variant = stage;
            steps.push_back(st);
            continue;
        }
        if (kind == "acceptch") {
            st.kind = Step::ChAccept;
            steps.push_back(st);
            continue;
        }
        // killhorse (T25, 2026-11-22): KillCheatReq on the horse the layer counts as ours (after a horse call), e.g.
        // while we ride it: does the other game see it die and us on foot?
        if (kind == "killhorse") {
            st.kind = Step::KillHorse;
            steps.push_back(st);
            continue;
        }
        if (kind == "memscan") {  // memscan <hex pattern>: find it in read/write memory (dev_memscan.h)
            std::string h;
            in >> h;
            st.kind = Step::MemScan;
            if (!parse_hex(h, st.payload)) continue;
            steps.push_back(st);
            continue;
        }
        if (kind == "advance") {  // advance <hex mission key>: the quest server advances it (quest_events.h)
            std::string k;
            in >> k;
            st.kind = Step::Advance;
            st.addr = static_cast<uintptr_t>(std::stoul(k, nullptr, 16));
            steps.push_back(st);
            continue;
        }
        if (kind == "waitfile") {  // waitfile <path>: wait (up to 5 min) until a test driver creates it, then delete it
            std::string f;
            std::getline(in >> std::ws, f);
            st.kind = Step::WaitFile;
            st.payload.assign(f.begin(), f.end());
            steps.push_back(st);
            continue;
        }
        if (kind == "dscan" || kind == "dfilter") {  // dscan / dfilter <lo> <hi>: the same for doubles
            in >> st.to[0] >> st.to[1];
            st.kind = kind == "dscan" ? Step::DScan : Step::DFilter;
            steps.push_back(st);
            continue;
        }
        if (kind == "dwatch") {
            in >> st.wait_ms;
            st.kind = Step::DWatch;
            steps.push_back(st);
            continue;
        }
        if (kind == "fscan") {  // fscan <float> [hi]: every float equal to it, or within [float, hi] (dev_memscan.h)
            in >> st.to[0];
            if (!(in >> st.to[1])) st.to[1] = st.to[0];
            st.kind = Step::FScan;
            steps.push_back(st);
            continue;
        }
        if (kind == "ffilter") {  // ffilter <lo> <hi>: keep those now within [lo, hi]
            in >> st.to[0] >> st.to[1];
            st.kind = Step::FFilter;
            steps.push_back(st);
            continue;
        }
        if (kind == "fwatch") {  // fwatch <hits>: hardware write watch on the first four left
            in >> st.wait_ms;
            st.kind = Step::FWatch;
            steps.push_back(st);
            continue;
        }
        if (kind == "guesthit") {  // guesthit <hex attack hash> <frame>: a blow of ours on the nearest enemy copy
            std::string h;
            in >> h >> st.wait_ms;
            st.kind = Step::GuestHit;
            st.addr = static_cast<uintptr_t>(std::stoull(h, nullptr, 16));
            steps.push_back(st);
            continue;
        }
        if (kind == "grantxp") {  // grantxp <sub-level key> <amount>: our server adds experience (quest_advance.h)
            st.kind = Step::GrantXp;
            uint32_t key = 0;
            uint64_t amount = 0;
            in >> key >> amount;
            st.addr = key;
            st.wait_ms = static_cast<uint32_t>(amount);
            steps.push_back(st);
            continue;
        }
        if (kind == "prologuedone") {  // prologuedone: as the Co-op page's "My prologue is done" (prologue_hold.h)
            st.kind = Step::PrologueDone;
            steps.push_back(st);
            continue;
        }
        if (kind == "ridehorse") {  // ridehorse [timeout s] [hex mount vk]: find our called horse, go to it, get on
            st.kind = Step::RideHorse;
            std::string vk;
            if (!(in >> st.wait_ms)) st.wait_ms = 30;
            st.addr = (in >> vk) ? static_cast<uintptr_t>(std::stoull(vk, nullptr, 16)) : 0x45;  // E (Ride on 3479)
            steps.push_back(st);
            continue;
        }
        if (kind == "key") {  // key <hex vk> <hold ms>: a key press from inside the game (as coop_worlds.cpp sends)
            std::string a;
            in >> a >> st.wait_ms;
            st.kind = Step::Key;
            st.addr = static_cast<uintptr_t>(std::stoull(a, nullptr, 16));
            steps.push_back(st);
            continue;
        }
        if (kind == "watchstatus") {  // watchstatus <hex offset> <len> <hits>: our status component (dev_memscan.h)
            std::string a;
            int len = 1, hits = 6;
            in >> a >> len >> hits;
            st.kind = Step::WatchStatus;
            st.addr = static_cast<uintptr_t>(std::stoull(a, nullptr, 16));
            st.to[0] = static_cast<float>(len ? len : 1);
            st.to[1] = static_cast<float>(hits ? hits : 6);
            steps.push_back(st);
            continue;
        }
        if (kind == "ptrscan") {  // ptrscan <hex actor key>: globals pointing at that actor (dev_memscan.h)
            std::string a;
            in >> a;
            st.kind = Step::PtrScan;
            st.addr = static_cast<uintptr_t>(std::stoull(a, nullptr, 16));
            steps.push_back(st);
            continue;
        }
        if (kind == "clockscan") {  // clockscan: values that run like the game's clock (dev_memscan.h)
            st.kind = Step::ClockScan;
            steps.push_back(st);
            continue;
        }
        if (kind == "gsnap" || kind == "gdiff") {  // gsnap / gdiff N: the exe's .data, before / after (dev_memscan.h)
            st.kind = kind == "gsnap" ? Step::GSnap : Step::GDiff;
            in >> st.wait_ms;
            steps.push_back(st);
            continue;
        }
        if (kind == "vtscan") {  // vtscan <hex vtable rva>: globals pointing at such an object (dev_memscan.h)
            std::string a;
            in >> a;
            st.kind = Step::VtScan;
            st.addr = static_cast<uintptr_t>(std::stoull(a, nullptr, 16));
            steps.push_back(st);
            continue;
        }
        if (kind == "memdiff") {  // memdiff: which bytes around the memscan matches changed since
            st.kind = Step::MemDiff;
            steps.push_back(st);
            continue;
        }
        if (kind == "memwatch") {  // memwatch <rel> <hex value> <len> <hits> [nth]: hardware watch on a match
            std::string v;
            int rel = 0, len = 1, hits = 4, nth = 0;
            in >> rel >> v >> len >> hits >> nth;
            if (!parse_hex(v, st.payload)) continue;
            st.kind = Step::MemWatch;
            st.to[0] = static_cast<float>(rel);
            st.to[1] = static_cast<float>(len);
            st.to[2] = static_cast<float>(hits);
            st.wait_ms = static_cast<uint32_t>(nth);
            steps.push_back(st);
            continue;
        }
        if (kind == "trade3111") {  // trade3111 <item hex> <count> <receiver hex> <inventory hex> <entry> [slot hex]
            std::string item, count, recv, inv, entry, slot = "FFFF";
            in >> item >> count >> recv >> inv >> entry;
            if (in >> slot) {}
            try {
                st.kind = Step::C2S;
                st.op = 2238;
                st.addr = 0x3111;  // marks the giver key to fill in at run time
                const uint32_t it = static_cast<uint32_t>(std::stoul(item, nullptr, 16));
                const uint64_t n = std::stoull(count);
                const uint32_t rv = static_cast<uint32_t>(std::stoul(recv, nullptr, 16));
                const uint16_t iv = static_cast<uint16_t>(std::stoul(inv, nullptr, 16));
                const uint32_t en = static_cast<uint32_t>(std::stoul(entry));
                const uint16_t sl = static_cast<uint16_t>(std::stoul(slot, nullptr, 16));
                const uint16_t b = 0xFFFF;
                st.payload.resize(30);
                std::memcpy(&st.payload[0], &it, 4);
                std::memcpy(&st.payload[4], &b, 2);
                std::memcpy(&st.payload[6], &n, 8);
                // giver @14 (filled at run time), receiver @18
                std::memcpy(&st.payload[18], &rv, 4);
                std::memcpy(&st.payload[22], &iv, 2);
                std::memcpy(&st.payload[24], &sl, 2);
                std::memcpy(&st.payload[26], &en, 4);
            } catch (...) {
                log::warn("Dev script: line {} needs trade3111 <item hex> <count> <receiver hex> <inventory hex> <entry> "
                          "[slot hex]", lineno);
                continue;
            }
            steps.push_back(std::move(st));
            continue;
        }
        if (kind == "dumpitemmove") {  // dumpitemmove: B11, 3111's item-move definitions (read only)
            st.kind = Step::DumpItemMove;
            steps.push_back(st);
            continue;
        }
        if (kind == "killall") {  // killall: KillCheatReq on every loaded actor but animals (live quest research)
            st.kind = Step::KillAll;
            steps.push_back(st);
            continue;
        }
        if (kind == "day") {
            st.kind = Step::Day;
            in >> st.to[0];
            steps.push_back(st);
            continue;
        }
        if (kind == "time") {
            char colon = 0;
            if (!(in >> st.to[0] >> colon >> st.to[1]) || colon != ':') {
                log::warn("Dev script: line {} needs time hh:mm", lineno);
                continue;
            }
            st.kind = Step::Time;
            steps.push_back(st);
            continue;
        }
        if (kind == "poke") {
            std::string a, rest;
            in >> a;
            std::getline(in, rest);
            st.kind = Step::Poke;
            st.addr = static_cast<uintptr_t>(std::stoull(a, nullptr, 16));
            if (!st.addr || !parse_hex(rest, st.payload) || st.payload.empty()) {
                log::warn("Dev script: line {} needs poke <hex address> <hex bytes>", lineno);
                continue;
            }
            steps.push_back(std::move(st));
            continue;
        }
        if (kind == "killnear" || kind == "lootlast") {
            st.kind = kind == "killnear" ? Step::KillNear : Step::LootLast;
            float r = 15.0f;
            in >> r;
            st.to[0] = r > 0 ? r : 15.0f;
            steps.push_back(std::move(st));
            continue;
        }
        if (kind == "vehicles") {  // vehicles [radius m, default 300]: the NPC mounts / vehicles near us (log only)
            st.kind = Step::Npcs;
            float r = 300.0f;
            in >> r;
            st.to[0] = r > 0 ? r : 300.0f;
            st.to[1] = -1.0f;  // log_vehicles_near, not log_npcs_near
            steps.push_back(st);
            continue;
        }
        if (kind == "gimmicks") {  // gimmicks [radius m, default 60] [x y z]: the loaded world objects near us, or
            st.kind = Step::Npcs;  // near a fixed point (cs163b: standing on the shrine stall's floor our own
            float r = 60.0f;       // position read near the origin), log only
            in >> r;
            st.to[0] = r > 0 ? r : 60.0f;
            st.to[1] = -2.0f;  // log_gimmicks_near
            proto::Vec3 c;
            if (in >> c.x >> c.y >> c.z) st.at = c;
            steps.push_back(st);
            continue;
        }
        if (kind == "npcs") {  // npcs [radius m, default 40]: the loaded NPC actors near us, nearest first (log only)
            st.kind = Step::Npcs;
            float r = 40.0f, from = 0.0f;  // npcs [radius] [from]: only those at least `from` m away
            in >> r >> from;
            st.to[0] = r > 0 ? r : 40.0f;
            st.to[1] = from > 0 ? from : 0.0f;
            steps.push_back(std::move(st));
            continue;
        }
        if (kind == "tpnear") {  // tpnear [radius] [n]: 1 m beside the n-th nearest living person (0 = nearest)
            st.kind = Step::TpActor;
            st.addr = 0xFFFFFFFEu;
            float r = 40.0f, n = 0.0f;
            in >> r >> n;
            st.to[0] = r > 0 ? r : 40.0f;
            st.to[1] = n > 0 ? n : 0.0f;
            steps.push_back(std::move(st));
            continue;
        }
        if (kind == "tpanimal") {  // tpanimal [radius] [hex variant]: 1 m beside the nearest living wild animal (the
            st.kind = Step::TpActor;  // catch rule's test, 2026-11-18: a partridge is variant F454C)
            st.addr = 0xFFFFFFFDu;
            float r = 40.0f, minhp = 0.0f;  // [min hp]: cs65b took a fly (5 HP); the catchable animals are bigger
            std::string v, strict;  // [strict]: never a critter of unknown variant (cs69d-f: deer, uncatchable)
            in >> r >> v >> minhp >> strict;
            st.to[0] = r > 0 ? r : 40.0f;
            st.to[1] = minhp > 0 ? minhp : 0.0f;
            st.to[2] = strict == "strict" ? 1.0f : 0.0f;
            if (v == "0") v.clear();
            if (!v.empty()) st.variant = static_cast<uint32_t>(std::strtoul(v.c_str(), nullptr, 16));
            steps.push_back(std::move(st));
            continue;
        }
        if (kind == "tpvehicle") {  // tpvehicle [radius] [n]: 1 m beside the n-th nearest NPC vehicle / mount (type 5 or
            st.kind = Step::TpActor;  // 6; 2026-11-19, the passenger test: Borque's cart was type 5 with a type 3 driver)
            st.addr = 0xFFFFFFFCu;
            float r = 60.0f, n = 0.0f, t = 0.0f;  // [type]: 5 or 6 only (cs69a: type 6 were small animals)
            std::string mk;  // [min key, hex] (2026-11-21): a wild horse spawns late (Borque's 0xB0102082 after 16 min),
            in >> r >> n >> t >> mk;  // the bandits' horses at the start are 0xB01000Dx: skip keys below it
            st.to[0] = r > 0 ? r : 60.0f;
            st.to[1] = n > 0 ? n : 0.0f;
            st.to[2] = t;
            st.variant = mk.empty() ? 0u : static_cast<uint32_t>(std::strtoul(mk.c_str(), nullptr, 16));
            steps.push_back(std::move(st));
            continue;
        }
        if (kind == "tphorse") {  // tphorse: 1 m beside the horse the layer counts as ours (after a horse call)
            st.kind = Step::TpActor;  // tphorse far: wherever it is (B06, 2026-11-22: the host's horse stays ~500 m
            st.addr = 0xFFFFFFFFu;    // from the Rodbel dock and does not answer the call there)
            std::string w;
            st.to[0] = (in >> w) && w == "far" ? 1.0f : 0.0f;
            steps.push_back(std::move(st));
            continue;
        }
        if (kind == "tpfriend") {  // tpfriend: 1 m beside the other player's character (its key from its load here)
            st.kind = Step::TpActor;
            st.addr = 0xFFFFFFFBu;
            steps.push_back(st);
            continue;
        }
        if (kind == "tpkill" || kind == "tpactor") {  // tpactor <hex key>: 1 m beside a loaded actor; tpkill: beside
            st.kind = Step::TpActor;                    // the animal the last killgame killed
            st.addr = 0;
            std::string h;
            if (kind == "tpactor" && (!(in >> h) || (st.addr = std::strtoull(h.c_str(), nullptr, 16)) == 0)) {
                log::warn("Dev script: line {} needs tpactor <hex actor key>", lineno);
                continue;
            }
            steps.push_back(st);
            continue;
        }
        // tpwp [dx dz] (T41, 2026-11-22): to the race finish (a map waypoint, the host's first), so a race test can
        // reach a point it only learns in the run. Its height: the waypoint's when it is within 100 m of where we
        // started, else ours (a map waypoint's y may be 0).
        if (kind == "tpwp") {
            st.kind = Step::TpWaypoint;
            in >> st.to[0] >> st.to[2];
            st.to[1] = pos[1];
            steps.push_back(st);
            continue;
        }
        if (kind == "tp" || kind == "tprel") {  // tprel dx dy dz: from where we stood when the script started
            st.kind = Step::Teleport;
            if (!(in >> st.to[0] >> st.to[1] >> st.to[2])) {
                log::warn("Dev script: line {} needs {} x y z", lineno, kind);
                continue;
            }
            if (kind == "tprel") {
                for (int i = 0; i < 3; ++i) st.to[i] += pos[i];
            }
            steps.push_back(st);
            continue;
        }
        unsigned op = 0;
        if ((kind != "c2s" && kind != "s2c") || !(in >> op)) {
            log::warn("Dev script: line {} not understood", lineno);
            continue;
        }
        std::string rest;
        std::getline(in, rest);
        replace_all(rest, "{P}", hex_of(&own_player, 4));
        replace_all(rest, "{U}", hex_of(&user, 4));
        replace_all(rest, "{POS}", hex_of(pos, 12));
        if (!parse_hex(rest, st.payload)) {
            log::warn("Dev script: line {} has a bad hex payload", lineno);
            continue;
        }
        st.kind = kind == "c2s" ? Step::C2S : Step::S2C;
        st.op = static_cast<uint16_t>(op);
        steps.push_back(std::move(st));
    }
    int packets = 0;
    for (const auto& st : steps) packets += st.kind != Step::Wait;
    log::info("Dev script: {} packets from {}", packets, path);
    std::thread([steps = std::move(steps)] {
        for (const auto& st : steps) {
            if (st.kind == Step::Wait) {
                Sleep(st.wait_ms);
            } else if (st.kind == Step::Watch) {
                dev_watch_start(st.addr, static_cast<int>(st.to[0]), static_cast<int>(st.to[1]));
            } else if (st.kind == Step::Pad) {
                // Bits 16 / 17 of the hex value: LT / RT fully pulled (2026-12-02: "pad 10000 1500" = aim, then cast).
                const auto trig = static_cast<uint8_t>((st.addr >> 16) & 3);
                // The press lasts 40 ms past the line's sleep, so a button held across lines stays held (review,
                // 2026-12-02: the press's end from GetTickCount64 came 0-31 ms before the next line's press, a frame
                // with nothing pressed); the next line's press replaces this one.
                const uint32_t hold = (st.wait_ms ? st.wait_ms : 150) + 40;
                if (st.to[2] != 0.0f) {
                    input::dev_pad_press(static_cast<uint16_t>(st.addr), hold,
                                         static_cast<int16_t>(st.to[0]), static_cast<int16_t>(st.to[1]), trig);
                    log::info("Dev script: pad 0x{:04X} for {} ms, right stick ({}, {})", st.addr, st.wait_ms,
                              static_cast<int>(st.to[0]), static_cast<int>(st.to[1]));
                } else {
                    input::dev_pad_press(static_cast<uint16_t>(st.addr), hold, trig);
                    log::info("Dev script: pad 0x{:04X} for {} ms", st.addr, st.wait_ms);
                }
                Sleep(st.wait_ms ? st.wait_ms : 150);
            } else if (st.kind == Step::MemScan) {
                dev_memscan(st.payload);
            } else if (st.kind == Step::Advance) {
                quest_events_request_advance(static_cast<uint32_t>(st.addr));
                log::info("Dev script: advance {:08X}", st.addr);
            } else if (st.kind == Step::WaitFile) {
                const std::string f(st.payload.begin(), st.payload.end());
                int i = 0;
                for (; i < 3000 && GetFileAttributesA(f.c_str()) == INVALID_FILE_ATTRIBUTES; ++i) Sleep(100);
                DeleteFileA(f.c_str());
                log::info("Dev script: waitfile {} {}", f, i < 3000 ? "found" : "timed out");
            } else if (st.kind == Step::DScan) {
                dev_dscan(st.to[0], st.to[1]);
            } else if (st.kind == Step::DFilter) {
                dev_dfilter(st.to[0], st.to[1]);
            } else if (st.kind == Step::DWatch) {
                dev_dwatch(static_cast<int>(st.wait_ms ? st.wait_ms : 6));
            } else if (st.kind == Step::FScan) {
                dev_fscan_range(st.to[0], st.to[1]);
            } else if (st.kind == Step::FFilter) {
                dev_ffilter(st.to[0], st.to[1]);
            } else if (st.kind == Step::FWatch) {
                dev_fwatch(static_cast<int>(st.wait_ms ? st.wait_ms : 8));
            } else if (st.kind == Step::Key) {
                const auto vk = static_cast<BYTE>(st.addr);
                const auto scan = static_cast<BYTE>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
                keybd_event(vk, scan, 0, 0);
                Sleep(st.wait_ms ? st.wait_ms : 60);
                keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
                log::info("Dev script: key 0x{:02X} ({} ms)", vk, st.wait_ms);
            } else if (st.kind == Step::GuestHit) {
                const bool ok = guest_hits_dev_hit(static_cast<uint32_t>(st.addr), st.wait_ms);
                log::info("Dev script: guesthit {:08X}/{}{}", st.addr, st.wait_ms, ok ? "" : " - no enemy copy within 150 m");
            } else if (st.kind == Step::GrantXp) {
                const bool ok = quest_advance_grant_xp(static_cast<uint32_t>(st.addr), st.wait_ms);
                log::info("Dev script: grantxp {} +{}{}", st.addr, st.wait_ms, ok ? " (queued)" : " NOT queued");
            } else if (st.kind == Step::PrologueDone) {
                prologue_done_now();
                log::info("Dev script: prologue done");
            } else if (st.kind == Step::RideHorse) {
                ride_horse(std::min<uint32_t>(st.wait_ms, 120), static_cast<BYTE>(st.addr));
            } else if (st.kind == Step::WatchStatus) {
                dev_watch_status(static_cast<int>(st.addr), static_cast<int>(st.to[0]), static_cast<int>(st.to[1]));
            } else if (st.kind == Step::PtrScan) {
                dev_ptrscan(static_cast<uint32_t>(st.addr));
            } else if (st.kind == Step::ClockScan) {
                dev_clockscan();
            } else if (st.kind == Step::DumpItemMove) {
                dev_dump_item_move();
            } else if (st.kind == Step::GSnap) {
                dev_gsnap();
            } else if (st.kind == Step::GDiff) {
                dev_gdiff(static_cast<int>(st.wait_ms));
            } else if (st.kind == Step::VtScan) {
                dev_vtscan(static_cast<uint32_t>(st.addr));
            } else if (st.kind == Step::MemDiff) {
                dev_memdiff();
            } else if (st.kind == Step::MemWatch) {
                dev_memwatch(static_cast<int>(st.to[0]), st.payload, static_cast<int>(st.to[1]),
                             static_cast<int>(st.to[2]), static_cast<int>(st.wait_ms));
            } else if (st.kind == Step::KillGame) {
                hunt_dev_kill(std::string(st.payload.begin(), st.payload.end()));
            } else if (st.kind == Step::DuelHit) {
                log::info("Dev script: duelhit: {}", hits_dev_duel_hit());
            } else if (st.kind == Step::ChInvite) {
                log::info("Dev script: challenge {} (TEST ONLY: the picker's invite)", st.variant);
                activity_dev_invite(st.variant);
            } else if (st.kind == Step::ChAccept) {
                log::info("Dev script: acceptch (TEST ONLY: accept the challenge received)");
                activity_dev_accept();
            } else if (st.kind == Step::KillFriend) {
                const uint32_t friend_key = capture_other_player_key();
                if (!friend_key) {
                    log::info("Dev script: killfriend: the other player's character is not known yet (no load seen)");
                } else {
                    std::vector<uint8_t> pay(8, 0);  // KillCheatReq: u32 key | u32 option (0 = at once)
                    std::memcpy(pay.data(), &friend_key, 4);
                    const bool ok = sniffer_inject_c2s(make_c2s(2303, pay));
                    log::info("Dev script: killfriend: KillCheatReq on the other player's character 0x{:08X}{}", friend_key,
                              ok ? "" : " NOT sent");
                }
            } else if (st.kind == Step::KillHorse) {
                const uint32_t horse = capture_horse_present();
                if (!horse) {
                    log::info("Dev script: killhorse: no horse of ours is known (call it first)");
                } else {
                    std::vector<uint8_t> pay(8, 0);  // KillCheatReq: u32 key | u32 option (0 = at once)
                    std::memcpy(pay.data(), &horse, 4);
                    const bool ok = sniffer_inject_c2s(make_c2s(2303, pay));
                    log::info("Dev script: killhorse: KillCheatReq on our horse 0x{:08X}{}", horse, ok ? "" : " NOT sent");
                }
            } else if (st.kind == Step::KillAll) {
                int sent = 0;
                for (const auto& [key, variant] : enemy_loaded_variants()) {
                    if (hunt_animal_name(variant) || (key & 0xFF000000) != 0xB0000000 || sent >= 40) continue;
                    std::vector<uint8_t> pay(8, 0);  // KillCheatReq: u32 key | u32 option (0 = at once)
                    std::memcpy(pay.data(), &key, 4);
                    sent += sniffer_inject_c2s(make_c2s(2303, pay)) ? 1 : 0;
                    log::info("Dev script: KillCheatReq on 0x{:08X} (variant {})", key, variant);
                    Sleep(150);
                }
                log::info("Dev script: killall sent {}", sent);
            } else if (st.kind == Step::Day) {
                time_sync_dev_add_days(static_cast<int>(st.to[0]));
            } else if (st.kind == Step::Time) {
                time_sync_dev_set(static_cast<int>(st.to[0]), static_cast<int>(st.to[1]));
            } else if (st.kind == Step::Poke) {
                MEMORY_BASIC_INFORMATION mbi{};
                const bool ok = VirtualQuery(reinterpret_cast<void*>(st.addr), &mbi, sizeof mbi) &&
                                mbi.State == MEM_COMMIT && (mbi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE));
                if (ok) std::memcpy(reinterpret_cast<void*>(st.addr), st.payload.data(), st.payload.size());
                log::info("Dev script: poke 0x{:X} ({} bytes){}", st.addr, st.payload.size(), ok ? "" : " REFUSED (not writable)");
            } else if (st.kind == Step::KillNear) {
                kill_nearest_person(st.to[0]);
            } else if (st.kind == Step::LootLast) {
                loot_last_killed();
            } else if (st.kind == Step::Npcs) {
                if (st.to[1] < -1.5f) log_gimmicks_near(st.to[0], st.at);
                else if (st.to[1] < 0.0f) log_vehicles_near(st.to[0]);
                else log_npcs_near(st.to[0], st.to[1]);
            } else if (st.kind == Step::TpActor) {
                uint32_t key = st.addr == 0xFFFFFFFFu   ? capture_horse_present()
                               : st.addr == 0xFFFFFFFBu ? capture_other_player_key()
                               : st.addr == 0xFFFFFFFEu || st.addr == 0xFFFFFFFDu || st.addr == 0xFFFFFFFCu ? 0
                               : st.addr                ? static_cast<uint32_t>(st.addr)
                                                        : hunt_dev_last_kill();
                // 2026-11-23 (cs102): in the shared world the joined player's layer never learns the other player's
                // key from a load ("teleport beside actor 0x00000000: NOT loaded"); the host's character is 0xA0100001
                // in every run, so a game whose own character is another key is the joined one: the friend is that.
                if (st.addr == 0xFFFFFFFBu && !key) {
                    const uint32_t own = capture_own_player_key();
                    if (own && own != 0xA0100001u) key = 0xA0100001u;
                }
                if (st.addr == 0xFFFFFFFEu) {  // tpnear: the n-th nearest living person
                    std::optional<proto::Vec3> me;
                    int loaded = 0, n = static_cast<int>(st.to[1]);
                    for (const NpcRow& r : npcs_near(st.to[0], 1.5f, me, loaded)) {
                        if (hunt_animal_name(r.variant) || r.hp_max < 40.0f || r.hp <= 0.0f) continue;  // 40+: people, not critters (op2)
                        if (n-- > 0) continue;
                        key = r.key;
                        log::info("Dev script: tpnear: 0x{:08X} variant 0x{:08X}, {:.1f} m, hp {:.0f}/{:.0f}", r.key,
                                  r.variant, r.d, r.hp, r.hp_max);
                        break;
                    }
                    if (!key) log::info("Dev script: tpnear: no living person within {:.0f} m", st.to[0]);
                }
                if (st.addr == 0xFFFFFFFCu) {  // tpvehicle: the n-th nearest NPC vehicle / mount
                    std::optional<proto::Vec3> me;
                    int loaded = 0, n = static_cast<int>(st.to[1]);
                    for (const NpcRow& r : npcs_near(st.to[0], 0.5f, me, loaded)) {
                        if (r.type != 5 && r.type != 6) continue;
                        if (st.to[2] > 0.0f && r.type != static_cast<int>(st.to[2])) continue;
                        if (st.variant && r.key < st.variant) continue;  // [min key]
                        if (n-- > 0) continue;
                        key = r.key;
                        log::info("Dev script: tpvehicle: 0x{:08X} type {} variant 0x{:08X}, {:.1f} m", r.key, r.type,
                                  r.variant, r.d);
                        break;
                    }
                    if (!key) log::info("Dev script: tpvehicle: no NPC vehicle within {:.0f} m{} ({} NPC actors loaded)",
                                        st.to[0], st.variant ? std::format(" with a key from 0x{:08X}", st.variant)
                                                             : std::string(), loaded);
                }
                if (st.addr == 0xFFFFFFFDu) {  // tpanimal: the nearest living wild animal (of that variant)
                    std::optional<proto::Vec3> me;
                    int loaded = 0;
                    for (const NpcRow& r : npcs_near(st.to[0], 0.5f, me, loaded)) {
                        // cs65a (2026-11-18): on the guest the host server's batched records leave most variants
                        // unknown (0, npcs_near); a living NPC of unknown variant under 40 HP is a critter then (people
                        // have 40+, tpnear's line), whatever variant was asked.
                        const bool critter = r.variant == 0 && r.hp_max > 0.0f && r.hp_max < 40.0f;
                        const char* name = critter ? "critter (variant unknown)" : hunt_animal_name(r.variant);
                        // cs68c (2026-11-19): on the host the catchable fowl (0xF454D / 0xF4626, 5 HP) have no name in
                        // the hunting table; a variant asked for by number is taken without one.
                        if (!name && st.variant && r.variant == st.variant && r.hp_max > 0.0f) name = "animal (asked by variant)";
                        if (!name || r.hp <= 0.0f || r.hp_max < st.to[1] ||
                            ((!critter || st.to[2] > 0.0f) && st.variant && r.variant != st.variant))
                            continue;
                        key = r.key;
                        log::info("Dev script: tpanimal: 0x{:08X} {} variant 0x{:08X}, {:.1f} m, hp {:.0f}/{:.0f}", r.key, name,
                                  r.variant, r.d, r.hp, r.hp_max);
                        break;
                    }
                    if (!key)
                        log::info("Dev script: tpanimal: no living wild animal{} within {:.0f} m ({} NPC actors loaded)",
                                  st.variant ? std::format(" of variant 0x{:X}", st.variant) : std::string(), st.to[0], loaded);
                }
                auto at = key ? game::actor_world_position(key) : std::nullopt;
                // 2026-11-23 (cs105g): on the guest a critter's position read (-0.0, 1.8, 0.2) and tpanimal took the
                // joined player to the world's origin. A target within 100 m of (0, 0) is no place to go.
                if (at && std::fabs(at->x) < 100.0f && std::fabs(at->z) < 100.0f) {
                    log::info("Dev script: tp to 0x{:08X} refused: its position ({:.1f}, {:.1f}, {:.1f}) is the world's origin "
                              "(not a real place)", key, at->x, at->y, at->z);
                    at = std::nullopt;
                }
                // mc1 (2026-11-11): "our horse" can be a horse that never came (the host's stood 430 m away in a
                // town and the script went there). A called horse is near: farther than 60 m is not a hop.
                if (at && st.addr == 0xFFFFFFFFu) {
                    const auto me = game::actor_world_position(capture_own_player_key());
                    const float d = me ? std::sqrt((at->x - me->x) * (at->x - me->x) + (at->z - me->z) * (at->z - me->z)) : 0.0f;
                    if (d > 60.0f && st.to[0] > 0.5f) {
                        log::info("Dev script: tphorse far: our horse 0x{:08X} is {:.0f} m away: going to it", key, d);
                    } else if (d > 60.0f) {
                        log::info("Dev script: tphorse: our horse 0x{:08X} is {:.0f} m away (it did not come): not teleported", key, d);
                        continue;
                    }
                }
                if (at) revive_teleport_to(at->x + 1.0f, at->y + 0.5f, at->z, 0.8f);  // right beside it (pp17)
                log::info("Dev script: teleport beside actor 0x{:08X}: {}", key,
                          at ? std::format("({:.1f}, {:.1f}, {:.1f})", at->x, at->y, at->z) : std::string("NOT loaded"));
            } else if (st.kind == Step::TpWaypoint) {
                if (const auto wp = race_any_waypoint()) {
                    const float y = std::fabs((*wp)[1] - st.to[1]) < 100.0f ? (*wp)[1] : st.to[1];
                    revive_teleport_to((*wp)[0] + st.to[0], y + 0.5f, (*wp)[2] + st.to[2]);
                    log::info("Dev script: tpwp: to the waypoint ({:.0f}, {:.0f}, {:.0f}) + ({:.0f}, {:.0f})", (*wp)[0],
                              (*wp)[1], (*wp)[2], st.to[0], st.to[2]);
                } else {
                    log::info("Dev script: tpwp: no map waypoint is set");
                }
            } else if (st.kind == Step::Teleport) {
                revive_teleport_to(st.to[0], st.to[1], st.to[2]);
                log::info("Dev script: teleport to ({:.0f}, {:.0f}, {:.0f})", st.to[0], st.to[1], st.to[2]);
            } else if (st.kind == Step::C2S) {
                std::vector<uint8_t> pl = st.payload;
                if (st.addr == 0x3111 && pl.size() == 30) {  // trade3111: the giver = our character, now
                    const uint32_t me = capture_own_player_key();
                    std::memcpy(&pl[14], &me, 4);
                    uint32_t rv = 0;
                    std::memcpy(&rv, &pl[18], 4);
                    if (!rv) std::memcpy(&pl[18], &me, 4);  // receiver 0 = ourselves (the single-player move)
                    log::info("Dev script: trade3111 giver 0x{:08X} receiver 0x{:08X}", me, rv ? rv : me);
                }
                const bool ok = sniffer_inject_c2s(make_c2s(st.op, pl));
                log::info("Dev script: c2s {} ({} bytes){}", st.op, st.payload.size(), ok ? "" : " NOT sent");
            } else {
                puppet_inject_s2c_batch({{st.op, st.payload}});
                log::info("Dev script: s2c {} ({} bytes)", st.op, st.payload.size());
            }
        }
    }).detach();
    return packets;
}

}  // namespace cdmp::net
