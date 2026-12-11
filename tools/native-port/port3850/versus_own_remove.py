"""Remove the [dev] versus_own_holder switch (B13): cs150f (2026-12-02) showed it picks OTHER objects that only look
like a minigame holder (a gauge-like float at +0xD30 and a character key somewhere) and writes 50 into them; the versus
never started. cs150e showed the game has ONE holder per game (the same object from the title on) with no character
key in it. The root survey (minigame_root_survey, the [dev] minigame_probe) stays."""
import pathlib
import re
import sys

M = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cd-coop-3446\src\mod")


def edit(rel, old, new, count=1):
    p = M / rel
    s = p.read_text(encoding="utf-8")
    n = s.count(old)
    if n != count:
        sys.exit("%s: expected %d of %r, found %d" % (rel, count, old[:60], n))
    p.write_text(s.replace(old, new), encoding="utf-8")


edit("config.cpp", '    c.dev_versus_own_holder = read_uint(ini_path, L"dev", L"versus_own_holder", 0) != 0;\n', "")
edit("config.h", "    bool dev_versus_own_holder = false;  // Co-op+ dev: versus on our own match's holder ([dev] versus_own_holder, B13)\n", "")
edit("mod.cpp", "        net::activity_set_versus_own_holder(cfg.dev_versus_own_holder);\n", "")
edit("net/coop_activity.h",
     "// [dev] versus_own_holder (B13, 2026-12-02, default 0 until cs150f passes): the versus reads and writes OUR match's\n"
     "// gauge when the minigame root reaches more than one holder (game::minigame_gauge_address_own: the host's has its own\n"
     "// character 0xA0100001 in it, the joined player's another character key and not the host's).\n"
     "void activity_set_versus_own_holder(bool on);\n", "")
edit("net/coop_activity.cpp",
     "std::atomic<bool> g_vs_own{false};        // [dev] versus_own_holder (coop_activity.h; B13)\n", "")
edit("net/coop_activity.cpp",
     "void activity_set_versus_own_holder(bool on) {\n"
     "    g_vs_own = on;\n"
     "    if (on)\n"
     "        log::info(\"Versus: [dev] versus_own_holder=1: the gauge of our own match when the minigame root reaches more \"\n"
     "                  \"than one holder (B13 test)\");\n"
     "}\n", "")
edit("net/coop_activity.cpp",
     "    uintptr_t ga = 0;\n"
     "    if (g_vs_own.load(std::memory_order_relaxed)) {\n"
     "        // B13 (cs150d): on the joined player's game the root's holder may be its copy of the HOST's match.\n"
     "        static std::string last_pick;\n"
     "        std::string pick;\n"
     "        ga = game::minigame_gauge_address_own(host ? 0xA0100001u : 0u, host ? 0u : 0xA0100001u, &pick);\n"
     "        if (pick != last_pick) {\n"
     "            log::info(\"Versus: the gauge of our match: {} (gauge at 0x{:X})\", pick, ga);\n"
     "            last_pick = pick;\n"
     "        }\n"
     "    } else {\n"
     "        ga = game::minigame_gauge_address();\n"
     "    }\n",
     "    // B13 (cs150e / cs150f, 2026-12-02): the game has ONE holder per game (the same object from the title on, no\n"
     "    // character key in it); a pick among other holder-like objects (the removed [dev] versus_own_holder) wrote into\n"
     "    // objects that only looked like one.\n"
     "    const uintptr_t ga = game::minigame_gauge_address();\n")
# ui_state.h: the declaration and its comment block
p = M / "game/ui_state.h"
s = p.read_text(encoding="utf-8")
s2 = re.sub(r"\n// Co-op\+ \(B13, 2026-12-02, \[dev\] versus_own_holder.*?std::string\* picked = nullptr\);\n", "\n", s,
            count=1, flags=re.S)
if s2 == s:
    sys.exit("ui_state.h: declaration not found")
p.write_text(s2, encoding="utf-8")
# ui_state.cpp: the second anonymous namespace (holder_key_list, writable_float) and minigame_gauge_address_own
p = M / "game/ui_state.cpp"
s = p.read_text(encoding="utf-8")
start = s.index("namespace {\n\n// The character keys (0xA01000xx) in a holder's first +0xD40 bytes (at most 4).")
end_marker = "    return chosen ? chosen + off::kMiniGameHolder_Gauge : fallback;\n}\n\n"
end = s.index(end_marker, start) + len(end_marker)
s = s[:start] + s[end:]
if "#include <optional>\n" in s and "std::optional" not in s.replace("#include <optional>", ""):
    s = s.replace("#include <optional>\n", "", 1)
p.write_text(s, encoding="utf-8")
print("versus_own_holder removed")
