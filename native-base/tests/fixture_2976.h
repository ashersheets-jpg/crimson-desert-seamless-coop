#pragma once
// Captures recorded on 1.0.0.2976 whose PAYLOAD layout changed since (opmap_2976.h only renumbers the opcode). Today's
// sizes come from the logic's own constants, so a port that changes them changes these upgrades too.
//
//   PrepareSequencerAck (2976: 2661): u8 kind | u32 actor | play data | n x 11-byte binding. The bindings start at
//     +91 on 2976 and at osq::kPreparePrefix (92) since 3576. Where the new byte sits is known only from one
//     3576-era packet (build/port3479/scripts/rain.txt, an injected 2661): its 0x7FFFFFFF field is at payload +69
//     where every 2976 capture has it at +68, and the bytes before it are zero in both. So a zero goes in at +68:
//     kind, actor, owner +5, sequencer +9, resource hash +27 and the bindings keep their values.
//   MoveFieldAck (2976: 2174): 17 + n x 0x30 on 2976, 17 + n x tpl::kRecord (0x38) since 3549; the owner stays at +9.
//     The logic reads nothing inside a record, so each record gets its 8 new bytes as zeros at its end.

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "mod/session2/observer_seq_copy_logic.h"
#include "mod/session2/travel_probe_logic.h"
#include "opmap_2976.h"

namespace cdmp::tests {

inline constexpr uint16_t kOpPrepare2976 = 2661, kOpMoveField2976 = 2174;
inline constexpr size_t kPreparePrefix2976 = 91, kPrepareGrowAt2976 = 68, kMoveRecord2976 = 0x30;

// A 2976 PrepareSequencerAck PAYLOAD (no header) in today's layout. Anything that is not 91 + 11 n bytes is returned
// as it is.
inline std::vector<uint8_t> prepare_payload_2976(std::vector<uint8_t> p) {
    namespace osq = cdmp::session2::osq;
    static_assert(osq::kPreparePrefix >= kPreparePrefix2976);
    if (p.size() < kPreparePrefix2976 || (p.size() - kPreparePrefix2976) % osq::kBindingWire != 0) return p;
    p.insert(p.begin() + kPrepareGrowAt2976, osq::kPreparePrefix - kPreparePrefix2976, uint8_t{0});
    return p;
}

// A 2976 MoveFieldAck PAYLOAD in today's layout. Anything that is not 17 + 0x30 n bytes is returned as it is.
inline std::vector<uint8_t> move_field_payload_2976(std::vector<uint8_t> p) {
    namespace tpl = cdmp::session2::tpl;
    static_assert(tpl::kRecord >= kMoveRecord2976);
    if (p.size() < tpl::kMoveFieldHead || (p.size() - tpl::kMoveFieldHead) % kMoveRecord2976 != 0) return p;
    std::vector<uint8_t> out(p.begin(), p.begin() + tpl::kMoveFieldHead);
    for (size_t at = tpl::kMoveFieldHead; at < p.size(); at += kMoveRecord2976) {
        out.insert(out.end(), p.begin() + at, p.begin() + at + kMoveRecord2976);
        out.insert(out.end(), tpl::kRecord - kMoveRecord2976, uint8_t{0});
    }
    return out;
}

// A whole 2976 packet (u16 opcode | i8 slot | u16 length = the rest): the payloads above in today's layout (and the
// length field with them), then the opcode renumbered (renumber_2976_packet). Anything else is only renumbered.
inline void upgrade_2976_packet(std::vector<uint8_t>& raw) {
    constexpr size_t kHead = 5;
    if (raw.size() < kHead || static_cast<size_t>(raw[3] | raw[4] << 8) != raw.size() - kHead) return;
    const uint16_t op = static_cast<uint16_t>(raw[0] | raw[1] << 8);
    if (op == kOpPrepare2976 || op == kOpMoveField2976) {
        std::vector<uint8_t> payload(raw.begin() + kHead, raw.end());
        payload = op == kOpPrepare2976 ? prepare_payload_2976(std::move(payload))
                                       : move_field_payload_2976(std::move(payload));
        raw.resize(kHead);
        raw[3] = static_cast<uint8_t>(payload.size());
        raw[4] = static_cast<uint8_t>(payload.size() >> 8);
        raw.insert(raw.end(), payload.begin(), payload.end());
    }
    renumber_2976_packet(raw);
}

}  // namespace cdmp::tests
