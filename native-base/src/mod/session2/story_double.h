// Co-op+ (2026-12-01, a11 shared cutscenes, option (a') of docs/research/shared-cutscenes.md): the story doubles.
// With the story mode on, the host's game shows two of each story person in the joined player's own story scenes: the
// host's own (bound by a scene of the host's) and a second copy the server makes for user 2's own scene, at the same
// spot. On the HOST's game every 2 s: an NPC bound by a live scene of user 2's own (observer_seq_copy's conflict hold)
// that stands within 1 m of an NPC bound by a live scene of the host's ledger is a double. 1 = probe (logged once
// each), 2 = hidden with the game's hide setter 0x19C5360 under a bit of our own (1 << 40; every game caller passes one
// fixed bit below 32, so the game never sets or clears it), shown again when no live scene of user 2's own binds it.
#pragma once
#include <cstdint>
#include <string>

namespace cdmp::session2 {
// [session2] story_double_hide: 0 off (default) | 1 probe | 2 hide. The host only.
void story_double_start(uint32_t mode, bool guest);
std::string story_double_describe();
}  // namespace cdmp::session2
