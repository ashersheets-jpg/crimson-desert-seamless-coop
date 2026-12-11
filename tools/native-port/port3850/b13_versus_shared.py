"""B13 (2026-12-01, the owner's pick: each player at a table, one shared bar) on the native layer (shared world):
1. the challenge picker offers arm wrestling in the shared world too (the near table's stage if this game knows it,
   else the Hernand table's 16005100: each player sits at a table of their own);
2. no seat swap there (seat_tick hides the NPC opponent and seats the other player's copy: two-worlds only; option (1)
   keeps each player's own NPC across the table);
3. the match's stage falls back to the accepted wrestling challenge's stage when this game did not see its table
   scene's PrepareSequencerAck (the joined player's table is a twin made on its own game);
4. [dev] script hooks (TEST ONLY): `challenge <stage>` sends an invite as the picker would; `acceptch` answers one."""
import pathlib
R = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cd-coop-3446\src\mod\net")
A = R / "coop_activity.cpp"
H = R / "coop_activity.h"
D = R / "dev_script.cpp"
s = A.read_text(encoding="utf-8")


def rep(src, old, new, count=1):
    assert src.count(old) == count, (old[:70], src.count(old))
    return src.replace(old, new)


# 4a. the hooks' state
s = rep(s, """std::atomic<int> g_challenge_test{0};
""", """std::atomic<int> g_challenge_test{0};
// [dev] script (TEST ONLY, B13): an invite to this stage as the picker would send it; an accept of the one received.
std::atomic<uint32_t> g_dev_invite{0};
std::atomic<bool> g_dev_accept{false};
""")

# 2 + 3. versus_tick: the lock first (the challenge is read for the stage), no seat in the shared world
s = rep(s, """    const bool live = g_match_on.load() && is_gauge_game(g_match_stage.load()) && !cut && ga && g > 0.0f && g <= 100.0f;
    const std::string game = activity_minigame_name(g_match_stage.load());
    const int test_rate = g_versus_test_rate.load();
    std::lock_guard lock(g_mutex);
    // Only inside an accepted wrestling challenge (or the one-PC test): otherwise a match against the NPC, as normal.
    const bool challenged = (g_ch.state == kChOn && game_of(g_ch.stage) == kGameWrestle) || test_rate > 0;
    seat_tick(g_match_on.load() && is_gauge_game(g_match_stage.load()) &&
              ((challenged && (connected || test_rate > 0) && (g_partner_game || test_rate > 0)) || g_seat_test.load()));""",
          """    const int test_rate = g_versus_test_rate.load();
    std::lock_guard lock(g_mutex);
    // Only inside an accepted wrestling challenge (or the one-PC test): otherwise a match against the NPC, as normal.
    const bool challenged = (g_ch.state == kChOn && game_of(g_ch.stage) == kGameWrestle) || test_rate > 0;
    // B13 (2026-12-01): in the shared world the joined player's table is a twin its own game makes; when this game never
    // saw the table scene's prepare (stage 0), a match inside an accepted wrestling challenge is that challenge's game.
    uint32_t stage = g_match_stage.load();
    if (!stage && g_match_on.load() && g_ch.state == kChOn && game_of(g_ch.stage) == kGameWrestle) stage = g_ch.stage;
    const bool live = g_match_on.load() && is_gauge_game(stage) && !cut && ga && g > 0.0f && g <= 100.0f;
    const std::string game = activity_minigame_name(stage);
    // The seat swap (the other player's copy in the NPC's chair) is the two-worlds versus; the shared world keeps each
    // player's own NPC across the table (the owner's pick, 2026-12-01: each at a table, one shared bar).
    seat_tick(!kNativeLayer && g_match_on.load() && is_gauge_game(stage) &&
              ((challenged && (connected || test_rate > 0) && (g_partner_game || test_rate > 0)) || g_seat_test.load()));""")

