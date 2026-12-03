#pragma once
// The on-demand gimmick tug of war (Co-op+ 2026-12-03, cs153q / cs153r / cs153s; ondemand_owner.h): the pure logic.
// Per on-demand object id, the character key of the player whose client's SceneLevelOnDemandGimmickSpawnReq 2481
// spawned it (the server's UpdateOnDemandGimmickAck with flag 1), forgotten at its unspawn Ack (flag 0); and the
// decision for each key of a SceneLevelOnDemandGimmickUnspawnReq 2444: skip it when the other player spawned it.
// No game, no Windows: tests/optd_ondemand_owner_tests.cpp.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace cdmp::session2::odo {

enum class Mode : uint8_t { Off, Probe, On };
struct ParsedMode {
    Mode mode = Mode::Off;
    bool known = true;  // false: not 0 / probe / 1 (it stays off, with a warning)
};
inline ParsedMode parse_mode(std::string_view v) {
    while (!v.empty() && (v.front() == ' ' || v.front() == '\t')) v.remove_prefix(1);
    while (!v.empty() && (v.back() == ' ' || v.back() == '\t' || v.back() == '\r')) v.remove_suffix(1);
    if (v.empty() || v == "0") return {Mode::Off, true};
    if (v == "probe") return {Mode::Probe, true};
    if (v == "1") return {Mode::On, true};
    return {Mode::Off, false};
}
inline const char* mode_name(Mode m) {
    switch (m) {
        case Mode::Off: return "0";
        case Mode::Probe: return "probe";
        case Mode::On: return "1";
    }
    return "?";
}

// A player character's key (3850 captures: the host's 0xA0100001, the joined player's 0xA0100066).
inline bool player_key(uint32_t k) { return (k & 0xFFF00000u) == 0xA0100000u; }

struct Id {
    uint8_t b[16] = {};
};
inline bool id_eq(const Id& a, const Id& b) { return std::memcmp(a.b, b.b, sizeof a.b) == 0; }
inline bool id_zero(const Id& a) {
    for (uint8_t x : a.b) {
        if (x) return false;
    }
    return true;
}
inline uint32_t id_hash(const Id& a) {
    uint32_t h = 2166136261u;  // FNV-1a
    for (uint8_t x : a.b) h = (h ^ x) * 16777619u;
    return h;
}

// Open addressing over N slots (a power of two), at most kProbe looked at per id. One thread writes and reads it (the
// server's). A slot once used stays used (an unspawned id keeps its slot with owner 0), so a lookup chain is never
// cut; when an id finds no slot in its window, the window's slot with owner 0 (else the oldest) is given to it.
template <size_t N>
class OwnerTable {
public:
    static_assert(N >= 2 && (N & (N - 1)) == 0, "N must be a power of two");
    static constexpr size_t kProbe = N < 32 ? N : 32;

