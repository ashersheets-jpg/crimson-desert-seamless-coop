# 60. Research index: every document and tool, by topic

Where each finding is written down. Addresses in these documents are offsets in the game exe for the build the
document names: they move with every game update, so always read the build number with an address. "Current" means
it describes the shared-world design on game 1.0.0.3850 or is independent of the build; "historical" means it
describes the first, two-worlds design or an old build and is kept for the method.

## 1. Start here

| Read | Why |
|---|---|
| `HANDOFF.md` section 1 and "Open problems" | what the project is and what is unsolved |
| `docs/LESSONS.md` (1,360 lines) | every mistake made and the rule drawn from it: testing, posting, harness traps, game facts learned the hard way |
| `native-base/README.md`, `native-base/docs/OPCION-D-EMULADOR.md` (ByJunter, Spanish) | the idea of the native server: the host's game accepts the friend as a second real player |
| `native-base/docs/research/troc-sintesis.md` (ByJunter, Spanish) | the game's internal client / server messages ("Troc") in one document |
| `docs/research/reverse-engineering-3576.md` | this project's reference for the game's internals (from the full decompilation of 3576): classes, stages, sequencers, how to find things |
| `docs/design/native-join-and-saves.md`, `docs/design/coop-worlds.md` | joining from the title screen; where co-op progress is saved |
| `docs/research/native-coopplus-layer.md`, `native-port-plan.md` | how the Co-op+ layer was moved onto the native base |
| `docs/research/port-3850.md`, then `port-3840.md` | a small port and a large one, step by step |
| `docs/tests/RELEASE-CHECKLIST.md` | what is tested before a build goes out, and what each test does not prove |
| `docs/research/two-pc-cecco-arctic-1125.md` | a full two-PC tester session read from both players' logs: the best picture of what real play looks like |
| `docs/research/taming-refusal-3732.md` | the longest single investigation (343 lines): a model of how a server-side refusal was traced |
| `ROADMAP.md`, `CHANGELOG.md` | each task's history; each posted build |

## 2. By topic

### The game's client / server messages
| Document | Build | What it establishes | State |
|---|---|---|---|
| `native-base/docs/research/troc-sintesis.md`, `troc-dispatch.md`, `troc-rtti.md`, `troc-bdo-y-runtime.md` (ByJunter) | 2976 | how messages are named, numbered, dispatched and found by RTTI | current in method; numbers are per build |
| `docs/research/troc-messages-3549.csv`, `troc-opcodes-3460.txt` | 3549, 3460 | name -> number tables | historical numbers (1,068 of 1,176 changed on 3840); the mod resolves names at start, and `tools/native-port/troc63.py` makes the table for any exe |
| `docs/research/game-features-troc.md` | 3479 | the message table grouped by game system: a map of what the game can do | current as a map |
| `docs/research/protocol-notes.md`, `docs/protocol.md` | 3479 | the layer's own wire protocol between the two games | partly historical (two-worlds); the layer section of the handoff says what is still used |
| `native-base/docs/research/opcion-d-login.md` (ByJunter) | 2976 | a client's login script, message by message | current in shape |

### Porting to a new game build
| Document | What it establishes |
|---|---|
| `docs/research/port-3460.md`, `port-3479.md`, `port-3527.md`, `port-3549.md` | the first ports of the layer (two-worlds mod): methods for heads, vtables, globals, message numbers |
| `docs/post-patch-playbook.md` | the playbook written after those ports |
| `docs/research/native-port-plan.md`, `native-port-3549.json` | bringing ByJunter's 2976 code to 3549 without a 2976 exe; every address with its evidence |
| `docs/research/port-3576.md`, `port-3663.md`, `port-3732.md` | the routine ports; 3663 introduced the scan / judge / apply tools |
| `docs/research/port-gaps-3732.md` | audit: constants left at older builds, what each silently disables |
| `docs/research/port-3840.md` | the large port: section names scrambled, 1,068 message numbers changed, structure fields moved, the TLS block grew, the hand part done by four helpers |
| `docs/research/port-3850.md` | the small port, and what carried over from 3840 |
| `tools/native-port/README.md`, `tools/port/` | the tools |

