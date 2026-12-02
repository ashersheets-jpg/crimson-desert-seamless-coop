#include "mod/game/ui_state.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include "mod/game/offsets.h"
#include "mod/game/safe_memory.h"
#include "mod/log.h"

namespace cdmp::game {
namespace {
namespace off = build_3850;

// 1 = checked and usable, -1 = refused, 0 = not checked yet.
int g_state = 0;
uintptr_t g_flag = 0;

bool check() {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    uint8_t site[7] = {};
    int32_t rel = 0;
    if (base == off::kImageBase && safe_read(base + off::kUiModePush, site, sizeof site)) {
        std::memcpy(&rel, site + 3, 4);
    }
    const bool ok = site[0] == 0x0F && site[1] == 0xB6 && site[2] == 0x05 &&
                    off::kUiModePush + 7 + rel == off::kGameplayInput;
    if (ok) {
        g_flag = base + off::kGameplayInput;
    } else {
        log::warn("UI state: menu flag not recognised on this build; name tags may show over menus");
    }
    return ok;
}

}  // namespace

bool ui_menu_open() {
    if (g_state == 0) g_state = check() ? 1 : -1;
    if (g_state < 0) return false;
    uint8_t v = 1;
    return safe_read(g_flag, &v, 1) && v == 0;
}

uintptr_t minigame_gauge_address() {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if (base != off::kImageBase) return 0;
    const auto root = read_ptr(base + off::kMiniGameRoot);
    if (!root) return 0;
    const auto holder = read_ptr(*root + off::kMiniGameRoot_Holder);
    if (!holder) return 0;
    MEMORY_BASIC_INFORMATION mbi{};
    const uintptr_t a = *holder + off::kMiniGameHolder_Gauge;
    if (!VirtualQuery(reinterpret_cast<void*>(a), &mbi, sizeof mbi) || mbi.State != MEM_COMMIT ||
        !(mbi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE))) {
        return 0;
    }
    return a;
}

namespace {

bool user_pointer(uintptr_t p) { return p >= 0x10000 && p < 0x7FFFFFFF0000ull && (p & 7) == 0; }

// The character keys (0xA01000xx) inside a holder-like object: " keys +0xOFF=0xKEY ..." (at most 3), or "".
std::string holder_keys(uintptr_t p) {
    std::vector<uint32_t> w((off::kMiniGameHolder_Gauge + 0x10) / 4);
    if (!safe_read(p, w.data(), w.size() * 4)) return {};
    std::string s;
    int n = 0;
    for (size_t i = 0; i < w.size() && n < 3; ++i) {
        if ((w[i] & 0xFFFFFF00u) != 0xA0100000u) continue;
        s += std::format(" +0x{:X}=0x{:08X}", i * 4, w[i]);
        ++n;
    }
    return n ? " keys" + s : std::string{};
}

// A holder-like object: a gauge in (0, 100] at +0xD30 and at least one character key inside.
bool holder_like(uintptr_t p, float& g, std::string& keys) {
    if (!user_pointer(p)) return false;
    float v = -1.0f;
    if (!safe_read(p + off::kMiniGameHolder_Gauge, &v, sizeof v) || !(v > 0.0f && v <= 100.0f)) return false;
    keys = holder_keys(p);
    if (keys.empty()) return false;
    g = v;
    return true;
}

}  // namespace

std::string minigame_root_survey() {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if (base != off::kImageBase) return "unsupported game build";
    const auto root = read_ptr(base + off::kMiniGameRoot);
    if (!root || !*root) return "no minigame root";
    uintptr_t q[0x40] = {};
    size_t n = 0;
    for (const size_t want : {size_t{0x40}, size_t{0x20}, size_t{0x14}}) {
        if (safe_read(*root, q, want * 8)) {
            n = want;
            break;
        }
    }
    if (!n) return std::format("root 0x{:X} unreadable", *root);
    std::string s = std::format("root 0x{:X} ({} qwords read)", *root, n);
    int found = 0;
    for (size_t i = 0; i < n && found < 8; ++i) {
        float g = 0.0f;
        std::string keys;
        if (holder_like(q[i], g, keys)) {
            s += std::format(" | +0x{:X} -> 0x{:X} gauge {:.1f}{}", i * 8, q[i], g, keys);
            ++found;
            continue;
        }
        uintptr_t r[8] = {};  // one level deeper: an array of pointers (a container's storage)
        if (!user_pointer(q[i]) || !safe_read(q[i], r, sizeof r)) continue;
        for (size_t j = 0; j < 8 && found < 8; ++j) {
            if (!holder_like(r[j], g, keys)) continue;
            s += std::format(" | [+0x{:X}][{}] -> 0x{:X} gauge {:.1f}{}", i * 8, j, r[j], g, keys);
            ++found;
        }
    }
    if (!found) s += " | no holder-like object one or two steps from it";
    return s;
}

