// The on-demand gimmick tug of war (2026-12-03, cs153q / cs153r / cs153s): ondemand_owner's pure logic
// (ondemand_owner_logic.h), with no game: the mode parser, the owner table (set, forget, eviction, follow user 2) and
// the decision for each key of an unspawn request, on the ids and keys of the captures.
#include "mod/session2/ondemand_owner_logic.h"

#include <cstdio>
#include <cstring>

namespace odo = cdmp::session2::odo;

namespace {

int failures = 0;
#define CHECK(c)                                                    \
    do {                                                            \
        if (!(c)) {                                                 \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); \
            ++failures;                                             \
        }                                                           \
    } while (0)

constexpr uint32_t kHost = 0xA0100001u, kUser2 = 0xA0100066u, kOtherUser2 = 0xA0100067u;

odo::Id id_from(const char* hex) {
    odo::Id id;
    auto nib = [](char c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; };
    for (size_t i = 0; i < 16 && hex[0] && hex[1]; ++i, hex += 2) {
        id.b[i] = static_cast<uint8_t>(nib(hex[0]) * 16 + nib(hex[1]));
    }
    return id;
}
odo::Id id_n(uint32_t n) {
    odo::Id id;
    std::memcpy(id.b, &n, 4);
    id.b[15] = 0x5A;
    return id;
}

void test_mode() {
    CHECK(odo::parse_mode("").mode == odo::Mode::Off);
    CHECK(odo::parse_mode("0").mode == odo::Mode::Off);
    CHECK(odo::parse_mode(" probe ").mode == odo::Mode::Probe);
    CHECK(odo::parse_mode("1\r").mode == odo::Mode::On);
    CHECK(!odo::parse_mode("yes").known);
    CHECK(odo::parse_mode("yes").mode == odo::Mode::Off);
    CHECK(std::strcmp(odo::mode_name(odo::Mode::Probe), "probe") == 0);
}

void test_keys() {
    CHECK(odo::player_key(kHost));
    CHECK(odo::player_key(kUser2));
    CHECK(!odo::player_key(0xB0100432u));  // the dock's summoner (a gimmick actor)
    CHECK(!odo::player_key(0x90100000u));  // a user key, not a character
    CHECK(!odo::player_key(0));
}

void test_table() {
    odo::OwnerTable<64> t;
    // Ids of cs153q (each flipped 12-16 times between the two players).
    const odo::Id a = id_from("CCFE01840A0D00155DAE261D00000000");
    const odo::Id b = id_from("7BB85B09F70E74563CC7956500000000");
    CHECK(t.owner(a) == 0);
    t.set(a, kUser2, 1);
    t.set(b, kHost, 2);
    CHECK(t.owner(a) == kUser2);
    CHECK(t.owner(b) == kHost);
    CHECK(t.owned() == 2);
    t.set(a, kHost, 3);  // spawned again by the other player
    CHECK(t.owner(a) == kHost);
    CHECK(t.used() == 2);
    CHECK(t.forget(a));
    CHECK(t.owner(a) == 0);
    CHECK(!t.forget(a));  // already unspawned
    const odo::Id never = id_from("0102030405060708090A0B0C0D0E0F10");
    CHECK(!t.forget(never));  // never seen: takes no slot
    CHECK(t.used() == 2);
    CHECK(t.owner(odo::Id{}) == 0);  // the zero id is never stored
    t.set(odo::Id{}, kHost, 4);
    CHECK(t.used() == 2);
    // forget_owner: only that owner's ids
    t.set(a, kUser2, 5);
    CHECK(t.forget_owner(kUser2) == 1);
    CHECK(t.owner(a) == 0);
    CHECK(t.owner(b) == kHost);
    t.clear();
    CHECK(t.used() == 0 && t.owner(b) == 0);
}

void test_eviction() {
    odo::OwnerTable<8> t;  // kProbe = 8: the whole table is every id's window
    for (uint32_t n = 1; n <= 8; ++n) t.set(id_n(n), kHost, n);
    CHECK(t.used() == 8);
    for (uint32_t n = 1; n <= 8; ++n) CHECK(t.owner(id_n(n)) == kHost);
    // full: a 9th id takes the oldest owned slot (id 1)
    t.set(id_n(9), kUser2, 9);
    CHECK(t.owner(id_n(9)) == kUser2);
    CHECK(t.owner(id_n(1)) == 0);
    CHECK(t.evicted() == 1);
    // an unspawned slot goes before any owned one, even a newer one
    CHECK(t.forget(id_n(7)));
    t.set(id_n(10), kHost, 10);
    CHECK(t.owner(id_n(10)) == kHost);
    CHECK(t.owner(id_n(2)) == kHost);  // the oldest owned one stayed
    CHECK(t.evicted() == 1);           // an unspawned slot is not counted as evicted
    // every remaining id still found
    for (uint32_t n : {2u, 3u, 4u, 5u, 6u, 8u, 9u, 10u}) CHECK(t.owner(id_n(n)) != 0);
}

