#pragma once
// Co-op+ (2026-11-11, build 1.0.0.3576): an NPC's AI goes to the player who can still see it.
//
// Measured (ff3): the host draws its bandits, then goes 108 m away; the guest stays among them. From that moment
// every bandit keeps exactly its position and pose and the guest takes no damage. Cause (research notes, local):
// - an NPC's controller is a user key at [actor+0x90], written ONCE when the actor is created; only the controller's
//   client runs its AI, and the server accepts AI / movement requests from the controller only;
// - the server shows a user only the actors in the 3x3 block of 64 m sectors around its character; outside it the
//   client gets RemoveActorAck and no longer has the actor at all.
// So an NPC whose controller walked out of its block is driven by nobody, although another player stands next to it.
//
// What this does, on the host's server thread once a second: for every NPC with no owner user whose controller's
// character is outside the NPC's 3x3 block (or whose controller is gone) while another player's character is inside
// it, for two checks in a row: [actor+0x90] = that player's user key, then the game's own "AI restart" steps (what its
// AiControlChangeCheatReq handler runs: AI session + 1, move session + 1, action reset). The new controller's client is
// told with a private form of ChangeAiControlAck (2660) that its receive hook turns into: client actor+0x90 = my user
// key, control mode recomputed (exe+0x5AF410), then the game's own 2660 (action reset, "OnAi"). The same rule hands
// the NPC back when that player leaves and the first one is there.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace cdmp::session2 {

