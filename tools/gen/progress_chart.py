# The progress-by-task chart (regenerate when a release is ready or the owner asks; edit the rows, run from the repo
# root). Each row: (task, percent now, percent on the owner's previous chart, note). The bar's lighter part and the
# "+N" are what was gained since that chart.
import matplotlib; matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch

SINCE = "24 Nov"
OUT = "docs/drafts/progress-2026-12-11.png"
TITLE_DATE = "11 Dec 2026, final"
G = [
("FOUNDATION", [
 ("Shared world (join from title, co-op saves)", 96, 95, "Final build passes the 32-step checklist. Four game updates ported. 50-minute sessions: saves safe."),
 ("Same NPCs and townsfolk for both players", 90, 88, "Same townsfolk by key in two towns; hidden scene NPCs fixed (seen on two PCs). Bosses unchecked."),
 ("Guest talks to NPCs on its own progress", 80, 75, "Greetings, talks and the friend's own shop work. Story talks beyond the prologue unchecked."),
 ("Merchants for the guest (buy / sell)", 90, 90, "The friend's shop, alone and beside the host, passes every checklist. Buying last re-checked before game 3732."),
 ("World events and sieges", 42, 40, "A camp's reinforcement event runs for both in every checklist. Sieges never tried."),
 ("Shared map", 70, 70, "Map fog sharing seen working (17 Nov). Shared knowledge is built; no real learn seen yet."),
 ("Other mounts and vehicles", 70, 55, "Own horse each: testers call riding 'a solid 95 %'. Wyvern both ways. Taming's last step and wagons open."),
 ("Mounted combat damage", 100, 100, "Done: the friend's blows from the saddle hurt and kill in every checklist."),
 ("Boss mechanics for two", 25, 25, "A tester's boss was invisible to the friend: likely fixed (seen for other NPCs), not seen at a boss yet."),
 ("Shared cutscenes", 80, 70, "On by default: the first scene of a story step waits for both; doubled story people hidden. Later scenes open."),
 ("Getting to your friend (travel, call them to you)", 87, 85, "Go to / bring my friend land on the friend's path; a stall wait and a fall guard. Cliffs and water untried."),
 ("Quests (your own progress, optional shared credit)", 85, 78, "Own progress each; shared credit is on and worked on every prologue step for testers on two PCs."),
]),
("ITEMS", [
 ("Item gifting and trading", 90, 90, "Give and trade (each offers a stack, both accept) work and are on. No two-PC report yet."),
 ("Shared stash", 50, 50, "In the builds, on the host's warehouse. Not tested yet with an unlocked warehouse."),
 ("Loot for each player (Lootr)", 92, 88, "Chests, bodies and gathered items per player in every checklist; a chest share is kept across sessions."),
]),
("MINIGAMES AND CHALLENGES", [
 ("Real PvP minigames", 60, 10, "Arm wrestling against each other at one table works (one PC). RPS, race, hide and seek, hunt contest work."),
 ("Arm-wrestling table", 97, 95, "Each player's own match against the table's NPC passes every checklist."),
 ("Duel extras and scoreboard", 75, 75, "Wagers, the duel ground (leaving it loses the round), rematch, scoreboard, titles. Spectators need 3 players."),
 ("Emotes and group photo mode", 90, 50, "Decided: no emotes. Photo mode shows both players and no Co-op+ UI."),
 ("Player interaction menu (hold interact on a player)", 92, 92, "Works on keyboard and controller on the new game version. Give and trade are in it."),
]),
("COMBAT AND SAFETY", [
 ("Fighting together (the guest's hits, no false crimes)", 92, 92, "Enemies now fight the friend too, not only the host. Works far from the host. The Axiom grab: not reproduced."),
 ("Teammate revive rework", 96, 95, "Both players' revives pass every checklist. A revive in a boss fight was never tried."),
 ("Combat feedback for both", 55, 55, "Moving enemies on the friend's screen are now 0.3 s behind (was 1.1 s): fewer hits that look like misses."),
 ("Anti-grief protections", 82, 82, "Only people the host has talked to are protected, in every build. Needs a hands-on check."),
 ("Partner audio", 65, 60, "Swings and footsteps are heard. Voice chat over Steam is written, off by default; no two-PC answer."),
]),
("LAST", [
 ("3-4 player co-op", 0, 0, "Only after two-player play is stable."),
 ("Release (package, installer, save protection)", 95, 88, "Final build on GitHub with the source, the test tools and HANDOFF.md. Not ported to game 2.07.00."),
]),
]
SUB1 = (f"{TITLE_DATE}.  Percentages are the developer's estimates, not measurements.  Final build: "
        "0.1.0-alpha+bb7b02f9 for game 1.0.0.3850. Development has ended.")
