// Co-op+ (2026-12-01): story_double.h.
#include "mod/session2/story_double.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <format>
#include <iterator>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "mod/game/actor_lookup.h"
#include "mod/game/safe_memory.h"
#include "mod/log.h"
#include "mod/session2/guest_seq_route.h"
#include "mod/session2/observer_seq_copy.h"
#include "mod/session2/observer_seq_copy_logic.h"
#include "mod/session2/server.h"

namespace cdmp::session2 {
namespace {

constexpr uintptr_t kSetter = 0x19C5360;  // (info, bits, set, fade, second mask): merchant_unhide's setter
constexpr uint8_t kSetterHead[] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48};
constexpr uint64_t kOwnBit = 1ull << 40;
constexpr uint32_t kHideOffset = 0x3B8;  // the info component's hide mask
constexpr float kTwinM = 1.0f;
constexpr float kApartM = 3.0f;  // a hidden copy whose twin is gone or this far away is shown again
constexpr size_t kMaxScenes = 256;
// The host's notice to the joined player (story_double.h): a private ChangeAiControlAck.
constexpr uint16_t kOpNotice = 2296;
constexpr uint32_t kNoticeMagic = 0xC0DE5D0B;
constexpr size_t kNoticeSize = 13;  // magic | the host's copy | user 2's copy | u8 hide
constexpr uint64_t kResendTicks = 5;         // the host: every hidden pair again every 10 s
constexpr uint64_t kWantedForMs = 30000;     // the joined player: a pair not told again within 30 s is let go

using SetterFn = uint64_t(__fastcall*)(uintptr_t info, uint64_t bits, char set, float fade, char second);
SetterFn g_setter = nullptr;
uint32_t g_mode = 0;
bool g_guest = false;
std::atomic<uint64_t> c_ticks{0}, c_doubles{0}, c_hidden{0}, c_shown{0}, c_failed{0};
std::atomic<uint32_t> g_now_hidden{0};
// The host's notices: sent (queued), not queued.
std::atomic<uint64_t> c_told_hide{0}, c_told_show{0}, c_told_failed{0};
// Co-op+ 2026-12-03 (pp79-newsavec: the host's log grew 411 lines a minute against the checklist's 380): the
// per-NPC hide / show lines, a burst of dozens at the story's start, are capped: the first 40 in a run, then every
// 50th (a setter fault is always said); the summary's counts go on.
std::atomic<uint32_t> g_npc_lines{0};
bool say_npc_line() noexcept {
    const uint32_t n = g_npc_lines.fetch_add(1, std::memory_order_relaxed);
    return n < 40 || n % 50 == 0;
}

// The joined player's game: the scenes its client is handed (deliver_all, the network thread), by sequencer: its own
// (the 2661 names this client's own character) and other characters', with their bound NPCs (the minute line only).
struct GScene {
    bool own = false;
    std::vector<uint32_t> npcs;
};
std::mutex g_gmu;
std::unordered_map<uint64_t, GScene> g_gscenes;
std::atomic<bool> g_gfeed{false};
std::atomic<uint64_t> c_gown{0}, c_ghost{0}, c_gdel{0};
// ... and the host's notices: the host's copy to hide -> {user 2's copy beside it, when last told}.
struct Wanted {
    uint32_t twin = 0;
    uint64_t at_ms = 0;
};
std::unordered_map<uint32_t, Wanted> g_wanted;  // under g_gmu
std::atomic<uint64_t> c_heard_hide{0}, c_heard_show{0};

template <class T>
bool rd(uintptr_t a, T& v) {
    return game::fast_read(a, &v, sizeof v);
}

uintptr_t info_of(uint32_t key) {
    const auto a = game::find_actor_fast(key);
    uintptr_t comps = 0, info = 0;
    if (!a || !*a || !rd(*a + 0x68, comps) || !comps || !rd(comps + 0x20, info)) return 0;
    return info;
}

// Co-op+ 2026-12-04 (pp82-newsave; cs150k, cs157a before it): the setter runs the info component's own alpha update
// (vtable slot 79, exe 0x74DF70 on 3850) after it writes the mask, and that follows the NPC's render objects. On NPCs
// a scene of user 2's had made ~0.1 s before, some were not made yet and the game faulted inside it (0xBE52CE reading
// 0: [[[[actor+0x68]+0x40]+0xE8]+0x88]+0x130 == 0; cs150k also 0x655EF0's callee reading 0x108: [[actor+0x68]+0x30]
// +0x470 == 0) with the hide bit already written. set_bit's __try caught it, but the fault leaves the game's function
// in the middle (it holds a guard taken at 0x74E00C). Each pointer the update follows for the NPC's kind ([[actor+0x88]
// +1]: 1 and 3..9 the render path, 7 the other) is checked first; an NPC not ready is tried again on the next pass.
// Co-op+ 2026-12-04 (cs168, 0.16 s after a scene of user 2's bound NPC 0xB0200B32): the kind-7 path faulted one link
// deeper, inside 0x655EF0 (-> 0x9054D10 on 3850; a = [[comps+0x30]+0x470]: r8 = [a+0x18]; [[r8+0x18]+0xE0], which
// reads [0x108] when [r8+0x18] is 0). Its links are checked now (the later ones only where the game reads them), and
// 0x649AE0's for b = [[comps+0x30]+0x480]; and a double is hidden from the pass AFTER the one that first saw it (2 s:
// both faults came within 0.2 s of the binding), so a link not known here has time to be made.
// 0 = ready, else the first link found missing (for the log). on: the hide bit as the setter is about to write it.
int alpha_unready(uintptr_t info, bool on) {
    uintptr_t actor = 0, kind_p = 0, comps = 0, guard = 0;
    uint8_t kind = 0;
    if (!rd(info + 8, actor) || !actor) return 1;
    if (!rd(actor + 0x88, kind_p) || !kind_p || !rd(kind_p + 1, kind)) return 2;
    if (!rd(actor + 0x68, comps) || !comps) return 3;
    if (!rd(comps + 0x1A8, guard) || !guard) return 4;  // 0x74DFD2, when the mask crosses 0x80
    if (kind == 7) {
        uintptr_t x = 0, a = 0, b = 0;
        if (!rd(comps + 0x30, x) || !x) return 5;
        if (!rd(x + 0x470, a) || !a) return 6;
        if (!rd(x + 0x480, b) || !b) return 7;
        // 0x655EF0(a) -> 0x9054D10: r8 = [a+0x18]; t = [r8+0x18] (0: it reads [0x108], cs168's fault); [t+0xE0] == 0
        // returns. Else u = [[[r8+8]+0x68]+0x20]; when ([u+0x3C0] | [u+0x3B8]) < 0x80, byte [u+0x36A] == 0 and byte
        // [r8+0x72A] != 0: [[r8+8]+0x68]'s +0x70 (its +0x28), and when that is 0 its +0x170 (+0x18, +0x71).
        uintptr_t r8 = 0, tt = 0, e0 = 0;
        if (!rd(a + 0x18, r8) || !r8) return 15;
        if (!rd(r8 + 0x18, tt) || !tt) return 16;
        if (!rd(tt + 0xE0, e0)) return 17;
        if (e0) {
            uintptr_t q = 0, d = 0, u = 0;
            if (!rd(r8 + 8, q) || !q || !rd(q + 0x68, d) || !d) return 18;
            if (!rd(d + 0x20, u) || !u) return 19;
            uint64_t m1 = 0, m2 = 0;
            uint8_t f36a = 0, f72a = 0;
            if (!rd(u + 0x3C0, m1) || !rd(u + 0x3B8, m2) || !rd(u + 0x36A, f36a) || !rd(r8 + 0x72A, f72a)) return 20;
            if (u == info) m2 = on ? (m2 | kOwnBit) : (m2 & ~kOwnBit);  // the mask once the setter wrote it
            if ((m1 | m2) < 0x80 && !f36a && f72a) {
                uintptr_t d70 = 0;
                uint32_t n28 = 0;
                if (!rd(d + 0x70, d70) || !d70 || !rd(d70 + 0x28, n28)) return 21;
                uintptr_t d170 = 0;
                uint32_t n18 = 0;
                if (!n28 && (!rd(d + 0x170, d170) || !d170 || !rd(d170 + 0x18, n18))) return 22;
            }
        }
        // 0x649AE0(b): r8 = [b]; [[[r8+8]+0x68]+0x20] (+0x3C0 / +0x3B8).
        uintptr_t bb = 0, bq = 0, bd = 0, br = 0;
        if (!rd(b, bb) || !bb || !rd(bb + 8, bq) || !bq || !rd(bq + 0x68, bd) || !bd) return 23;
        if (!rd(bd + 0x20, br) || !br) return 24;
        return 0;
    }
    if (kind != 1 && (kind < 3 || kind > 9)) return 0;  // the update follows nothing of this kind
    uintptr_t r = 0, e0 = 0, e8 = 0, p88 = 0, p130 = 0, h = 0, o = 0, f0 = 0;
    if (!rd(comps + 0x40, r) || !r) return 8;
    if (!rd(r + 0xE0, e0) || !e0) return 9;  // 0x74E055, when the mask crosses 0x80
    if (!rd(r + 0xE8, e8) || !e8) return 10;
    if (!rd(e8 + 0x88, p88) || !p88) return 11;
    if (!rd(p88 + 0x130, p130) || !p130) return 12;  // pp82-newsave's fault
    if (!rd(p130, h) || !h || !rd(h + 8, o) || !o) return 13;  // 0xBE52D1: [0x118] when it is 0
    if (!rd(o + 0xF0, f0)) return 14;
    return 0;
}
std::atomic<uint64_t> c_unready{0};
std::atomic<uint64_t> c_waited{0};  // doubles left for the pass after the one that first saw them
std::atomic<uint32_t> g_unready_lines{0};

// Ready for the setter? Not ready: counted, the first 8 said.
bool setter_ready(uintptr_t info, uint32_t key, bool on) {
    const int why = alpha_unready(info, on);
    if (!why) return true;
    c_unready.fetch_add(1, std::memory_order_relaxed);
    if (g_unready_lines.fetch_add(1, std::memory_order_relaxed) < 8)
        log::info("StoryDouble: NPC 0x{:08X} not ready to be {} yet (its render objects are not all made: link {} missing); "
                  "tried again in 2 s", key, on ? "hidden" : "shown again", why);
    return false;
}

bool set_bit(uintptr_t info, bool on) {
    __try {
        g_setter(info, kOwnBit, on ? 1 : 0, 0.0f, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

float dist(const proto::Vec3& a, const proto::Vec3& b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// Do the two still stand together on this game (both found, within kApartM)?
bool together(uint32_t a, uint32_t b) {
    const auto pa = game::actor_world_position_fast(a);
    const auto pb = game::actor_world_position_fast(b);
    return pa && pb && dist(*pa, *pb) <= kApartM;
}

// The host: tell the joined player to hide (or show again) the host's copy `host_copy` beside user 2's `u2_copy`.
bool tell(uint32_t host_copy, uint32_t u2_copy, bool hide) {
    uint8_t p[5 + kNoticeSize];
    p[0] = static_cast<uint8_t>(kOpNotice);
    p[1] = static_cast<uint8_t>(kOpNotice >> 8);
    p[2] = 0xFF;
    p[3] = static_cast<uint8_t>(kNoticeSize);
    p[4] = 0;
    std::memcpy(p + 5, &kNoticeMagic, 4);
    std::memcpy(p + 9, &host_copy, 4);
    std::memcpy(p + 13, &u2_copy, 4);
    p[17] = hide ? 1 : 0;
    bool ok = false;
    try {
        ok = server_push_extra(std::span<const uint8_t>(p, sizeof p));
    } catch (...) {
        ok = false;
    }
    (ok ? (hide ? c_told_hide : c_told_show) : c_told_failed).fetch_add(1, std::memory_order_relaxed);
    return ok;
}

// The host's pass: find the pairs among the live scenes' NPCs; hide user 2's copy; tell the joined player.
void host_pass(uint64_t tick, std::unordered_map<uint32_t, uint32_t>& hidden, std::unordered_set<uint32_t>& noted,
               std::vector<std::pair<uint32_t, uint32_t>>& owed_show) {
    std::vector<uint32_t> own, host;
    observer_seq_copy_story_keys(own, host);
    // The "show again" notices not queued last time.
    for (auto it = owed_show.begin(); it != owed_show.end();) it = tell(it->first, it->second, false) ? owed_show.erase(it) : it + 1;
    // A double whose own scene ended, or whose twin is gone or walked away: shown again.
    for (auto it = hidden.begin(); it != hidden.end();) {
        if (std::find(own.begin(), own.end(), it->first) != own.end() && together(it->first, it->second)) {
            ++it;
            continue;
        }
        const uintptr_t info = g_mode == 2 ? info_of(it->first) : 0;
        if (info && !setter_ready(info, it->first, false)) {
            ++it;
            continue;
        }
        const bool ok = info && set_bit(info, false);
        if (ok) c_shown.fetch_add(1, std::memory_order_relaxed);
        if ((info && !ok) || say_npc_line())
        log::info("StoryDouble: NPC 0x{:08X} {} (its scene of user 2's ended, or its twin 0x{:08X} is gone or > {:.0f} m "
                  "away)", it->first, !info ? "is gone" : ok ? "shown again" : "could not be shown again (the setter FAULTED)",
                  it->second, kApartM);
        if (!tell(it->second, it->first, false)) {
            if (owed_show.size() >= 512) owed_show.erase(owed_show.begin());  // the joined player's 30 s let it go anyway
            owed_show.push_back({it->second, it->first});
        }
        it = hidden.erase(it);
    }
    g_now_hidden.store(static_cast<uint32_t>(hidden.size()), std::memory_order_relaxed);
    // Every hidden pair again now and then (a lost notice, the joined player's reconnection).
    if (g_mode == 2 && tick % kResendTicks == 0)
        for (const auto& [k, t] : hidden) tell(t, k, true);
    if (own.empty() || host.empty()) return;
    // Each twin candidate's position once per check (fast reads: cs151a's checked reads took ~0.3 s per double).
    std::vector<std::pair<uint32_t, proto::Vec3>> twins;
    for (const uint32_t h : host)
        if (const auto ph = game::actor_world_position_fast(h)) twins.push_back({h, *ph});
    if (twins.empty()) return;
    for (const uint32_t k : own) {
        if (hidden.count(k) || std::find(host.begin(), host.end(), k) != host.end()) continue;  // one NPC, both scenes
        const auto pk = game::actor_world_position_fast(k);
        if (!pk) continue;
        uint32_t twin = 0;
        float best = kTwinM;
        for (const auto& [h, ph] : twins) {
            if (h == k) continue;
            const float d = dist(*pk, ph);
            if (d < best) {
                best = d;
                twin = h;
            }
        }
        if (!twin) continue;
        const bool first = noted.insert(k).second;
        if (first) c_doubles.fetch_add(1, std::memory_order_relaxed);
        if (g_mode == 1) {
            if (first && noted.size() <= 200)  // once per double
                log::info("StoryDouble [probe] NPC 0x{:08X} of a scene of user 2's own stands {:.2f} m from 0x{:08X} of a "
                          "scene of the host's: WOULD be hidden on the host's game (and 0x{:08X} on the joined player's)",
                          k, best, twin, twin);
            continue;
        }
        if (first) {  // cs168: hidden from the next pass on (2 s after it was first seen)
            c_waited.fetch_add(1, std::memory_order_relaxed);
            continue;
        }
        const uintptr_t info = info_of(k);
        if (!info || !setter_ready(info, k, true)) continue;
        uint64_t before = 0, after = 0;
        rd(info + kHideOffset, before);
        const bool ok = set_bit(info, true);
        rd(info + kHideOffset, after);
        (ok ? c_hidden : c_failed).fetch_add(1, std::memory_order_relaxed);
        const bool told = ok && tell(twin, k, true);
        if (!ok || say_npc_line())
        log::info("StoryDouble: NPC 0x{:08X} of a scene of user 2's own, {:.2f} m from 0x{:08X}: {} (hide 0x{:X} -> 0x{:X}){}",
                  k, best, twin, ok ? "hidden on the host's game" : "the setter FAULTED", before, after,
                  !ok ? "" : told ? "; the joined player told to hide 0x" + std::format("{:08X}", twin)
                                  : "; the notice to the joined player not queued (again within 10 s)");
        if (ok) hidden[k] = twin;
    }
    g_now_hidden.store(static_cast<uint32_t>(hidden.size()), std::memory_order_relaxed);
}

// The joined player's pass: the host's copies the host told it about, hidden while told and beside user 2's copy here.
void guest_pass(std::unordered_map<uint32_t, uint32_t>& hidden, std::unordered_set<uint32_t>& noted) {
    std::unordered_map<uint32_t, Wanted> wanted;
    try {
        std::lock_guard lk(g_gmu);
        const uint64_t now = GetTickCount64();
        for (auto it = g_wanted.begin(); it != g_wanted.end();)
            it = now - it->second.at_ms > kWantedForMs ? g_wanted.erase(it) : std::next(it);
        wanted = g_wanted;
    } catch (...) {
        return;
    }
    for (auto it = hidden.begin(); it != hidden.end();) {
        const auto w = wanted.find(it->first);
        if (w != wanted.end() && together(it->first, it->second)) {
            ++it;
            continue;
        }
        const uintptr_t info = info_of(it->first);
        if (info && !setter_ready(info, it->first, false)) {
            ++it;
            continue;
        }
        const bool ok = info && set_bit(info, false);
        if (ok) c_shown.fetch_add(1, std::memory_order_relaxed);
        if ((info && !ok) || say_npc_line())
        log::info("StoryDouble: the host's NPC 0x{:08X} {} ({})", it->first,
                  !info ? "is gone" : ok ? "shown again" : "could not be shown again (the setter FAULTED)",
                  w == wanted.end() ? "the host let it go, or no word from the host for 30 s"
                                    : std::format("this player's own 0x{:08X} is gone or > {:.0f} m away", it->second, kApartM));
        it = hidden.erase(it);
    }
    for (const auto& [h, w] : wanted) {
        if (hidden.count(h) || !together(h, w.twin)) continue;
        const bool first = noted.insert(h).second;
        if (first) c_doubles.fetch_add(1, std::memory_order_relaxed);
        if (g_mode == 1) {
            if (first && noted.size() <= 200)
                log::info("StoryDouble [probe] the host's NPC 0x{:08X} stands beside this player's own 0x{:08X}: WOULD be "
                          "hidden on the joined player's game", h, w.twin);
            continue;
        }
        if (first) {  // cs168: as on the host, from the next pass on
            c_waited.fetch_add(1, std::memory_order_relaxed);
            continue;
        }
        const uintptr_t info = info_of(h);
        if (!info || !setter_ready(info, h, true)) continue;
        uint64_t before = 0, after = 0;
        rd(info + kHideOffset, before);
        const bool ok = set_bit(info, true);
        rd(info + kHideOffset, after);
        (ok ? c_hidden : c_failed).fetch_add(1, std::memory_order_relaxed);
        if (!ok || say_npc_line())
        log::info("StoryDouble: the host's NPC 0x{:08X}, beside this player's own 0x{:08X}: {} (hide 0x{:X} -> 0x{:X})", h,
                  w.twin, ok ? "hidden on the joined player's game" : "the setter FAULTED", before, after);
        if (ok) hidden[h] = w.twin;
    }
    g_now_hidden.store(static_cast<uint32_t>(hidden.size()), std::memory_order_relaxed);
}

void worker() {
    std::unordered_map<uint32_t, uint32_t> hidden;  // our hidden copy -> the twin it stands beside
    std::unordered_set<uint32_t> noted;
    std::vector<std::pair<uint32_t, uint32_t>> owed_show;
    for (;;) {
        Sleep(2000);
        const uint64_t tick = c_ticks.fetch_add(1, std::memory_order_relaxed) + 1;
        // The joined player's summary once a minute (the host's comes from session2.cpp's tunnel_tick).
        if (g_guest && tick % 30 == 0) log::info("{}", story_double_describe());
        try {
            if (g_guest)
                guest_pass(hidden, noted);
            else
                host_pass(tick, hidden, noted, owed_show);
        } catch (...) {
        }
    }
}

}  // namespace

bool story_double_guest_packet(std::span<const uint8_t> packet) noexcept {
    if (packet.size() < osq::kHeader) return false;
    const uint16_t op = static_cast<uint16_t>(packet[0] | packet[1] << 8);
    // The host's notice: consumed whatever our mode (never the game's: a 2296 the game would act on).
    if (op == kOpNotice && packet.size() == osq::kHeader + kNoticeSize) {
        uint32_t magic = 0, host_copy = 0, u2_copy = 0;
        std::memcpy(&magic, packet.data() + 5, 4);
        if (magic == kNoticeMagic) {
            std::memcpy(&host_copy, packet.data() + 9, 4);
            std::memcpy(&u2_copy, packet.data() + 13, 4);
            const bool hide = packet[17] != 0;
            (hide ? c_heard_hide : c_heard_show).fetch_add(1, std::memory_order_relaxed);
            if (g_mode && g_guest) {
                try {
                    std::lock_guard lk(g_gmu);
                    if (hide && g_wanted.size() < 4096)
                        g_wanted[host_copy] = {u2_copy, GetTickCount64()};
                    else if (!hide)
                        g_wanted.erase(host_copy);
                } catch (...) {
                }
            }
            return true;
        }
    }
    if (!g_gfeed.load(std::memory_order_relaxed)) return false;
    if (op != osq::kOpPrepare && op != osq::kOpDelete) return false;
    try {
        const auto pkt = osq::split(packet);
        if (!pkt) return false;
        if (op == osq::kOpDelete) {
            const auto seq = osq::delete_seq(pkt->payload);
            if (!seq) return false;
            std::lock_guard lk(g_gmu);
            if (g_gscenes.erase(*seq)) c_gdel.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
        const auto p = osq::parse_prepare(pkt->payload);
        if (!p || p->kind != 4 || (p->actor >> 28) != osq::kCharClass) return false;
        const uint32_t own = guest_seq_route_own_key();
        if (!own) return false;
        GScene s;
        s.own = p->actor == own;
        for (const osq::Binding& b : p->bindings)
            if ((b.type == 4 || b.type == 5) && (b.actor >> 28) == osq::kNpcClass &&
                std::find(s.npcs.begin(), s.npcs.end(), b.actor) == s.npcs.end())
                s.npcs.push_back(b.actor);
        if (s.npcs.empty()) return false;
        (s.own ? c_gown : c_ghost).fetch_add(1, std::memory_order_relaxed);
        std::lock_guard lk(g_gmu);
        if (g_gscenes.size() >= kMaxScenes && !g_gscenes.count(p->seq)) g_gscenes.erase(g_gscenes.begin());
        g_gscenes[p->seq] = std::move(s);
    } catch (...) {
    }
    return false;
}

void story_double_start(uint32_t mode, bool guest) {
    if (mode == 0) {
        log::info("StoryDouble off (story_double_hide=0): with story scenes together, a story person may stand twice on "
                  "either game");
        return;
    }
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    uint8_t head[sizeof kSetterHead]{};
    if (!game::fast_read(base + kSetter, head, sizeof head) || std::memcmp(head, kSetterHead, sizeof head) != 0) {
        log::warn("StoryDouble off: exe+0x{:X} is not the expected hide setter (another game build?)", kSetter);
        return;
    }
    g_setter = reinterpret_cast<SetterFn>(base + kSetter);
    g_mode = mode == 1 ? 1 : 2;
    g_guest = guest;
    if (guest) g_gfeed.store(true, std::memory_order_relaxed);
    std::thread(worker).detach();
    if (guest)
        log::info("StoryDouble ON (story_double_hide={}, the joined player): every 2 s the host's copy of a story person that "
                  "the host names (it finds the pairs) and that stands within {:.0f} m of this player's own copy: {}",
                  mode, kApartM,
                  g_mode == 1 ? "logged only (probe)" : "hidden on this game under hide bit 1 << 40 (shown again when the host "
                                                        "lets it go, or no word for 30 s, or the two stand apart)");
    else
        log::info("StoryDouble ON (story_double_hide={}, the host): every 2 s an NPC of a live scene of user 2's own within "
                  "{:.0f} m of an NPC of a live scene of the host's is a double: {}", mode, kTwinM,
                  g_mode == 1 ? "logged only (probe)"
                              : "hidden on this game under hide bit 1 << 40 while its scene binds it and the two stand "
                                "within 3 m; the joined player is told to hide the host's copy");
}

std::string story_double_describe() {
    if (!g_mode) return {};
    std::string s = std::format("StoryDouble ({}): {} | checks {} | doubles seen {} | hidden {} (now {}) | shown again {} | "
                                "failed {} | not ready yet {} | waited a pass {}",
                                g_guest ? "joined player" : "host", g_mode == 1 ? "probe" : "hide", c_ticks.load(),
                                c_doubles.load(), c_hidden.load(), g_now_hidden.load(), c_shown.load(), c_failed.load(),
                                c_unready.load(), c_waited.load());
    if (g_guest) {
        size_t live = 0, wanted = 0;
        try {
            std::lock_guard lk(g_gmu);
            live = g_gscenes.size();
            wanted = g_wanted.size();
        } catch (...) {
        }
        s += std::format(" | the host's notices: hide {} show {} (pairs now {}) | scenes seen: own {} other {} deleted {} "
                         "live {}", c_heard_hide.load(), c_heard_show.load(), wanted, c_gown.load(), c_ghost.load(),
                         c_gdel.load(), live);
    } else {
        s += std::format(" | told the joined player: hide {} show {} not queued {}", c_told_hide.load(), c_told_show.load(),
                         c_told_failed.load());
    }
    return s;
}

}  // namespace cdmp::session2
