// Co-op+ (2026-11-16 on 1.0.0.3663, shelved; ported 2026-12-03 to 1.0.0.3850): trigger_share.h.
#include "mod/session2/trigger_share.h"

#include <windows.h>

#include <atomic>
#include <cstring>
#include <deque>
#include <format>
#include <mutex>
#include <string>
#include <vector>

#include "mod/log.h"
#include "mod/session2/server.h"

namespace cdmp::session2 {
namespace {

constexpr size_t kHeader = 5;               // u16 opcode | u8 slot | u16 length
constexpr uint16_t kOpTriggerState = 2544;  // ChangeGamePlayTriggerStateAck (3850)
constexpr uint16_t kOpForbidden = 2794;     // UpdateForbiddenCharacterListAck (3850)
constexpr size_t kKept = 64;                // the host's packets kept for the joined player's entry (oldest dropped)
// 2026-12-03 review: the replay waits a little after the entry (its outgoing queue is fullest with the world-entry
// burst then), goes at most kReplayPerTick packets per tick, stops at the first one the queue refuses and tries it
// again at the next tick (at most kReplayTries ticks in a row), and live copies wait until it is done (so an older
// state is never sent after a newer one).
constexpr uint64_t kReplayDelayMs = 1500, kTickMs = 250;
constexpr int kReplayPerTick = 8, kReplayTries = 40;
enum class Mode : uint8_t { Off, Probe, On };
std::atomic<Mode> g_mode{Mode::Off};
std::mutex g_mu;
std::deque<std::vector<uint8_t>> g_kept;  // guarded by g_mu: the host character's packets, in order
// Guarded by g_mu: the replay. g_cursor = the next kept packet to send; g_done = every kept packet up to the end was
// sent (or skipped) for g_done_epoch, so live copies go out as they come.
size_t g_cursor = 0;
bool g_done = false, g_was_in = false;
uint32_t g_done_epoch = 0, g_replay_epoch = 0;
uint64_t g_entry_ms = 0;
int g_refused_ticks = 0;
std::atomic<uint64_t> c_seen{0}, c_copied{0}, c_refused{0}, c_would{0}, c_replays{0}, c_dropped{0}, c_odd{0},
    c_skipped{0}, c_gave_up{0};
std::atomic<int> g_lines_left{24};

uint32_t le32(const uint8_t* p) {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

uint16_t op_of(const std::vector<uint8_t>& p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }

const char* op_name(uint16_t op) {
    return op == kOpTriggerState ? "ChangeGamePlayTriggerStateAck 2544" : "UpdateForbiddenCharacterListAck 2794";
}

// The host's packet with the joined player's character key in place, pushed to session 2. g_mu held. False: the queue
// refused it (On mode only).
bool push_for_user2(const std::vector<uint8_t>& host, uint32_t u2, const char* why) {
    std::vector<uint8_t> copy = host;
    std::memcpy(copy.data() + kHeader + 1, &u2, 4);
    bool ok = true;
    const Mode m = g_mode.load(std::memory_order_relaxed);
    if (m == Mode::On) {
        ok = server_push_extra(copy);
        (ok ? c_copied : c_refused).fetch_add(1, std::memory_order_relaxed);
    } else {
        c_would.fetch_add(1, std::memory_order_relaxed);
    }
    if (g_lines_left.fetch_sub(1, std::memory_order_relaxed) > 0) {
        const uint16_t op = op_of(host);
        const size_t len = host.size() - kHeader;
        log::info("TriggerShare: {} ({} bytes{}) of the host's character 0x{:08X} {} the joined player's 0x{:08X} ({})",
                  op_name(op), len, op == kOpTriggerState ? std::format(", {} triggers", (len - 5) / 5) : std::string(),
                  le32(host.data() + kHeader + 1),
                  m == Mode::Probe ? "WOULD be copied (probe) to" : ok ? "copied to" : "NOT queued for", u2, why);
    }
    return ok;
}

// A kept packet the replay may skip: a newer kept packet says everything it says (2544: every trigger it names is named
// again later; 2794: a later one has the same bytes). g_mu held.
bool superseded(size_t i) {
    const std::vector<uint8_t>& p = g_kept[i];
    const uint16_t op = op_of(p);
    if (op == kOpForbidden) {
        for (size_t j = i + 1; j < g_kept.size(); ++j) {
            const std::vector<uint8_t>& q = g_kept[j];
            if (q.size() == p.size() && std::memcmp(q.data() + kHeader + 5, p.data() + kHeader + 5, p.size() - kHeader - 5) == 0)
                return true;
        }
        return false;
    }
    for (size_t e = kHeader + 5; e + 5 <= p.size(); e += 5) {
        const uint32_t trig = le32(p.data() + e);
        bool later = false;
        for (size_t j = i + 1; j < g_kept.size() && !later; ++j) {
            const std::vector<uint8_t>& q = g_kept[j];
            if (op_of(q) != kOpTriggerState) continue;
            for (size_t f = kHeader + 5; f + 5 <= q.size(); f += 5) {
                if (le32(q.data() + f) == trig) {
                    later = true;
                    break;
                }
            }
        }
        if (!later) return false;
    }
    return true;
}

bool user2_ready(uint32_t& u2) {
    u2 = server_user2_player_key();
    return u2 != 0 && (u2 >> 28) == 0xA && server_user2_in_world() && !server_logout_requested();
}

}  // namespace

void trigger_share_start(const std::string& mode, bool guest) {
    const Mode m = guest ? Mode::Off : mode == "1" ? Mode::On : mode == "probe" ? Mode::Probe : Mode::Off;
    g_mode.store(m);
    if (m != Mode::Off)
        log::info("TriggerShare {} (trigger_share={}): the game play trigger states the server sends the host's "
                  "character (2544, 2794) go to the joined player's character too (its own key), live and replayed "
                  "{} ms after it enters the world", m == Mode::On ? "ON" : "PROBE", mode, kReplayDelayMs);
}

void trigger_share_host_sniffed(const uint8_t* packet, size_t size, bool server_to_client) noexcept {
    if (g_mode.load(std::memory_order_relaxed) == Mode::Off || !server_to_client || size < kHeader + 5) return;
    const uint16_t op = static_cast<uint16_t>(packet[0] | packet[1] << 8);
    if (op != kOpTriggerState && op != kOpForbidden) return;
    try {
        const size_t len = static_cast<size_t>(packet[3] | packet[4] << 8);
        if (len != size - kHeader) return;
        const uint32_t who = le32(packet + kHeader + 1);
        // Only a layout as captured on 3663 / 3850 (u8 4 | u32 a character | 5-byte entries for 2544): anything else is
        // counted and left alone (a copy with a wrong layout could hurt the joined player's game).
        if (packet[kHeader] != 4 || (who >> 28) != 0xA || (op == kOpTriggerState && (len - 5) % 5 != 0)) {
            const uint64_t o = c_odd.fetch_add(1, std::memory_order_relaxed) + 1;
            if (o <= 5)
                log::info("TriggerShare: {} of {} bytes with an unexpected head (u8 0x{:02X}, key 0x{:08X}): not copied",
                          op_name(op), len, packet[kHeader], who);
            return;
        }
        if (who == server_user2_player_key()) return;  // only the host character's own
        const uint64_t seen = c_seen.fetch_add(1, std::memory_order_relaxed) + 1;
        if (op == kOpTriggerState && seen <= 6) {
            // 2026-12-03 (cs153k: the joined player at the dock still ran no summoner): the triggers each of the first
            // packets names, to compare with the trigger keys of the clients' 2960 reports (FrameProbe server lines).
            std::string list;
            for (size_t o = kHeader + 5; o + 5 <= size; o += 5)
                list += std::format("{}{:08X}={}", list.empty() ? "" : " ", le32(packet + o), packet[o + 4]);
            log::info("TriggerShare: the host's 2544 #{} names {} trigger(s) (key=state): {}", seen, (len - 5) / 5, list);
        }
        std::lock_guard lk(g_mu);
        g_kept.emplace_back(packet, packet + size);
        if (g_kept.size() > kKept) {
            g_kept.pop_front();
            if (g_cursor > 0) --g_cursor;
            c_dropped.fetch_add(1, std::memory_order_relaxed);
        }
        uint32_t u2 = 0;
        if (g_done && user2_ready(u2) && g_done_epoch == server_epoch()) {
            // Live: sent now; refused, the replay picks it up from here at the next tick.
            if (push_for_user2(g_kept.back(), u2, "live")) {
                g_cursor = g_kept.size();
            } else {
                g_cursor = g_kept.size() - 1;
                g_done = false;
                g_replay_epoch = g_done_epoch;
                g_entry_ms = 0;  // no new wait
                g_refused_ticks = 0;
            }
        }
    } catch (...) {
    }
}

void trigger_share_tick() noexcept {
    if (g_mode.load(std::memory_order_relaxed) == Mode::Off) return;
    static uint64_t next = 0;
    const uint64_t now = GetTickCount64();
    if (now < next) return;
    next = now + kTickMs;
    try {
        std::lock_guard lk(g_mu);
        uint32_t u2 = 0;
        const bool in = user2_ready(u2);
        const uint32_t epoch = server_epoch();
        if (!in) {
            g_was_in = false;
            g_done = false;
            return;
        }
        if (!g_was_in || g_replay_epoch != epoch) {  // an entry: the whole kept list again, after the wait
            g_was_in = true;
            g_replay_epoch = epoch;
            g_done = false;
            g_cursor = 0;
            g_entry_ms = now;
            g_refused_ticks = 0;
            if (!g_kept.empty()) {
                c_replays.fetch_add(1, std::memory_order_relaxed);
                log::info("TriggerShare: the joined player 0x{:08X} is in the world: the host's {} kept trigger "
                          "packet(s) {} in {} ms (paced; the ones a newer packet covers skipped)", u2, g_kept.size(),
                          g_mode.load() == Mode::On ? "replayed to it" : "WOULD be replayed", kReplayDelayMs);
            }
        }
        if (g_done || (g_entry_ms && now - g_entry_ms < kReplayDelayMs)) return;
        int sent = 0;
        while (g_cursor < g_kept.size() && sent < kReplayPerTick) {
            if (superseded(g_cursor)) {
                c_skipped.fetch_add(1, std::memory_order_relaxed);
                ++g_cursor;
                continue;
            }
            if (!push_for_user2(g_kept[g_cursor], u2, "replay")) {
                if (++g_refused_ticks >= kReplayTries) {  // the queue stays full: give up this replay, live from here
                    c_gave_up.fetch_add(1, std::memory_order_relaxed);
                    log::warn("TriggerShare: the joined player's queue refused the replay {} ticks in a row; {} kept "
                              "packet(s) not sent, live copies from now", kReplayTries, g_kept.size() - g_cursor);
                    g_cursor = g_kept.size();
                    break;
                }
                return;  // the same packet at the next tick
            }
            g_refused_ticks = 0;
            ++g_cursor;
            ++sent;
        }
        if (g_cursor >= g_kept.size()) {
            g_done = true;
            g_done_epoch = epoch;
        }
    } catch (...) {
    }
}

std::string trigger_share_describe() {
    const Mode m = g_mode.load();
    if (m == Mode::Off) return {};
    size_t kept = 0;
    bool done = false;
    {
        std::lock_guard lk(g_mu);
        kept = g_kept.size();
        done = g_done;
    }
    return std::format("TriggerShare {}: the host's seen {} (kept {}, dropped {}, unexpected head {}) | to the joined "
                       "player {} (replays {}, skipped as covered {}, gave up {}, {}) would {} | not queued {}",
                       m == Mode::On ? "on" : "probe", c_seen.load(), kept, c_dropped.load(), c_odd.load(), c_copied.load(),
                       c_replays.load(), c_skipped.load(), c_gave_up.load(), done ? "live" : "replay pending",
                       c_would.load(), c_refused.load());
}

}  // namespace cdmp::session2
