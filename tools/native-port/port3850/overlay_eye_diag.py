"""2026-12-02 (ROADMAP: the friend's tag off to the side on the HOST's screen in the New Co-op Save prologue; cs151g2
"Overlay diag" self on screen (1060, 843) with the character drawn at ~(790, 800); at Nas River (807, 739), right).
LOG ONLY: the layer's 5 s "Overlay diag" line also prints what could explain it, so the next full pass's newsave step
(the prologue) answers it:
  - the projection's off-centre terms (proj[2] / proj[6] / proj[8] / proj[9]; a lens shift moves every point by a
    constant NDC offset, which project() ignores),
  - the eye position the VIEW matrix implies, for both places a translation can sit (row 3 or column 3), and how far
    each is from the block position project() uses.
Nothing drawn changes. Apply with the other source switches after chain c (no test may run)."""
import pathlib
L = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cd-coop-3446\src\mod")


def rep(path, old, new):
    s = path.read_text(encoding="utf-8")
    assert s.count(old) == 1, (path.name, old)
    path.write_text(s.replace(old, new), encoding="utf-8")


H = L / "game/camera_reader.h"
rep(H, """    bool axes_from_view = false;  // right/up taken from the view matrix
};""", """    bool axes_from_view = false;  // right/up taken from the view matrix
    // Diagnostics only (2026-12-02, the prologue's tag): the projection's off-centre terms, and the eye the view
    // matrix implies with its translation in row 3 (a) or column 3 (b); project() uses none of these.
    float off[4] = {0, 0, 0, 0};  // proj[2], proj[6], proj[8], proj[9]
    proto::Vec3 eye_a{}, eye_b{};
    bool eye_ok = false;
    float fwd_dev_deg = -1.0f;  // the angle between `forward` and the view matrix's third axis (project() uses forward)
};""")

C = L / "game/camera_reader.cpp"
rep(C, """#include <cmath>
""", """#include <algorithm>
#include <cmath>
""")
rep(C, """bool axes_from_view(const float m[16], const Vec3& forward, Vec3& right, Vec3& up) {
    const Vec3 rows[3] = {{m[0], m[1], m[2]}, {m[4], m[5], m[6]}, {m[8], m[9], m[10]}};
    const Vec3 cols[3] = {{m[0], m[4], m[8]}, {m[1], m[5], m[9]}, {m[2], m[6], m[10]}};
    for (const Vec3* axes : {rows, cols}) {
        if (!math::is_orthonormal(axes[0], axes[1], axes[2], 0.05f)) continue;
        if (std::fabs(math::dot(axes[2], forward)) < 0.98f) continue;
        right = axes[0];
        up = axes[1];
        return true;
    }
    return false;
}""", """bool axes_from_view(const float m[16], const Vec3& forward, Vec3& right, Vec3& up, Vec3* third = nullptr) {
    const Vec3 rows[3] = {{m[0], m[1], m[2]}, {m[4], m[5], m[6]}, {m[8], m[9], m[10]}};
    const Vec3 cols[3] = {{m[0], m[4], m[8]}, {m[1], m[5], m[9]}, {m[2], m[6], m[10]}};
    for (const Vec3* axes : {rows, cols}) {
        if (!math::is_orthonormal(axes[0], axes[1], axes[2], 0.05f)) continue;
        if (std::fabs(math::dot(axes[2], forward)) < 0.98f) continue;
        right = axes[0];
        up = axes[1];
        if (third) *third = axes[2];
        return true;
    }
    return false;
}

// eye = -(t.x * right + t.y * up + t.z * third): the point the view matrix maps to the origin.
Vec3 eye_from(const Vec3& t, const Vec3& right, const Vec3& up, const Vec3& third) {
    return {-(t.x * right.x + t.y * up.x + t.z * third.x), -(t.x * right.y + t.y * up.y + t.z * third.y),
            -(t.x * right.z + t.y * up.z + t.z * third.z)};
}""")
rep(C, """    cam.axes_from_view = axes_from_view(view, cam.forward, cam.right, cam.up);
    if (!cam.axes_from_view) {""", """    Vec3 third{};
    cam.axes_from_view = axes_from_view(view, cam.forward, cam.right, cam.up, &third);
    cam.off[0] = proj[2];
    cam.off[1] = proj[6];
    cam.off[2] = proj[8];
    cam.off[3] = proj[9];
    if (cam.axes_from_view) {
        cam.eye_a = eye_from({view[12], view[13], view[14]}, cam.right, cam.up, third);
        cam.eye_b = eye_from({view[3], view[7], view[11]}, cam.right, cam.up, third);
        cam.eye_ok = math::is_finite(cam.eye_a) && math::is_finite(cam.eye_b);
        const float c = std::fabs(math::dot(third, cam.forward)) / std::max(1e-6f, math::length(third));
        cam.fwd_dev_deg = std::acos(std::min(1.0f, c)) * 57.2958f;
    }
    if (!cam.axes_from_view) {""")

U = L / "render/hud.cpp"
rep(U, """        log::info("Overlay diag: frames {} | cam {} space, axes {} | cam->player {:.2f} m | "
                  "self on screen {} | fov {:.1f} deg",
                  st.frames_drawn, cam_is_local ? "chunk-local" : "world",
                  cam->axes_from_view ? "from view matrix" : "fallback (cross)",
                  math::length(math::sub(*cam_world, d.local->position)),
                  self ? std::format("({:.0f}, {:.0f}) of {:.0f}x{:.0f}, depth {:.2f}", self->x,
                                     self->y, width, height, self->depth)
                       : std::string("behind camera"),
                  2.0f * std::atan(1.0f / cam->p11) * 57.2958f);""",
    """        log::info("Overlay diag: frames {} | cam {} space, axes {} | cam->player {:.2f} m | "
                  "self on screen {} | fov {:.1f} deg | proj off-centre {:.3f} {:.3f} {:.3f} {:.3f} | view eye "
                  "a {} b {} (m from the block position) | forward vs view axis {:.2f} deg",
                  st.frames_drawn, cam_is_local ? "chunk-local" : "world",
                  cam->axes_from_view ? "from view matrix" : "fallback (cross)",
                  math::length(math::sub(*cam_world, d.local->position)),
                  self ? std::format("({:.0f}, {:.0f}) of {:.0f}x{:.0f}, depth {:.2f}", self->x,
                                     self->y, width, height, self->depth)
                       : std::string("behind camera"),
                  2.0f * std::atan(1.0f / cam->p11) * 57.2958f, cam->off[0], cam->off[1], cam->off[2],
                  cam->off[3],
                  cam->eye_ok ? std::format("{:.2f}", math::length(math::sub(cam->eye_a, cam->position)))
                              : std::string("-"),
                  cam->eye_ok ? std::format("{:.2f}", math::length(math::sub(cam->eye_b, cam->position)))
                              : std::string("-"),
                  cam->fwd_dev_deg);""")
print("ok")
