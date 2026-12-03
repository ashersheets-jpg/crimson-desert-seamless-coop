# B13: the game's other contests as player-vs-player (2026-12-02, design note before the owner's call)

B13's line names "shot contests, boxing, spear duel, cards" after arm wrestling. Arm wrestling's pattern (decided
2026-12-01): each player plays the game's own match on its own game, the two matches are tied by the layer (one shared
bar), the result shows on both screens. This note says what each other contest would take with the same pattern, so the
owner's answer can turn into work at once. Names and stages: coop_activity.cpp activity_minigame_name; places and rules:
game-features-web.md (Fextralife, community-sourced).

| Contest (stage) | Where | The game's rule | Versus with the arm-wrestling pattern | New work |
|---|---|---|---|---|
| Shot Contest: Bow (16000200 / 1000804) | Lioncrest Manor, Hernand | first to 10 targets | each shoots its own contest at the same time; the first to 10 wins on both screens, the other's match is ended as a loss | read each game's hit count, end a match from outside; is the contest one scene per player (twin needed for the joined player, as the table's)? |
| Shot Contest: Gun (1016639) | City of Hernand | first to 10 random targets | as the bow | as the bow, plus whatever unlocks firearms in the story |
| Unarmed Duel: Boxing (1000750 / 1012872) | Goldenfist Arena | bare hands, deplete HP | NOT the NPC match: our own duel (B15) with a "bare hands only" rule (other blows = disqualified) | the duel's hit filter by weapon; the arena as the duel ground |
| Weapon Duel: Spear (1000302) | City of Hernand | spear only | our duel with a "spear only" rule | as boxing, plus checking the spear is the weapon in hand |
| Wrestling Match (1018347) | Kharonso | grappling only | our duel with "grapples only" | the grapple moves' ids |
| Duo / Five-Card (1000219 / 1001524) | Hernand inn 2nd floor | cards against 1-3 NPCs at one table | both at one table as two of its seats | the table's deal and bets on two games: the hardest; a research pass first |
| Horse race (1001120 ...) | various | ride the course | our race-to-a-waypoint challenge exists (kRaceStage) | the game's own course as the waypoints |

The game's own record of these (cs156d, 2026-12-03, the user copy): Journal > Challenges > Minigame lists Shooting
(0 / 2), Test of Strength (0 / 4) and Duel (0 / 5), each a group of challenges with rewards. Whether a versus match
counts toward them is not known (in the arm-wrestling pattern each player's game still plays its own match).

Already player-vs-player through the friend menu (hold R on the friend): duel (with wagers, rounds, the duel ground),
rock-paper-scissors, race to a waypoint, hunting contest, fishing contest, hide and seek, and arm wrestling (B13, in
test: cs150c / cs150d).

## Recommendation
After arm wrestling passes: the bow shot contest first (the same "two matches, one result" shape as arm wrestling, and
a race needs no shared bar, only "who reached 10 first"), then boxing / spear / wrestling as rule variants of our own
duel (small: a weapon filter on the duel's hits), cards last (or after the release).

## Open for the owner
Which of these to make PvP before the release (all, the shot contests only, or none beyond arm wrestling), and whether
boxing / spear may be our duel with a rule rather than the game's own arena match.