void test_decide() {
    using V = odo::Verdict;
    // cs153q: the joined player's client asks to unspawn the host's object (G- after H+)
    CHECK(odo::decide(kHost, kUser2, kUser2) == V::Skip);
    // and the host's client the joined player's (H- after G+)
    CHECK(odo::decide(kUser2, kHost, kUser2) == V::Skip);
    // a player's own object always goes
    CHECK(odo::decide(kHost, kHost, kUser2) == V::PassOwn);
    CHECK(odo::decide(kUser2, kUser2, kUser2) == V::PassOwn);
    // unknown owner, or keys that are not players': the game's own unspawn
    CHECK(odo::decide(0, kUser2, kUser2) == V::PassUnknown);
    CHECK(odo::decide(kHost, 0, kUser2) == V::PassUnknown);
    CHECK(odo::decide(0xB0100432u, kUser2, kUser2) == V::PassUnknown);
    // no user 2 now
    CHECK(odo::decide(kUser2, kHost, 0) == V::PassSolo);
    CHECK(odo::decide(kHost, kHost, 0) == V::PassSolo);
    // a previous user 2's object and the host: neither is user 2 now
    CHECK(odo::decide(kOtherUser2, kHost, kUser2) == V::PassOther);
    for (int v = 0; v < static_cast<int>(V::Count); ++v) CHECK(std::strcmp(odo::verdict_name(static_cast<V>(v)), "?") != 0);
}

void test_follow_user2() {
    odo::OwnerTable<64> t;
    t.set(id_n(1), kHost, 1);    // spawned before user 2 came
    uint32_t rem = 0;
    size_t gone = 99;
    rem = odo::follow_user2(t, rem, kUser2, &gone);  // user 2 logs in: the host's ids stay
    CHECK(rem == kUser2 && gone == 0);
    CHECK(t.owner(id_n(1)) == kHost);
    t.set(id_n(2), kUser2, 2);
    rem = odo::follow_user2(t, rem, kUser2);  // no change
    CHECK(t.owner(id_n(2)) == kUser2);
    gone = 0;
    rem = odo::follow_user2(t, rem, 0, &gone);  // user 2 gone: its ids forgotten
    CHECK(rem == 0 && gone == 1);
    CHECK(t.owner(id_n(2)) == 0);
    CHECK(t.owner(id_n(1)) == kHost);
    // with user 2 gone the host's unspawns always pass
    CHECK(odo::decide(t.owner(id_n(1)), kHost, rem) == odo::Verdict::PassSolo);
    // a new user 2 (another key) after an old one that was never forgotten
    t.set(id_n(3), kOtherUser2, 3);
    rem = odo::follow_user2(t, kOtherUser2, kUser2, &gone);
    CHECK(rem == kUser2 && gone == 1 && t.owner(id_n(3)) == 0);
}

// The tug of war of cs153q's id 7BB85B09..: G+ H- G+ H- ... (each unspawn by the other player's client). With the
// table fed by the Acks and the decision applied, the host's unspawns are skipped and the id stays the joined
// player's: no more flips.
void test_tug_of_war() {
    odo::OwnerTable<64> t;
    const odo::Id id = id_from("7BB85B09F70E74563CC7956500000000");
    uint64_t clock = 0;
    t.set(id, kUser2, ++clock);  // 277.7 G+
    int flips = 0, skipped = 0;
    for (int round = 0; round < 6; ++round) {
        // the host's client asks to unspawn it
        const auto v = odo::decide(t.owner(id), kHost, kUser2);
        if (v == odo::Verdict::Skip) {
            ++skipped;
            continue;  // no unspawn, no Ack, no respawn
        }
        t.forget(id);               // H-
        t.set(id, kUser2, ++clock);  // G+ again
        ++flips;
    }
    CHECK(flips == 0 && skipped == 6);
    // the joined player leaves: its own unspawn goes; then the host may spawn it and own it
    CHECK(odo::decide(t.owner(id), kUser2, kUser2) == odo::Verdict::PassOwn);
    t.forget(id);
    CHECK(odo::decide(t.owner(id), kHost, kUser2) == odo::Verdict::PassUnknown);
    t.set(id, kHost, ++clock);
    CHECK(odo::decide(t.owner(id), kUser2, kUser2) == odo::Verdict::Skip);
}

}  // namespace

int main() {
    test_mode();
    test_keys();
    test_table();
    test_eviction();
    test_decide();
    test_follow_user2();
    test_tug_of_war();
    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("optd_ondemand_owner: all passed\n");
    return 0;
}