// [session2] ai_handoff = 0 | probe | 1. probe: counted and logged as "would", nothing written. The client part (the
// receive hook's answer to the private 2660) is on in both roles whenever the mode is not 0.
// fight (2026-11-16, B18, [session2] ai_handoff_fight, default 1): the FIGHT rule, on its own or with the mode above. Measured
// (cs40a / cs40b): the host's quest bandits are driven by the host's client and go for the host, even while only the
// guest fights them (27 blows on the idle host, 3 on the guest). So: an NPC the other player hit in the last 4 s,
// that the host has not hit for 6 s, with that player within 20 m and nearer than the host, goes to that player;
// the same the other way back. At most one hand-over per NPC in 10 s.
void ai_handoff_start(std::string_view mode, bool guest, bool fight = false);
// The host's network thread (session2's tunnel_tick, its only caller; plain statics): asks for the server-thread check
// once a second while a second player is in the world.
// The DEPARTURE sweep (2026-11-21, revised after two reviews the same day): when the other player LEAVES (its
// goodbye under way, or its session gone: a lost link, a crash) or begins a real LOAD (fast travel, a respawn: its
// move phase past the move's 2549, move_phase_loading), one check runs: every NPC (no owner user) in the host's own
// 3x3 block of 64 m sectors whose controller is not the host goes back to the host's game (at most 48 a second), as
// the other game no longer has it; after a departure also a check every 10 s while the host is alone in its world,
// at most 10 minutes, until no NPC anywhere has such a controller. Without it, an enemy the other player fought when
// it left would stand still for the host (the distance rule above is off in the release). Only the host's block:
// NPCs born under the other player at the destination of its load, given to a host whose game does not have them,
// would stand still for it when it arrives. Its ride / catch / passenger entries are forgotten when it leaves or
// loads (a stale ride would hand a mount nobody rides to its game when it comes back). The other rules still run only
// while the other player is in the world.
void ai_handoff_tick() noexcept;
// The SERVER thread (trade_probe's entry 0xC0DE0008, the host's own request).
void ai_handoff_server_tick() noexcept;
// The client's packet thread, both roles, before the game reads a server packet (the sniffer's OnRecvPacket hook, the
// mod's own injected packets included). True = the game must not see this packet.
bool ai_handoff_client_recv(const uint8_t* packet, size_t size) noexcept;
// The RIDE rule (2026-11-18, Borque: the joined player's horse-taming minigame never ends; its cart is not seen by
// the host): an NPC mount or vehicle (no owner user) that a player rides runs on that player's game while ridden, as
// the server accepts a mount's AI / movement requests from its controller only. mount_sync calls this from the host's
// SERVER-realm vf53 / RideOff (any thread; atomics only): on = mounted (rider's character key, the NPC's key), off =
// the rider left it. The host's server tick hands the NPC over; the fight rule leaves a ridden NPC alone.
void ai_handoff_note_ride(uint32_t rider_key, uint32_t mount_key, bool on) noexcept;
// The other player's character noted on that mount by the ride rule (seat 0), 0 = none. Any thread (atomics).
uint32_t ai_handoff_ridden_by(uint32_t mount_key) noexcept;
// Passengers (2026-11-19, Borque 18 Nov 13:36: boarding an NPC's cart as a passenger, seat 1, made him wanted):
// boarding sends frame events that name the vehicle and its driver, the tally took them for the other player's hits,
// and the fight rule gave cart and driver to the passenger's game, where the driver got hurt. mount_sync notes a
// player seated on a seat other than 0 (on) and the RideOff (off); while the other player is a passenger the fight rule
// hands nothing to it. Host role only, any thread (atomics).
void ai_handoff_note_passenger(uint32_t rider_key, uint32_t vehicle_key, bool on) noexcept;
// The catch rule (2026-11-18, Borque: "catching small animals plays the animation but catches nothing"): the host's
// server accepted the other player's catch interaction (2671 result 0, shop_probe's C point) on an NPC. In single
// player the catcher's own game runs the animal while it is caught; with its AI left on the host the guest's catch
// never ends. The next server tick hands that NPC to the catcher's game for kCatchMs (the fight rule leaves it alone
// meanwhile). Host role only; the other player's character and the catch interactions only.
void ai_handoff_note_catch(uint32_t catcher_key, uint32_t npc_key, uint32_t interaction) noexcept;
// [session2] ai_handoff_catch (default 1): 0 turns the catch rule off (cs65's control run).
void ai_handoff_set_catch(bool on) noexcept;
// The TALK rule (2026-11-21, Borque 17 Nov: "the guest's interact opens the NPC's menu but the NPC keeps walking; the
// host's NPCs stop and look"): in single player the talking player's own game runs the NPC, and its AI is what stops
// it and turns it to the player. The host's server accepted another interaction of the other player (not a catch) on
// a person (type 3): the next server tick hands that NPC to the talker's game while the talker stays beside it
// (kTalkEndM, after a kTalkGraceMs grace); when the talker walks off it goes back to the game that ran it before (if
// that player is still in the world and within 60 m of the NPC: a farther game may not have it any more, and the
// NPC would stand still for the talker; it stays with the talker then). The fight rule leaves it alone meanwhile. Host role only. shop_probe's C point
// calls ai_handoff_note_catch for every accepted interaction of user 2: the catches go to the catch rule, the rest to
// this one. [session2] ai_handoff_talk (default 1): 0 turns it off.
void ai_handoff_set_talk(bool on) noexcept;
// The MINIGAME rule (2026-11-21, B14 cs86c): the opponent the server spawns for the other player's minigame
// (SpawnMiniGameCharacterAck to user 2) was driven by the host's game, so the other player's match never started ("E
// Push" for good). In single player the player's own client runs its opponent. The host's take_frame notes the
// opponent (on) at that Ack and drops it (off) at its UnspawnMiniGameCharacterAck; meanwhile the server tick hands it
// to the player's game, and the fight / talk rules leave it alone. Host role only; the other player's matches only.
void ai_handoff_note_minigame(uint32_t player_key, uint32_t npc_key, bool on) noexcept;
// [session2] ai_handoff_minigame (default 1): 0 turns the minigame rule off.
void ai_handoff_set_minigame(bool on) noexcept;
// The GIMMICK rule (2026-12-03, P1 fishing; build/decomp/notes_gimmick_handoff.md section 4, private): a world gimmick
// (type 7) runs its frame events only on its controller's client, and every world gimmick's controller is the host. The
// fishing dock's fish come from such a gimmick's frame events (cs153f: 0xB01004A8, its summons 2594 sent by the host's
// client right after the host arrived), so with the host far away no fish exists near the joined player (cs153g: no
// client ran it, the cast's mark never turned blue). [session2] gimmick_handoff = 0 | probe | 1, HOST: on the server
// check (once a second), a world gimmick (no owner user) whose controller is the host, with the host's character more
// than 60 m away and the other player's within 50 m (wider than the NPCs' 30 m: the summoner fires when its
// controller's player ARRIVES in its area), for two checks in a row, goes to the other player: [K+0x90] =
// its user and the private 2660 notice to both games (their client +0x90). None of the NPC steps (the game's AI restart
// reads components a gimmick may lack) and never the game's own 2660 (its handler reports an error for an actor with
// no AI). Back to the host the same way (the host within 50 m, the other player more than 60 m away: the host must own
// it before it arrives too), and every gimmick this rule moved goes back to the host when the other player leaves or
// loads. Never a gimmick within 4 m of the other player (docked to its character: the rod, the grappling device) or one
// that moved between the two checks (docked to an NPC or a cart). If the other player's notice cannot be queued (its
// queue over half its budget), the server's write is undone and the gimmick waits for a later check. probe: "would"
// lines, nothing written (so no hand-back is ever seen in probe).
void ai_handoff_set_gimmicks(std::string_view mode) noexcept;
// The gimmick USE rule (2026-12-03; [session2] gimmick_use, default 0; HOST): the same cause BESIDE the host (cs133a:
// the joined player's climb through a church window, interaction 0x2BA1 on gimmick 0xB04022F6, accepted by the server,
// then nothing for its character: the window's frame events run on the host's game only). shop_probe's C point notes
// every interaction of the other player the server accepts (ai_handoff_note_catch); a world gimmick among them goes to
// that player's game at the next server check (within a second; no two-check wait, the use is under way) while the
// player stays within 8 m of it (after a 4 s grace; at most 10 minutes), then back to the host's game if the host is
// within 50 m (else it stays, and the distance rule above or the departure sweep takes it back). Only from the host's
// game; the same private notice, the same undo for a full queue, the same departure sweep. A first use may still do
// nothing (its frame event already refused on the user's game); the next one runs there.
// 2026-12-03 review: only a use within 8 m of the gimmick goes out, never one within 4 m of the host's character; a kept
// one (its use ended with the host far) goes back once the host is within 50 m and its game's player beyond 8 m (with the
// distance rule off; checked every 2 s), and at once when the host uses it (ai_handoff_note_host_use).
void ai_handoff_set_gimmick_use(bool on) noexcept;
// The host's own accepted interaction (shop_probe's C point, result 0): with a gimmick rule on, a world gimmick a rule
// gave to the other player's game goes back to the host's at the next server check (else the host's own frame-event
// runner refuses the host's use). Host role only, any thread.
void ai_handoff_note_host_use(uint32_t key) noexcept;
std::string ai_handoff_describe();

}  // namespace cdmp::session2