### The native shared world: join, saves, NPCs far from the host
| Document | What it establishes |
|---|---|
| `native-base/docs/OPCION-D-EMULADOR.md`, `research/opcion-d-*.md`, `research/segunda-sesion.md` (ByJunter) | the design and diary of "option D": a second user session on the host's server |
| `native-base/docs/research/pendientes/p8-*.md` (ByJunter, 79 files) | "P8", the guest's thin client: scenes, schedules, fast travel, mounts, pause, the guest's crashes and their root causes |
| `native-base/docs/research/s25/*.md` (ByJunter, 38 files + data) | sessions 25 to 46: invisible players, user 2's own stage manager ("option U"), NPC loops and containment (S33 / S35), families, travellers, carts, doors (`scene_level_share`), the host's scenes on the guest's client (S44 / S45), shopkeepers (S46) |
| `docs/design/native-join-and-saves.md`, `docs/design/coop-worlds.md` | this project's join flow and co-op saves |
| `docs/research/server-stall-diagnostics.md` | reading the host's "server stall" log lines |
| `docs/research/shop-twin-again.md`, `armwrest-twin.md` | "ShopTwin": a twin of the host's scene that the joined player's game runs for itself (shops, the arm-wrestling table) |
| `docs/research/b21-three-four-players.md` | what 3-4 players would take: the native base names ONE joined player in about 4,150 places |

### Story, quests, cutscenes
| Document | What it establishes |
|---|---|
| `docs/research/shared-cutscenes.md` | the ready check: a story trigger waits for both players, then each game plays the scene |
| `docs/progression-sync.md`, `docs/research/progression.md` | quest and progression sharing (first design; the owner's later choice is in the handoff's decisions table) |
| `native-base/docs/research/s25/politica-misiones.md`, `s44-escenas-del-anfitrion.md`, `s45-escenas-ajenas.md` (ByJunter) | quest policy for the guest; another player's scenes on the local client |
| `upstream/cd-coop-3446/docs/JEFES-POR-QUE-NAO-FECHA.md` (upstream, Portuguese) | why a boss mission did not complete for the guest in the two-worlds mod |

### Loot, items, knowledge, trading
| Document | What it establishes |
|---|---|
| `docs/research/lootr-across-sessions.md` | per-player world items kept across sessions |
| `docs/research/t26-death-penalty.md` | the optional silver penalty |
| `native-base/docs/research/pieza4-botin-reaccion.md`, `pendiente-recompensas-progreso.md` (ByJunter) | loot and rewards with attribution |

### Combat, bosses, revive, crime
| Document | What it establishes |
|---|---|
| `docs/research/boss-audit.md` | twelve boss mechanics that assume one player, revised for the shared world; none tested with two |
| `native-base/docs/research/combate-coop.md`, `pieza4-*.md`, `pendiente-jefes.md`, `pendiente-aggro-y-respuesta-golpes.md` (ByJunter) | the combat messages; damage on the host's server; aggro |
| `native-base/docs/research/s25/finisher-sigilo.md`, `gancho-cuerda.md` (ByJunter) | why the guest's finishers and the rope hook did not work |

### Mounts
| Document | What it establishes |
|---|---|
| `docs/research/taming-refusal-3732.md` | why the host's server refuses the last step of the joined player's taming; "BUG 2" (talks during a host talk) |
| `native-base/docs/research/caballo-coop.md`, `pendientes/p8-impl-monturas.md`, `s25/montura-regresion.md`, `s40-carros.md`, `INFORME-CABALLO-CRASH.md` (ByJunter) | calling, mounting, riding; carts; the horse-copy crash |

### Minigames and challenges
| Document | What it establishes |
|---|---|
| `docs/research/armwrest-twin.md` | the joined player's own arm wrestling at the inn table |
| `docs/research/b13-pvp-armwrestling.md`, `b13-other-minigames.md` | arm wrestling against each other (built); the other contests (designs only) |

