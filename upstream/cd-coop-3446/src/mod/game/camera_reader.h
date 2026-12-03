#pragma once
// Reads the game camera (read-only) and projects world positions to screen
// pixels. Layout from CrimsonDesertTelemetry + live checks with cdmp_probe:
//   camera  = [exe+0x6C8CF30] (vtable exe+0x5D20718)
//   block   = [camera+0x428]  (sanity: block+0xAC0 == 6360000.0f)
//   block+0x80 position, +0x90 forward, +0x3E0 view 4x4, +0x4E0 projection 4x4

#include <cstdint>
#include <optional>
#include <string>

#include "common/protocol.h"

namespace cdmp::game {

struct CameraData {
    proto::Vec3 position;  // as stored by the game (space decided by caller)
    proto::Vec3 forward;
    proto::Vec3 right;
    proto::Vec3 up;
    float p00 = 0, p11 = 0;  // projection scale X / Y
    bool axes_from_view = false;  // right/up taken from the view matrix
    // Diagnostics only (2026-12-02, the prologue's tag): the projection's off-centre terms, and the eye the view
    // matrix implies with its translation in row 3 (a) or column 3 (b); project() uses none of these.
    float off[4] = {0, 0, 0, 0};  // proj[2], proj[6], proj[8], proj[9]
    proto::Vec3 eye_a{}, eye_b{};
    bool eye_ok = false;
    float fwd_dev_deg = -1.0f;  // the angle between `forward` and the view matrix's third axis (project() uses forward)
    // 2026-12-03 (the prologue tag, pp79-newsave): in some cameras (the New Co-op Save prologue, arm wrestling, a
    // chest) the view matrix's right and third axes come negated while its translation does not: its eye stands
    // 20-22 km away (twice the block's distance from the origin) and right points left (the tags mirrored).
    // flip_eye_m: the eye with those two axes negated back (m from the block position; -1 = not tried);
    // view_flipped: that eye within 1 m, so right and forward were taken from the view negated back.
    float flip_eye_m = -1.0f;
    bool view_flipped = false;
};

class CameraReader {
public:
    bool init();
    std::optional<CameraData> read();
    const std::string& last_failure() const { return last_failure_; }

private:
    std::nullopt_t fail(const char* why);
    bool enabled_ = false;
    uintptr_t base_ = 0;
    std::string last_failure_;
};

struct ScreenPoint {
    float x = 0, y = 0;
    float depth = 0;  // distance along the view direction (m)
};

// `target` and `camera_pos` must be in the same space. Returns nullopt when
// the point is behind the camera or too close to it.
std::optional<ScreenPoint> project(const CameraData& cam, const proto::Vec3& camera_pos,
                                   const proto::Vec3& target, float width, float height);

}  // namespace cdmp::game
