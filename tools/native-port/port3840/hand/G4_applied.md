# G4 applied: the Co-op+ layer (upstream/cd-coop-3446/src) + the test kit's walkto.py

These edits apply build/port3840/hand/G4.md and the coordinator's decisions in APPLY.md. They were made with the Edit
tool only: no git, no build. The working copies are CRLF (core.autocrlf=true), and every edited file is still CRLF on
every line. Line numbers below are AFTER the edits.

The addresses (RVAs) that changed are listed in build/port3840/hand/G4_pairs.txt (15 pairs). Two auto-map pairs from
the earlier commit are wrong and must not be used to map tests' copies, because neither number is an address:
- 0xCB0A77 -> 0xD05A57
- 0x4A00000 -> 0x4B6EE80

## mod/game/offsets_3840.h
- :51 removed `using build_3549::kItemInfo_Key;` (the value moved; it is now defined at :204)
- :172 kPhotoModeId 0xD05A57 -> 0xCB0A77 (reverts the auto rewrite; this is game data, not an address)
- :197-200 comment: the 3840 item-table layout (the history is kept)
- :201 kItemInfoTable_Count 0x28 -> 0x20
- :202 kItemInfoTable_Records 0x20 -> 0x18
- :203 kItemInfoTable_Stride 24 -> 0x30, kItemInfoTable_RecordAt 8 -> 0x20
- :204 new `inline constexpr uint32_t kItemInfo_Key = 0x00;` (3732: 0x08 through build_3549)
- :206 kItemInfoTableSlot 0x724C510 -> 0x73F21D8 (comment keeps "3732:0x724C510")
- :207 kItemInfoTableLoad 0x3DB328 -> 0x3E5017 (comment keeps "3732:0x3DB328")
- :209 kTrocInstancesEnd 0x6F4E7B8 -> 0x70F2F38

## mod/net/coop_give.cpp
- :67 new comment (the 3840 wrapper and where the key is)
- :68 info_row(base + 0x57B750, ...) -> info_row(base + 0x5AA2D0, ...)
- :69 `*reinterpret_cast<uint16_t*>(row + 8)` -> `*reinterpret_cast<uint16_t*>(row)` (the inventory key +8 -> +0)
- :401-402 new comment (the prologue changes)
- :403-404 kBagHead {48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55} -> {48 89 5C 24 10 55 56 57 41 54 41 55 41 56 41 57}
- :407-408 kClientHead {48 8B C4 48 89 58 10 66 44 89 48 20 4C 89 40 18} -> {48 8B C4 48 89 58 10 4C 89 40 18 48 89 48 08 55}

## mod/net/coop_stash.cpp
- :66 `*mgr + 0x8A` -> `*mgr + 0x82` (the WareHouse index; comment "3840: +0x82 (3663 / 3732 +0x8A, 3576 +0xB2)")
- :72 new comment
- :73 info_row(base + 0x57B750, ...) -> info_row(base + 0x5AA2D0, ...)
- :74 `row + 8` -> `row` (the inventory key +8 -> +0)
- :450-451 comment: the item getter is exe+0x3E5010(&idx) on 3840 (3732 0x3DB320; the 3549 form is kept)
- :463 info_row(base + 0x3DB320, idx) -> info_row(base + 0x3E5010, idx) (comment "3732: 0x3DB320"; row + 0x90 and
  vtable slot 1 are unchanged)

## mod/game/main_menu.cpp
- :28 kListSelect 0xA5562A0 -> 0xA7A8350 (comment: 3840, with the 3732 / 3663 / 3576 history and the stub
  0x12841D0 / 0x1209C40)
- :132-136 comment: exe+0x96525F0 -> exe+0x96993B0 on 3840, and exe+0xF1B8F0 -> exe+0xFBDFF0 on 3840
- :137 kMenuUpdate 0xF568B0 -> 0xFBDFF0 (comment: slot 36 of 0x5C14E68, 3732 0xF568B0)
- :138 kReturnLevel 0x94CF960 -> 0x96993B0 (comment: 3840 with history; stub 0xA20930 / 0x9E49F0)
- :329 `base + 0x4B6EE80` -> `base + 0x4A00000` (reverts the auto rewrite of a code-range bound)

## mod/net/revive_prompt.cpp
- :732-735 comment: stub exe+0xBA3700 -> exe+0xC27160 (3840; 3732 0xBDBCD0, 3576 0xBA3700); the comment is re-wrapped
- :736 kGameOverStub 0xBDBCD0 -> 0xC27160
- :737 kGameOverStubBytes {E9 5B 67 DF 08} -> {E9 5B 5A F4 08}; the comment "build 1.0.0.3576" (stale) becomes
  "build 1.0.0.3840 (3732: E9 5B 67 DF 08)"

## mod/net/load_trace.cpp
- :44 kCcSlot18 0x971B80 -> 0x9AF030 (kCcSlot24 0x9AF230 as before; comment: 3840 vtable 0x5B54DA0, with the 3732 and
  3549 history)
