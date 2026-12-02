// Co-op+ (2026-12-01, a11 shared cutscenes, option (a') of docs/research/shared-cutscenes.md): the story doubles.
// With the story mode on, a story person stands twice in the joined player's own story scenes: the host's own copy
// (bound by a scene of the host's) and a second copy the server makes for user 2's own scene, at the same spot. Each
// game hides the copy that is not its player's own story's, every 2 s:
// - the HOST's game finds the pairs: an NPC bound by a live scene of user 2's own (observer_seq_copy's conflict hold)
//   that stands within 1 m of an NPC bound by a live scene of the host's ledger is a double; user 2's copy is hidden
//   there while user 2's scene still binds it and the two still stand within 3 m (a host copy whose scene ended but
//   still stands there is still its twin);
// - the JOINED player's game (2026-12-02, cs151g1): in the story mode the host's story people reach it as plain world
//   actors, never by a scene of the host's (its 2661 feed saw 0 of them), so it cannot find the pairs itself. The HOST
//   tells it, for each pair it hides, which copy is the host's (a private ChangeAiControlAck 2296: magic 0xC0DE5D0B |
//   u32 the host's copy | u32 user 2's copy | u8 1 hide / 0 show, 13 bytes, server_push_extra; every pair again every
//   10 s); the joined player's game hides the host's copy while that tells it to (refreshed within 30 s) and the two
//   stand within 3 m on its own screen. The private packet is consumed in deliver_all whatever the mode (never the
//   game's).
// 1 = probe (logged once each; the host sends nothing), 2 = hidden with the game's hide setter 0x19C5360 under a bit of
// our own (1 << 40; every game caller passes one fixed bit below 32, so the game never sets or clears it).
#pragma once
#include <cstdint>
#include <span>
#include <string>

namespace cdmp::session2 {
// [session2] story_double_hide: 0 off (default) | 1 probe | 2 hide. Each role's own ini.
void story_double_start(uint32_t mode, bool guest);
std::string story_double_describe();
// The joined player's deliver_all (the network thread), for each packet before the client gets it: true = the host's
// private story-double notice (consumed: never for the game), whatever the mode. Also notes its 2661s (kind 4) / 2810s
// by sequencer for the minute line (diagnostics) when started with guest and a mode.
bool story_double_guest_packet(std::span<const uint8_t> packet) noexcept;
}  // namespace cdmp::session2