SUB2 = ("Since 24 Nov: two more game updates ported (1.0.0.3840, 1.0.0.3850), the checklist grown from 28 to 32 "
        "steps, story scenes and quest credit on by default, the handoff document written.")
FOOT1 = ("Open at the end: the port to game 2.07.00, fishing and drill mining for the friend, bosses for two, "
         "the cause of a rare allocator crash (caught, not found). See HANDOFF.md.")
FOOT2 = "Dropped by request: joining mid-fight or mid-game (joining is from the title screen)."

BG = "#1e1f24"; TRACK = "#2e3038"; BAR = "#5b9bd5"; GAIN = "#a9d1f7"; INK = "#f2f2f2"; MUT = "#a6a8ad"
W = 23.4
X_LABEL, X_BAR, BAR_W, X_PCT, X_GAIN, X_NOTE = 0.39, 6.5, 3.9, 10.56, 11.36, 12.05
rows = sum(len(g[1]) for g in G); ROW = 0.554; GH = 0.554
H = 2.75 + rows * ROW + len(G) * GH + 1.25
fig = plt.figure(figsize=(W, H), dpi=100, facecolor=BG)
ax = fig.add_axes([0, 0, 1, 1]); ax.set_xlim(0, W); ax.set_ylim(H, 0); ax.axis('off')


def bar(x0, w, color):
    ax.add_patch(FancyBboxPatch((x0, y - 0.1), w, 0.2, boxstyle="round,pad=0,rounding_size=0.04", fc=color, ec='none'))


ax.text(0.26, 0.52, "Co-op+ big update: progress by task", color=INK, fontsize=26, fontweight='bold', va='center')
ax.text(0.26, 1.08, SUB1, color=MUT, fontsize=14, va='center')
ax.text(0.26, 1.5, SUB2, color=MUT, fontsize=14, va='center')
# Legend: the two parts of a bar.
y = 1.98
bar(0.30, 0.42, BAR)
ax.text(0.82, y, f"done by {SINCE}", color=MUT, fontsize=13, va='center')
bar(2.55, 0.42, GAIN)
ax.text(3.07, y, f"gained since {SINCE} (also the +N after each percentage)", color=MUT, fontsize=13, va='center')
y = 2.75
for name, items in G:
    ax.text(0.26, y, name, color=MUT, fontsize=12.5, fontweight='bold', va='center'); y += GH * 0.95
    for label, pct, was, note in items:
        ax.text(X_LABEL, y, label, color=INK, fontsize=15, va='center')
        bar(X_BAR, BAR_W, TRACK)
        old = min(was, pct)
        if old > 0:
            bar(X_BAR, BAR_W * old / 100, BAR)
        if pct > old:
            gap = 0.03 if old > 0 else 0.0  # a thin surface gap between the two parts
            bar(X_BAR + BAR_W * old / 100 + gap, BAR_W * (pct - old) / 100 - gap, GAIN)
        ax.text(X_PCT, y, f"{pct}%", color=INK, fontsize=15, fontweight='bold', va='center')
        if pct > was:
            ax.text(X_GAIN, y, f"+{pct - was}", color=MUT, fontsize=13, va='center')
        ax.text(X_NOTE, y, note, color=MUT, fontsize=13.5, va='center')
        y += ROW
    y += GH * 0.05
ax.text(0.26, y + 0.1, FOOT1, color=MUT, fontsize=12, va='center')
ax.text(0.26, y + 0.5, FOOT2, color=MUT, fontsize=12, va='center')
fig.savefig(OUT, facecolor=BG)
print("wrote", OUT, f"{W:.1f} x {H:.1f} in")