# 1. the picker: arm wrestling in the shared world too
s = rep(s, """                    // 2026-11-22: not in the shared world until B13 (the versus is the two-worlds one: both players
                    // in a match at the same table in their own worlds; the joined player cannot start one there yet).
                    if (const uint32_t table = me && !kNativeLayer
                                                   ? cinema_minigame_near(*me, kChallengeNearM, kWrestleStages,
                                                                          std::size(kWrestleStages))
                                                   : 0) {
                        c.options.push_back(table);
                    }""",
          """                    // B13 (2026-12-01): in the shared world too, each player at a table of their own (the owner's
                    // pick): the near table if this game knows it, else the Hernand table's stage (any table will do).
                    if (const uint32_t table = me ? cinema_minigame_near(*me, kChallengeNearM, kWrestleStages,
                                                                         std::size(kWrestleStages))
                                                  : 0) {
                        c.options.push_back(table);
                    } else if (kNativeLayer) {
                        c.options.push_back(kWrestleStages[0]);
                    }""")

# 4b. the hooks in the tick: accept = the Challenge press while one is received; invite = the picker's send
s = rep(s, """    bool pressed = challenge_edge(input::action_down(input::Action::Challenge, focused));
""", """    bool pressed = challenge_edge(input::action_down(input::Action::Challenge, focused));
    if (g_dev_accept.exchange(false)) {  // [dev] acceptch (TEST ONLY)
        std::lock_guard lock(g_mutex);
        if (g_ch.state == kChReceived) pressed = true;
        log::info("Activity: [dev] acceptch: {}", g_ch.state == kChReceived ? "accepting the challenge received"
                                                                            : "no challenge received to accept");
    }
""")
s = rep(s, """        if (c.state == kChPick && now - c.since > kPickMs) c.state = kChNone;
""", """        if (const uint32_t inv = g_dev_invite.exchange(0); inv && (c.state == kChNone || c.state == kChPick)) {
            // [dev] challenge <stage> (TEST ONLY): what the picker's select sends
            g_last_game = inv;
            c = Challenge{};
            c.state = kChSent;
            c.stage = inv;
            c.since = now;
            c.inviter = true;
            send_it = std::make_pair(static_cast<uint8_t>(kInvite), inv);
            toast = std::format("You challenged {} to {}", who, activity_minigame_name(inv));
            log::info("Activity: [dev] challenge: invite to {} ({})", activity_minigame_name(inv), inv);
        }
        if (c.state == kChPick && now - c.since > kPickMs) c.state = kChNone;
""")
s = rep(s, """void activity_set_challenge_test(int mode) { g_challenge_test = mode; }
""", """void activity_set_challenge_test(int mode) { g_challenge_test = mode; }
void activity_dev_invite(uint32_t stage) { g_dev_invite = stage; }
void activity_dev_accept() { g_dev_accept = true; }
""")
A.write_text(s, encoding="utf-8")

h = H.read_text(encoding="utf-8")
h = rep(h, """void activity_set_versus_test(int presses_per_s);""",
        """void activity_set_versus_test(int presses_per_s);
// [dev] script (TEST ONLY, B13): a challenge invite to `stage` as the picker sends it; an accept of the one received.
void activity_dev_invite(uint32_t stage);
void activity_dev_accept();""")
H.write_text(h, encoding="utf-8")
print("activity ok")

d = D.read_text(encoding="utf-8")
d = rep(d, """#include "mod/net/guest_hits.h"
""", """#include "mod/net/guest_hits.h"
#include "mod/net/coop_activity.h"
""")
d = rep(d, "LootLast, TpWaypoint, DuelHit } kind;", "LootLast, TpWaypoint, DuelHit, ChInvite, ChAccept } kind;")
d = rep(d, """        if (kind == "duelhit") {  // duelhit: one duel hit on our own player through the real path (TEST ONLY)
            st.kind = Step::DuelHit;
            steps.push_back(st);
            continue;
        }
""", """        if (kind == "duelhit") {  // duelhit: one duel hit on our own player through the real path (TEST ONLY)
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
""")
d = rep(d, """            } else if (st.kind == Step::DuelHit) {
                log::info("Dev script: duelhit: {}", hits_dev_duel_hit());
""", """            } else if (st.kind == Step::DuelHit) {
                log::info("Dev script: duelhit: {}", hits_dev_duel_hit());
            } else if (st.kind == Step::ChInvite) {
                log::info("Dev script: challenge {} (TEST ONLY: the picker's invite)", st.variant);
                activity_dev_invite(st.variant);
            } else if (st.kind == Step::ChAccept) {
                log::info("Dev script: acceptch (TEST ONLY: accept the challenge received)");
                activity_dev_accept();
""")
D.write_text(d, encoding="utf-8")
print("dev_script ok")
