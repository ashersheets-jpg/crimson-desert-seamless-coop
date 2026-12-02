// Co-op+ (2026-12-01): story_double.h.
#include "mod/session2/story_double.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <format>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "mod/game/actor_lookup.h"
#include "mod/game/safe_memory.h"
#include "mod/log.h"
#include "mod/session2/observer_seq_copy.h"

namespace cdmp::session2 {
namespace {

constexpr uintptr_t kSetter = 0x19C5360;  // (info, bits, set, fade, second mask): merchant_unhide's setter
constexpr uint8_t kSetterHead[] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48};
constexpr uint64_t kOwnBit = 1ull << 40;
constexpr uint32_t kHideOffset = 0x3B8;  // the info component's hide mask
constexpr float kTwinM = 1.0f;

using SetterFn = uint64_t(__fastcall*)(uintptr_t info, uint64_t bits, char set, float fade, char second);
SetterFn g_setter = nullptr;
uint32_t g_mode = 0;
std::atomic<uint64_t> c_ticks{0}, c_doubles{0}, c_hidden{0}, c_shown{0}, c_failed{0};
std::atomic<uint32_t> g_now_hidden{0};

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

void worker() {
    std::unordered_map<uint32_t, uint32_t> hidden;  // our double -> the host's twin
    std::unordered_set<uint32_t> noted;
    std::vector<uint32_t> own, host;
    for (;;) {
        Sleep(2000);
        c_ticks.fetch_add(1, std::memory_order_relaxed);
        observer_seq_copy_story_keys(own, host);
        // A double whose scene of user 2's own ended: shown again.
        for (auto it = hidden.begin(); it != hidden.end();) {
            if (std::find(own.begin(), own.end(), it->first) != own.end()) {
                ++it;
                continue;
            }
            const uintptr_t info = info_of(it->first);
            const bool ok = info && set_bit(info, false);
            if (ok) c_shown.fetch_add(1, std::memory_order_relaxed);
            log::info("StoryDouble: NPC 0x{:08X} {} (no live scene of user 2's own binds it now)", it->first,
                      !info ? "is gone" : ok ? "shown again" : "could not be shown again (the setter FAULTED)");
            it = hidden.erase(it);
        }
        g_now_hidden.store(static_cast<uint32_t>(hidden.size()), std::memory_order_relaxed);
        if (own.empty() || host.empty()) continue;
        for (const uint32_t k : own) {
            if (hidden.count(k) || std::find(host.begin(), host.end(), k) != host.end()) continue;  // one NPC, both scenes
            const auto pk = game::actor_world_position(k);
            if (!pk) continue;
            uint32_t twin = 0;
            float best = kTwinM;
            for (const uint32_t h : host) {
                if (h == k) continue;
                const auto ph = game::actor_world_position(h);
                if (!ph) continue;
                const float d = dist(*pk, *ph);
                if (d < best) {
                    best = d;
                    twin = h;
                }
            }
            if (!twin) continue;
            if (noted.insert(k).second) c_doubles.fetch_add(1, std::memory_order_relaxed);
            if (g_mode == 1) {
                static std::atomic<uint32_t> lines{0};
                if (noted.size() <= 200 && lines.fetch_add(1) < 200 && c_doubles.load() == noted.size())
                    log::info("StoryDouble [probe] NPC 0x{:08X} of a scene of user 2's own stands {:.2f} m from 0x{:08X} of "
                              "a scene of the host's: WOULD be hidden on this (the host's) game", k, best, twin);
                continue;
            }
            const uintptr_t info = info_of(k);
            if (!info) continue;
            uint64_t before = 0, after = 0;
            rd(info + kHideOffset, before);
            const bool ok = set_bit(info, true);
            rd(info + kHideOffset, after);
            (ok ? c_hidden : c_failed).fetch_add(1, std::memory_order_relaxed);
            log::info("StoryDouble: NPC 0x{:08X} of a scene of user 2's own, {:.2f} m from 0x{:08X} of the host's: {} "
                      "(hide 0x{:X} -> 0x{:X})", k, best, twin, ok ? "hidden on this game" : "the setter FAULTED", before,
                      after);
            if (ok) hidden[k] = twin;
        }
        g_now_hidden.store(static_cast<uint32_t>(hidden.size()), std::memory_order_relaxed);
    }
}

}  // namespace

void story_double_start(uint32_t mode, bool guest) {
    if (mode == 0 || guest) {
        log::info("StoryDouble off ({}): the joined player's own story scenes may show a second copy of a story person on "
                  "the host's game", guest ? "the guest: the host's game does it" : "story_double_hide=0");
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
    std::thread(worker).detach();
    log::info("StoryDouble ON (story_double_hide={}, host): every 2 s an NPC of a live scene of user 2's own within {:.0f} m "
              "of an NPC of a live scene of the host's is a double: {}", mode, kTwinM,
              g_mode == 1 ? "logged only (probe)" : "hidden on this game under hide bit 1 << 40 (shown again when its scene ends)");
}

std::string story_double_describe() {
    if (!g_mode) return {};
    return std::format("StoryDouble: {} | checks {} | doubles seen {} | hidden {} (now {}) | shown again {} | failed {}",
                       g_mode == 1 ? "probe" : "hide", c_ticks.load(), c_doubles.load(), c_hidden.load(),
                       g_now_hidden.load(), c_shown.load(), c_failed.load());
}

}  // namespace cdmp::session2
