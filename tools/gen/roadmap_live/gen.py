# Writes the roadmap page's documents as JSON files next to this script (one file per document).
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
os.makedirs(OUT, exist_ok=True)
NOW = sys.argv[1]  # ISO time, UTC

F, I, M, C, R, L = "Foundation", "Items", "Minigames and challenges", "Combat and safety", "Release", "After two-player"
# (id, group, task, pct, lo, hi, state, note) -- lo/hi are running hours left
TASKS = [
 ("a01-port3840", F, "Port to game update 1.0.0.3840", 90, 10, 20, "active", "Ported 26 Nov. Checklist: 15 steps pass, 6 fail, 10 not run yet. The friend's game crashes in 2 steps."),
 ("a02-world", F, "Shared world (join from the title, co-op saves)", 95, 4, 8, "", "Testers play it over Steam on two PCs."),
 ("a03-npcs", F, "Same NPCs and townsfolk for both", 88, 6, 12, "", "Bosses and more towns still to check."),
 ("a04-talk", F, "The friend talks to NPCs on its own progress", 75, 8, 16, "", "Greetings and talks fixed; story talks not checked yet."),
 ("a05-shops", F, "Merchants for the friend (buy / sell)", 90, 2, 4, "", "The friend's shop passes on game 1.0.0.3840."),
 ("a06-events", F, "World events and sieges", 40, 12, 24, "", "Camp reinforcement events work with both fighting. Sieges not tried."),
 ("a07-map", F, "Shared map", 70, 4, 10, "", "Map fog sharing works; shared knowledge is built but not seen yet."),
 ("a08-mounts", F, "Other mounts and vehicles", 55, 8, 16, "", "The wyvern works both ways; taming fix written; wagons not tried."),
 ("a09-mountfight", F, "Mounted combat damage", 100, 0, 0, "done", "The friend's blows from the saddle hurt and kill."),
 ("a10-boss", F, "Boss mechanics for two", 25, 20, 40, "", "New (Brycecco's video, confirmed 30 Nov): the host takes no damage in boss fights."),
 ("a11-cutscenes", F, "Shared cutscenes", 70, 8, 16, "", "Both games play a story scene after a ready check. Off by default: story NPCs show twice."),
 ("a12-travel", F, "Getting to your friend (travel, summon)", 85, 2, 6, "", "Lands beside the friend on flat ground, slopes and camps. Deep water not tried."),
 ("a13-quests", F, "Quests (own progress, optional shared credit)", 78, 6, 12, "", "Own progress works. Shared credit works but is off by default."),
 ("b01-gifting", I, "Item gifting and trading", 90, 2, 4, "", "Give and trade work and are on. No two-PC report yet."),
 ("b02-stash", I, "Shared stash", 50, 6, 12, "", "Built on the host's warehouse; untested until a save unlocks it."),
 ("b03-loot", I, "Loot for each player (Lootr)", 88, 2, 6, "", "Plants, gear, chests and bodies are per player. The chest step has 2 small failures on 3840."),
 ("c01-pvp", M, "Real PvP minigames", 10, 20, 44, "you", "Waits on your call: where the two players sit for arm wrestling."),
 ("c02-arm", M, "Arm-wrestling table", 95, 4, 8, "", "Each player plays their own match. Edward's solo bug is open; the friend's match crashes on 3840."),
 ("c03-duel", M, "Duel extras and scoreboard", 75, 4, 6, "", "Wagers, duel ground, rematch, scoreboard, titles. Spectators need 3 players."),
 ("c04-emotes", M, "Emotes and group photo mode", 50, 2, 6, "you", "Photo mode shows both players. The game has no emotes: your call."),
 ("c05-menu", M, "Player interaction menu", 92, 2, 2, "", "Hold interact on the other player; keyboard and controller."),
 ("d01-fight", C, "Fighting together", 92, 4, 8, "", "Enemies fight the friend too, also far from the host."),
 ("d02-revive", C, "Teammate revive", 95, 2, 6, "", "Both revives passed on 3732; the friend's revive step crashes on 3840 (same crash)."),
 ("d03-feedback", C, "Combat feedback for both", 55, 10, 18, "", "The friend sees moving enemies 0.3 s behind (was 1.1 s)."),
 ("d04-grief", C, "Anti-grief protections", 82, 2, 6, "", "People the host talked to are protected. Needs a hands-on check."),
 ("d05-audio", C, "Partner audio", 60, 6, 10, "", "The friend's swings and footsteps are heard. Voices likely."),
 ("e01-release", R, "Release (package, installer, save protection)", 88, 8, 16, "", "Posted builds pass the full checklist first. Next post: the first build for 1.0.0.3840."),
 ("f01-players34", L, "3-4 player co-op", 0, 160, 320, "later", "Only after two-player play is stable."),
]
LOG = [
 ("2026-11-25T10:51:00Z", "Posted playtest build 614591d0 (game 1.0.0.3732)."),
 ("2026-11-27T01:07:00Z", "Port to game 1.0.0.3840: the friend's shop passes after the NPC observer fix."),
 ("2026-11-27T03:06:00Z", "Checklist pass on 1.0.0.3840: 15 steps pass, 6 fail (a crash on the friend's game in the revive and arm-wrestling steps; small failures in chest, stall, leave, door), 10 not run yet."),
 (NOW, "Back after the break. Discord read; Brycecco's boss video confirms the host takes no damage in boss fights (added to Boss mechanics). New estimate: 164–336 h for the two-player update (14 Nov: 188–350 h for the same tasks); two game updates and new tester findings took part of the gains."),
]
STATUS = {
 "updated_at": NOW,
 "now": "Answering the testers on Discord, then the crash on the friend's game on 1.0.0.3840 (revive and arm-wrestling steps).",
 "next": "Fix the 3840 failures, run the full checklist, post the first 3840 build. Then the host taking no damage in boss fights.",
 "build": "0.1.0-alpha+614591d0 (25 Nov, game 1.0.0.3732)",
 "paused": False,
}


def dump(name, obj):
    with open(os.path.join(OUT, name), "w", encoding="utf-8") as f:
        json.dump(obj, f, ensure_ascii=False)


for n, (tid, g, task, pct, lo, hi, state, note) in enumerate(TASKS):
    dump(f"task-{tid}.json", {"order": n + 1, "group": g, "task": task, "pct": pct, "lo": lo, "hi": hi, "state": state, "note": note})
for at, text in LOG:
    dump("log-" + at.replace(":", "").replace("-", "")[:13] + ".json", {"at": at, "text": text})
dump("status.json", STATUS)
with open(os.path.join(HERE, "index.html"), encoding="utf-8") as f:
    dump("index.json", {"text": f.read()})
dump("meta.json", {"title": "Co-op+ Roadmap"})
dump("ds-tasks.json", {"title": "Roadmap tasks (estimates)", "description": "Each roadmap task with its progress and running hours left, as Claude estimates them.", "source": {"kind": "store", "path": "data/roadmap/tasks"}})
dump("ds-status.json", {"title": "Current work", "description": "What Claude is working on and when the estimate was last set.", "source": {"kind": "store", "path": "data/status"}})
dump("ds-log.json", {"title": "Latest updates", "description": "Short notes Claude adds as work lands.", "source": {"kind": "store", "path": "data/roadmap/log"}})
two = [t for t in TASKS if t[6] != "later"]
print("two-player", sum(t[4] for t in two), sum(t[5] for t in two), "later", sum(t[4] for t in TASKS if t[6] == "later"), sum(t[5] for t in TASKS if t[6] == "later"))
print("\n".join(sorted(os.listdir(OUT))))