namespace {

// The character keys (0xA01000xx) in a holder's first +0xD40 bytes (at most 4).
std::vector<uint32_t> holder_key_list(uintptr_t p) {
    std::vector<uint32_t> keys;
    std::vector<uint32_t> w((off::kMiniGameHolder_Gauge + 0x10) / 4);
    if (!safe_read(p, w.data(), w.size() * 4)) return keys;
    for (const uint32_t k : w) {
        if ((k & 0xFFFFFF00u) == 0xA0100000u && keys.size() < 4) keys.push_back(k);
    }
    return keys;
}

bool writable_float(uintptr_t a) {
    MEMORY_BASIC_INFORMATION mbi{};
    return VirtualQuery(reinterpret_cast<void*>(a), &mbi, sizeof mbi) && mbi.State == MEM_COMMIT &&
           (mbi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE));
}

}  // namespace

uintptr_t minigame_gauge_address_own(uint32_t want, uint32_t avoid, std::string* picked) {
    static uint64_t last_scan = 0;
    static uintptr_t chosen = 0;  // the holder picked by the last scan (0: none, the default was used)
    static std::string why;
    const uint64_t now = GetTickCount64();
    const uintptr_t fallback = minigame_gauge_address();
    float g = 0.0f;
    std::string keys;
    if (now - last_scan >= 250 || (chosen && !holder_like(chosen, g, keys))) {
        last_scan = now;
        chosen = 0;
        why = "the root's holder (no other)";
        const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        std::optional<uintptr_t> root;
        if (base == off::kImageBase) root = read_ptr(base + off::kMiniGameRoot);
        std::vector<uintptr_t> cands;
        if (fallback) cands.push_back(fallback - off::kMiniGameHolder_Gauge);
        uintptr_t q[0x40] = {};
        size_t n = 0;
        if (root && *root) {
            for (const size_t w : {size_t{0x40}, size_t{0x20}, size_t{0x14}}) {
                if (safe_read(*root, q, w * 8)) {
                    n = w;
                    break;
                }
            }
        }
        for (size_t i = 0; i < n && cands.size() < 16; ++i) {
            if (holder_like(q[i], g, keys)) {
                cands.push_back(q[i]);
                continue;
            }
            uintptr_t r[8] = {};
            if (!user_pointer(q[i]) || !safe_read(q[i], r, sizeof r)) continue;
            for (size_t j = 0; j < 8 && cands.size() < 16; ++j) {
                if (holder_like(r[j], g, keys)) cands.push_back(r[j]);
            }
        }
        for (const uintptr_t c : cands) {
            const auto ks = holder_key_list(c);
            bool has_want = false, has_avoid = false, has_other = false;
            for (const uint32_t k : ks) {
                if (want && k == want) has_want = true;
                if (avoid && k == avoid) has_avoid = true;
                if (k != avoid) has_other = true;
            }
            const bool ours = want ? has_want : (has_other && !has_avoid);
            if (!ours || !writable_float(c + off::kMiniGameHolder_Gauge)) continue;
            chosen = c;
            std::string kl;
            for (const uint32_t k : ks) kl += std::format(" 0x{:08X}", k);
            why = std::format("holder 0x{:X} (keys{}){}", c, kl,
                              fallback && c == fallback - off::kMiniGameHolder_Gauge ? ", the root's own" : "");
            break;
        }
        if (!chosen && cands.size() > 1) why = std::format("the root's holder ({} holders, none ours)", cands.size());
    }
    if (picked) *picked = why;
    return chosen ? chosen + off::kMiniGameHolder_Gauge : fallback;
}