### World state: doors, objects, weather, time
| Document | What it establishes |
|---|---|
| `docs/research/t23-doors.md` | doors in the shared world |
| `docs/research/tree-chop-mining-controls.md` | how tree felling and mining are played (web research, for test scripts) |
| `docs/world-state-rules.md` | what a session changes in each world (two-worlds design) |
| `native-base/docs/research/hora-del-dia.md`, `s25/hora-clima-verificacion.md`, `s25/gimmicks-dueno.md`, `s43-puertas-y-r42.md`, `interacciones-mundo.md` (ByJunter) | time and weather; who controls gimmicks; doors; world interactions |

### Saves
| Document | What it establishes |
|---|---|
| `docs/research/save-format.md` | the save container, for TEST saves only |
| `native-base/docs/research/vision-a3-guardado-mundo.md`, `s25/s35-fase-e-guardado.md` (ByJunter) | saving the world and its players on the host |

### Networking, voice, latency
| Document | What it establishes |
|---|---|
| `docs/direct-play.md` | joining without Steam (Radmin VPN / LAN) |
| `docs/research/latency.md` | drawing the other player ~25 ms after the network |
| `docs/research/t47-voice-chat.md` | the voice chat plan (it was then built; see ROADMAP T47) |
| `native-base/docs/research/steam-transporte.md` (ByJunter) | Steam transport: research and design |
| `docs/research/online-integrity.md` | anti-cheat and terms: the game has none; the launch guard |

### Testing and playtests
| Document | What it establishes |
|---|---|
| `docs/tests/RELEASE-CHECKLIST.md` | the checklist (current) |
| `docs/research/two-pc-cecco-arctic-1125.md`, `docs/tests/playtest-2026-11-05.md` | two-PC sessions read from the logs |
| `docs/tests/M0.md`, `M1.md`, `M2-M3.md`, `PLAYTEST-1.md`, `docs/test-checklist-2026-11-09.md`, `docs/tests/stress-report.md` | early test plans and the network stress report (historical) |
| `native-base/docs/PRUEBA-DOS-PC.md`, `research/dos-instancias.md` (ByJunter) | two PCs; two copies of the game on one PC |

### Release material and design decisions
| Document | What it is |
|---|---|
| `kit/coopplus/README-shared-world.txt` | the player's manual |
| `docs/release/nexus-page.md`, `FEATURES.md`, `discord-*.txt`, `shared-world-playtest/download-*.txt` | the Nexus page draft, the feature list, every Discord post |
| `docs/compatibility.md`, `docs/mod-permissions.md`, `docs/comfort-pack.md` | other mods; permissions; the planned Comfort Pack (never built into the shared world) |
| `docs/error-messages.md` | what players see when something fails |
| `NOTES/DECISIONS.md`, `NOTES/STATE.md`, `NOTES/LOG.md`, `BLOCKED.md`, `FINAL-REPORT.md`, `docs/architecture.md`, `docs/integration-plan.md`, `docs/COOP-FEATURES.md`, `docs/research/game-features-web.md` | the first week's notes and plans (historical) |

## 3. ByJunter's research library (`native-base/docs/`, about 800 files, Spanish)

All of this is ByJunter's work and the foundation of the shared world. Written for game build 2976: the reasoning
holds, the addresses and message numbers do not.

- `docs/` (7): `OPCION-D-EMULADOR.md` (the design), `ROADMAP.md`, `PLAN-PENDIENTES.md`, `PRUEBAS-COOP.md`,
  `PRUEBA-DOS-PC.md`, `INFORME-CABALLO-CRASH.md`, `ANALISIS-CrimsonDesertCoop.md` (another mod, analysed).
- `docs/research/` (70): the Troc message layer; option D stage by stage (`opcion-d-*.md`); combat (`pieza4-*`,
  `combate-coop`); enemies and their copies; the horse; time of day; the minimap; Steam transport; the "vision"
  series (`vision-a0` to `a7`: a persistent world for up to eight players).
- `docs/research/pendientes/` (79 + scripts): the P8 work, one document per system of the guest's client.
- `docs/research/s25/` (38 + data folders): the session diaries S25 to S46 with their captures and probes.
- `docs/research/ini/` (131): the ini files of each test session: which switches produced which result.
- `docs/research/ghidra/` (scripts and `data/known_names_repo.csv`): his Ghidra scripts and name list for 2976.
- `docs/research/data/` (29), `noche/`, `opcion-d-notas/`: captures and notes.