    // The id's owner from now on (owner 0 = unspawned). stamp: any rising clock (the oldest is the one evicted).
    void set(const Id& id, uint32_t owner, uint64_t stamp) {
        if (id_zero(id)) return;
        size_t i = id_hash(id) & (N - 1);
        size_t victim = N;
        for (size_t n = 0; n < kProbe; ++n, i = (i + 1) & (N - 1)) {
            Slot& s = s_[i];
            if (!s.used) {
                s = Slot{id, owner, stamp, true};
                ++used_;
                return;
            }
            if (id_eq(s.id, id)) {
                s.owner = owner;
                s.stamp = stamp;
                return;
            }
            if (victim == N || better_victim(s, s_[victim])) victim = i;
        }
        if (s_[victim].owner) ++evicted_;
        s_[victim] = Slot{id, owner, stamp, true};
    }
    // The id unspawned (owner 0) when the table has it; an id it never saw takes no slot. True: it had an owner.
    bool forget(const Id& id) {
        if (id_zero(id)) return false;
        size_t i = id_hash(id) & (N - 1);
        for (size_t n = 0; n < kProbe; ++n, i = (i + 1) & (N - 1)) {
            Slot& s = s_[i];
            if (!s.used) return false;
            if (id_eq(s.id, id)) {
                const bool had = s.owner != 0;
                s.owner = 0;
                return had;
            }
        }
        return false;
    }
    // The id's owner now (0: unspawned or never seen).
    uint32_t owner(const Id& id) const {
        if (id_zero(id)) return 0;
        size_t i = id_hash(id) & (N - 1);
        for (size_t n = 0; n < kProbe; ++n, i = (i + 1) & (N - 1)) {
            const Slot& s = s_[i];
            if (!s.used) return 0;
            if (id_eq(s.id, id)) return s.owner;
        }
        return 0;
    }
    // Every id owned by `who` forgotten (owner 0); returns how many.
    size_t forget_owner(uint32_t who) {
        size_t n = 0;
        if (!who) return 0;
        for (Slot& s : s_) {
            if (s.used && s.owner == who) {
                s.owner = 0;
                ++n;
            }
        }
        return n;
    }
    void clear() {
        for (Slot& s : s_) s = Slot{};
        used_ = 0;
    }
    // Ids with an owner now.
    size_t owned() const {
        size_t n = 0;
        for (const Slot& s : s_) n += s.used && s.owner ? 1 : 0;
        return n;
    }
    size_t used() const { return used_; }
    uint64_t evicted() const { return evicted_; }
    static constexpr size_t size() { return N; }

private:
    struct Slot {
        Id id{};
        uint32_t owner = 0;
        uint64_t stamp = 0;
        bool used = false;
    };
    // An unspawned slot before an owned one; else the older.
    static bool better_victim(const Slot& a, const Slot& b) {
        if ((a.owner == 0) != (b.owner == 0)) return a.owner == 0;
        return a.stamp < b.stamp;
    }
    Slot s_[N]{};
    size_t used_ = 0;
    uint64_t evicted_ = 0;
};

// One key of a 2444, after the server found its on-demand object.
enum class Verdict : uint8_t {
    PassSolo,     // no user 2 now: nobody to arbitrate (the game's own unspawn)
    PassUnknown,  // the id's owner unknown (not seen spawned, or a key that is not a player's)
    PassOwn,      // the requester spawned it itself
    PassOther,    // owner and requester differ but neither is user 2 (cannot happen once the table follows user 2)
    Skip,         // the other player spawned it: this player's unspawn does not remove it
    Count
};
inline const char* verdict_name(Verdict v) {
    switch (v) {
        case Verdict::PassSolo: return "no user 2";
        case Verdict::PassUnknown: return "owner unknown";
        case Verdict::PassOwn: return "its own";
        case Verdict::PassOther: return "neither is user 2";
        case Verdict::Skip: return "the other player's";
        case Verdict::Count: break;
    }
    return "?";
}
// owner: the table's owner of the id (0 unknown); requester: the 2444 sender's character key; user2: user 2's
// character key now (0: no user 2).
inline Verdict decide(uint32_t owner, uint32_t requester, uint32_t user2) {
    if (!user2) return Verdict::PassSolo;
    if (!owner || !requester || !player_key(owner) || !player_key(requester)) return Verdict::PassUnknown;
    if (owner == requester) return Verdict::PassOwn;
    if (owner != user2 && requester != user2) return Verdict::PassOther;
    return Verdict::Skip;
}

// The table follows user 2: when its character key changes (gone, or another one), the ids the previous key owned
// are forgotten (the host's stay). Returns the key to remember now.
template <size_t N>
uint32_t follow_user2(OwnerTable<N>& t, uint32_t remembered, uint32_t now, size_t* forgotten = nullptr) {
    if (now == remembered) return remembered;
    const size_t n = t.forget_owner(remembered);
    if (forgotten) *forgotten = n;
    return now;
}

}  // namespace cdmp::session2::odo