bool photo_mode_active() {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if (base != off::kImageBase) return false;
    // The mode id reads 0xCB0A77 in photo mode, but ALSO while loading, for ~10 s after a cutscene, while the friend's
    // character arrives and in some knock-downs (pp26, 2026-11-16). Photo mode is opened from the pause menu, so the id
    // only counts when it comes up as the menu closes: when it comes up, a menu was open in the last 2 s (or still is),
    // no cutscene in the last 3 s, and the menu is closed within 1.5 s of it (the menu flag lags photo mode's start by
    // a few frames, cs38j). An id that comes up any other way is ignored until it goes away again. The raw id is held
    // for 4 reads in a row before it counts either way (one frame's blip does not flip it).
    enum class St { Off, Pending, Shown, Rejected };
    static St st = St::Off;
    static int same = 0;
    static uint64_t menu_ms = 0, cutscene_ms = 0, rise_ms = 0;
    const uint64_t now = GetTickCount64();
    const bool menu = ui_menu_open();
    if (menu) menu_ms = now;
    if (cutscene_playing().value_or(false)) cutscene_ms = now;
    uint32_t a = 0, b = 0;
    if (!safe_read(base + off::kPhotoModeIdA, &a, 4) || !safe_read(base + off::kPhotoModeIdB, &b, 4)) return false;
    const bool raw = (a & 0xFFFFFF) == off::kPhotoModeId && (b & 0xFFFFFF) == off::kPhotoModeId;
    auto reject = [&](const char* why) {
        st = St::Rejected;
        static int rejects = 0;
        if (++rejects <= 50)
            log::info("Hud: the photo-mode id came up outside the pause menu ({}): not photo mode, the overlay stays", why);
    };
    const bool on = st != St::Off;
    if (raw == on) {
        same = 0;
    } else if (++same >= 4) {
        same = 0;
        if (!raw) {
            st = St::Off;
        } else if (cutscene_ms && now - cutscene_ms <= 3000) {
            reject("a cutscene just ended");
        } else if (!menu && !(menu_ms && now - menu_ms <= 2000)) {
            reject("no menu just closed");
        } else {
            st = St::Pending;
            rise_ms = now;
        }
    }
    if (st == St::Pending && raw) {
        if (!menu) st = St::Shown;
        else if (now - rise_ms > 1500) reject("a menu stayed open");
    }
    return st == St::Shown;
}

namespace {
struct Watched {
    uintptr_t off = 0;
    int last = -1;
};
std::vector<Watched> g_watch;
int g_watch_lines = 0;
}  // namespace

void dev_watch_bytes_set(const std::string& list) {
    g_watch.clear();
    size_t i = 0;
    while (i < list.size() && g_watch.size() < 64) {
        const size_t j = list.find('/', i);
        const std::string part = list.substr(i, j == std::string::npos ? std::string::npos : j - i);
        if (!part.empty()) {
            try {
                g_watch.push_back({static_cast<uintptr_t>(std::stoull(part, nullptr, 16)), -1});
            } catch (...) {
            }
        }
        if (j == std::string::npos) break;
        i = j + 1;
    }
    if (!g_watch.empty()) log::info("Dev watch_bytes: {} byte(s) watched", g_watch.size());
}

void dev_watch_bytes_tick() {
    if (g_watch.empty() || g_watch_lines > 4000) return;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    for (auto& w : g_watch) {
        uint8_t v = 0;
        if (!safe_read(base + w.off, &v, 1)) continue;
        if (w.last != v) {
            if (w.last >= 0 && ++g_watch_lines <= 4000)
                log::info("Dev watch: exe+0x{:X} {:02X} -> {:02X}", w.off, w.last, v);
            w.last = v;
        }
    }
}

std::optional<bool> cutscene_playing() {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if (base != off::kImageBase) return std::nullopt;
    uint8_t v = 0;
    if (!safe_read(base + off::kCutscenePlaying, &v, 1) || v > 1) return std::nullopt;
    return v == 1;
}

}  // namespace cdmp::game
