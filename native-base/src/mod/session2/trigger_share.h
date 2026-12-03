#pragma once
// Co-op+ (2026-11-16 on 1.0.0.3663, shelved; ported 2026-12-03 to 1.0.0.3850), ROADMAP B07 / P1 fishing, HOST only.
// [session2] trigger_share = 0 (default) | probe | 1.
//
// cs31a (3663, both players at Fort Windridge, both games' packets recorded): the host's server sends the place's game
// play trigger states (ChangeGamePlayTriggerStateAck: u8 4 | u32 character | n x {u32 trigger, u8 state}) and a
// character list (UpdateForbiddenCharacterListAck) to the HOST's character only. The joined player's client, without
// those states, never reports entering the place's triggers (GamePlayTriggerInfoEnterReq: the host's client sent 56,
// the joined player's 0). cs31c (3663, this module): with the copies the joined player's client sent 71.
// 2026-12-03 (cs153h / cs153i, 3850): the fishing dock's fish summoners fire when their CONTROLLER's character arrives,
// and a joined player alone at the dock never summons, even with the summoners handed to its game (the gimmick rule:
// 196 hand-overs, 0 frame-event runs on its game): the arrival is most likely that trigger report. This copies the host
// character's trigger packets to the joined player with its own key, live and replayed (the last 64) when it enters
// the world, as cs31c did.
// 3850 opcodes (build/port3850/troc_3840_3850.csv): ChangeGamePlayTriggerStateAck 2544, UpdateForbiddenCharacterListAck
// 2794 (GamePlayTriggerInfoEnterReq 2960, counted from the joined player's side by the sniffer's own counts).
// probe: the copies are decided and logged, none is sent.

#include <cstddef>
#include <cstdint>
#include <string>

namespace cdmp::session2 {

void trigger_share_start(const std::string& mode, bool guest);
// The host client's packets (the sniffer's tap, its writer thread).
void trigger_share_host_sniffed(const uint8_t* packet, size_t size, bool server_to_client) noexcept;
// The network thread, every loop turn: the kept packets replayed when the joined player enters the world.
void trigger_share_tick() noexcept;
std::string trigger_share_describe();  // "" when off

}  // namespace cdmp::session2
