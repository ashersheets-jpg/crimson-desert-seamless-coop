"""B10 (2026-12-02, the owner: shared quest credit ON by default): [coop] shared_quest_credit defaults to 1."""
import pathlib
L = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop\upstream\cd-coop-3446\src\mod")


def rep(path, old, new):
    s = path.read_text(encoding="utf-8")
    assert s.count(old) == 1, (path.name, old)
    path.write_text(s.replace(old, new), encoding="utf-8")


rep(L / "config.h", "    bool coop_shared_quest_credit = false;",
    "    bool coop_shared_quest_credit = true;  // 2026-12-02: on by default (the owner)")
rep(L / "config.cpp", 'c.coop_shared_quest_credit = read_uint(ini_path, L"coop", L"shared_quest_credit", 0) != 0;',
    'c.coop_shared_quest_credit = read_uint(ini_path, L"coop", L"shared_quest_credit", 1) != 0;  // on by default (12-02)')
rep(L / "net/coop_lobby.cpp", "std::atomic<bool> g_shared_quest_credit{false};",
    "std::atomic<bool> g_shared_quest_credit{true};  // 2026-12-02: on by default (the owner)")
print("ok")