## 4. The upstream authors' documents (`upstream/cd-coop-3446/docs/`, Spanish and Portuguese)

The two-worlds mod's own documentation (ByJunter's, with nouzert1's reports from the 3446 port): `ROADMAP.md`,
`PRUEBAS-COOP.md`, the hang and crash reports (`DIAGNOSTICO-HANG.md`, `INFORME-CABALLO-CRASH.md`),
`JEFES-POR-QUE-NAO-FECHA.md`, `RELEVO-INIMIGOS-NUNCA-LIGOU.md`, and `research/` (66 files: enemy copies, loot for
the guest, the rope tree, the minimap, death, lag). Historical for the shared world; useful for anyone who wants
the lighter "each in their own world" design.

## 5. Tools

| Folder | What is in it |
|---|---|
| `tools/package-coopplus.ps1`, `tools/package-native.ps1` | make the player zips (normal, shared-world, mod-manager, symbols) |
| `tools/prepost.sh` | the release checklist: every step and its checks |
| `tools/harness/` | the two-copy test harness (launcher, key and pad input by process id, helpers, example tests) |
| `tools/triage-report.py`, `tools/known-warnings.txt`, `tools/wrn-kinds.sh` | read a tester's report zip; the warning kinds a healthy run prints |
| `tools/symaddr.py` | name an address inside our own DLLs from their .pdb |
| `tools/test-install-fake.ps1`, `test-install-upgrade.ps1`, `test-diagnose-redact.ps1` | installer and report-tool tests on a fake game folder |
| `tools/native-port/` | the port tools: `make_port<NN>.py`, `p<NN>.py` (scan / judge / apply / heads / inline), `fmap`, `troc63.py`, `structdiff`, `thunk73.py`, `pins`, `stubbytes`, `body73.py`, `tests<NN>.py`, `layer_table<NN>.py`, `kit<NN>.py`; README inside |
| `tools/port/` | the older layer port tools (`check_opcodes.py`, `pkbin.py`, `post_patch_check.ps1`) |
| `tools/ghidra/` | the scripts for a full decompilation (sliced analysis, RTTI fix, exports); README inside |
| `tools/gen/` | generated name tables (animals, events, missions) and `progress_chart.py` |
| `tools/save/`, `tools/lag/`, `tools/audio/` | test-save helpers; lag and UI test scripts; audio measurement |
| `tools/sync-native-base.sh`, `tools/sync_upstream.sh` | copy the native working tree into `native-base/`; refresh upstream |
| `upstream/cd-coop-3446/scripts/` | `build.ps1`, `verify-port.ps1` (offline check of recorded code heads against an exe), `e2e-loopback.ps1` |
| `native-base/scripts/` | `build.ps1` (build + unit tests), `launch-2inst.ps1` (two copies on one PC, ByJunter's) |

## 6. Reference data

| File | What it holds |
|---|---|
| `docs/research/troc-messages-3549.csv` | every message of build 3549: name, number, direction |
| `docs/research/troc-opcodes-3460.txt` | the same for 3460 |
| `docs/research/native-port-3549.json` | every address of the first native port with the evidence for it |
| `native-base/docs/research/ghidra/scripts/data/known_names_repo.csv` | ByJunter's function-name list for 2976 |
| `native-base/tests/fixture_2976.h`, `tests/opmap_2976.h` | the unit tests' fixtures and the message-number map between 2976 and the current build |
| `upstream/cd-coop-3446/src/mod/game/offsets_<build>.h` | the layer's addresses, one file per game build (kept for every build ported) |

## 7. Not in the repository

The full decompilation of the game (Ghidra, build 3576) and the developer's topic notes written from it are private
and are not published: they are derived from the game's code. `tools/ghidra/` has the scripts to make your own
(Ghidra 12.2, JDK 25, 24 GB heap; analyse in 4 MB slices so the change set fits in memory; rename the exe's data
sections with `RttiFix.java` so the RTTI analyzer finds the classes; export an index of functions, calls, strings
and classes, then every function as C in shards). The findings that matter were carried into the public documents
above and into the comments of the code that uses them.
