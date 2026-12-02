# Tree chopping and mining: how the game does it (web research, 2026-12-02)

For the GimmickHandoff tests (fishing, mining, the tree duplicate). Gathered by a research agent from public guides; several
sites (Game8, Fextralife) refuse automated reads, so some facts come from search snippets only. Check each one in game
before a test script leans on it.

## Equipping a tool
- The gear quickslot. PC key: sources disagree, F2 (gametyrant, nerdschalk) or hold T (magicgameworld, Game8 snippet).
  Pad: hold D-pad Left.
- Patch 1.08.00 (22 May 2026) added a Tool slot under the secondary weapon slot (logging axe, pickaxe, drill, chainsaw;
  no fishing rod named) (rpgsite 20429).
- Picking the equipped item again puts it away (patch 1.00.03).

## Felling a tree
- Tool: Logging Axe (Hernand Provisioner; or Turnali at the smithy gives one).
- "Almost any tree": a blue focus ring on a cuttable spot, red when not.
- Controls: hold Ctrl / LB to aim, then left mouse / RB, several strikes (PC Gamer, nerdschalk). PowerPyx: LB+RB.
  Game8: weak attack swings across, strong attack (right mouse / RT) swings down.
- Patch 1.00.03: trees fall to plain swings without aiming, with fewer hits. The aim hold may not be needed on 3850.
- The trunk falls; hit it again to cut it into sections, then chop each into Timber and Fine Timber.
- Where: the forest on the island between the rivers, east of Hernand.

## Mining ore
- Tool: Pickaxe (Rhett's request gives one; Hernand Provisioner, 31 copper). Force Palm also mines (costs Spirit).
- Controls: hold Ctrl / LB to aim; when the circle turns blue, left mouse / RB. A few strikes.
- Each vein drops two ores, picked up by hand; they can roll downhill.
- Where: the cliffs of Howling Hill south of Hernand City, the foot of Anvil Hill, the river cliffs around Hernand.

## Not found
- The pickup key on pad (one snippet: hold Square on PS5 while walking).
- Keyboard keys for the across vs down swing.
- Which game build is patch 1.00.03 or 1.08.00.

## For our test kit
- Pad: aim = LB (0x0100), strike = RB (0x0200). A dev-script line "pad 0300 1500" holds both (aim + strike) like PowerPyx.
- The test saves have no axe or pickaxe unless the save was made after Rhett's request or a Provisioner visit; check
  the inventory in the first shot before the swing steps.
- FOUND (12:1x): no cheat needed. The tool keys (build/port3479/items_3549.tsv; item keys are data keys, Lootr's
  matched across builds): Equip_Felling_Axe 950002 (0xE7EF2), _I 1000155, _II 1000737; Equip_Pickaxe 950004
  (0xE7EF4); Mining_Drill 1001294 (0xF474E); FishingRod 11001 (0x2AF9). Lootr's own give already adds any item to a
  player on the host's server: a 3111 (MoveItemInventoryToOtherInventoryReq, 2238 on 3850) whose entry is 0xC0DE0005
  and whose giver = receiver = the sender's own character (trade_probe.cpp worker_detour -> lootr_add). The dev
  script sends it: `trade3111 E7EF2 1 A0100001 0 3235774469` (the host; A0100066 for the joined player). Next: the
  wheel / Tool slot steps from cs153a's shots (the rod), then cs155 = the host gets the axe, walks to a tree, aims LB
  and strikes RB, gimmick_event_dedup=probe + docked_gimmicks=probe on both (the duplicated-tree lead).
- (Before that find) Giving the host a tool without a story moment (the B04 way): the game's own cheat requests are still in 3850's
  table, same ids as 3840 (build/port3850/troc_3840_3850.csv): CreateItemFromTrItemValueCheatReq 3028,
  SpawnItemToGroundByCheatReq 2968, DeleteItemCheatReq 2600 (KillCheatReq 2303 already works for a normal client,
  lootr_kill_hits). Their wire layouts are not read yet (2976 handlers 0x2A02EB0 / 0x2A03090; read the 3850 handler's
  field reads as notes_spawn_cheat.md did for 2185). Next with Bash free: find the 3850 handler through the message's
  vtable, read the layout, then a [dev] item_cheat step (item key + count) and a Hernand-forest tree test.