- :59 kDriverStep 0x7AF0F9 -> 0x7E8809 (comment: 3840 with the 3732 and 3549 history)

## mod/net/puppet_visibility.cpp
- :165-166 new comment (the controller grew +0x50; the two game sites)
- :167 kPosBuffer 0x430 -> 0x480, kRotBuffer 0x4E8 -> 0x538 (kSampleSize / kSampleTs / kMaxSamples unchanged)

## mod/net/aggro_test.cpp (rows from hand/G4/rest.md; re-checked: RTTI vtable 0x5E8C518 slot 1 = 0x2618180 = E9 BB 03 A1 0A)
- :61-62 new comment
- :63 kCheckAIBattleType 0x2536D60 -> 0x2618180 (comment keeps "3732: 0x2536D60")
- :64 kCheckAIBattleTypeHead {E9 EB 1E 99 0A} -> {E9 BB 03 A1 0A}

## mod/net/quest_advance.cpp (rest.md; re-checked: the 16 head bytes at 0x2D37890 equal kAdvanceHead, and getter 0x536110 has the layout)
- :32 kAdvance 0x2C002C0 -> 0x2D37890 (kAdvanceHead unchanged)
- :44-45 new comment (the 3840 mission table, getter 0x536110)
- :47 kMissionCountOff 0x28 -> 0x20, kMissionEntriesOff 0x20 -> 0x18, kMissionEntrySize 0x18 -> 0x30,
  kMissionInfoOff 0x08 -> 0x20

## mod/net/quest_events.cpp
- :25 kAdvance 0x2C002C0 -> 0x2D37890

## tools/native-port/test/camwalk/walkto.py
- :12 the 3732 entry ends with `,` instead of `}`
- :14 new entry `0x6B07E5E9: (0x73FFE08, 0x730A338)}  # 3840 (= kStaticPlayerPos / kCameraSlot: 2 of 2 references each)`
- CAMERA_BLOCK 0x430 and CAM_FWD 0x90 are unchanged; live.py needed no change

## Left as they are, with the reason
- offsets_3840.h:65 / :151 kMoveController_Method 0xF0 / kMoveController_WallUp 0x178: coordinator's decision, for
  parity with 3732. Both were already wrong on 3732 (the game uses +0x13C / +0x168), so the wall-climb capture stays
  off exactly as on 3732. Turning it on is a separate tested change. The native offsets.h:194-195 and
  local_capture.cpp:343-345 hold the same pair (G3's files).
- offsets_3840.h:176-177 kClientFrameClockMs / Us (0x71661A1 / 0x71661A9): a dead path. The `if constexpr
  (kClientClockMs != 0)` branch returns first, and "flag + 0x34" never held a clock. Left as on 3732 (APPLY rule 3).
- The stat container (kStatus_StatContainer 0x18, kStatContainer_* 0x58 / 0x60, kStatEntry_* 0x90): medium, no edit
  (coordinator); the values are the same as 3732.
- kActionLayersAdvance 0x247C4E0 (offsets_3840.h:194): stays (coordinator). It has been on the wrong function since
  3446, so the 3840 site keeps 3732's behaviour.
- kMinimapIconDecide 0xA595AD + head (offsets_3840.h:195 / :218): stays as on 3732 (coordinator follow-up: it is a
  join point inside a function with a create_inline C detour).
- remote_puppet.cpp, every rope address (0x6D69190, 0x1946960, 0x5725E48, 0x1474D20, 0x5DD040, 0x4B4AE0, 0x5A4AA0,
  0x3510EE0, 0x27C6190, 0x5D62B9, 0x53EE90, 0x27C7390, the sites 0x8D2BA6 / 0x5FCBBA): 2976-era values whose hooks
  refuse (remote_puppet.md). Left.
- puppet_visibility kSampleSize 0xA0 / kSampleTs 0x98 / kMaxSamples 30: medium, unchanged values. The feature's
  first-use check turns it off if they moved.
- load_trace.cpp:92 `0x57A4070` (auto from the 3732 code size 0x5617000): a stack-scan bound inside the 3840 code
  section. It works as is.
- dev_memscan.cpp dumpitemmove (table+8 / +0x58, 0xA0 entries): [dev] log only, not in G4's table; left.
- Rows rated M-H or high whose value did not change need no edit: kPhotoModeIdA / B, kCameraBlock_View, the
  equip-slot fields, kMiniGame*, kMethod_Actor, the actor-manager table, the camera / CC / world fields.
- The old-build addresses in history comments (coop_stash.cpp:54/57 "+0xB2 / +0x240 / exe+0xEC03A0", main_menu's
  exe+0x712F00 / 0x6D9090 / 0xF1CB50, revive's exe+0x6E7640, load_trace's crash trail): these name things this group
  did not change, or are labelled history; left.
- Nothing in tests/ was touched, and no other group's file was edited.
