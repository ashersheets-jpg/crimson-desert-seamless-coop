# G3 applied (native tree, Edit tool only; no git, no build)

Paths: upstream/cdmp-native/src/mod/... Line numbers are the edited files'. Evidence: hand/G3.md. Addresses changed:
hand/G3_pairs.txt (31 pairs).

## NOT mine but needs doing (found while applying)

- **session2/ui_pause.cpp:199 `kFastTravelEntry = 0x74E830` is CALLED** (:221 `call_travel(g_base + kFastTravelEntry, ...)`,
  the guest's "go to my friend"). In 3840 0x74E830 is mid-function code (`cmp byte [rbp-0x78],1; jne; lock xadd
  [rbx+8],r15d`). It is the same function as fast_travel.cpp's kFastTravel: **0x787650** (H). Also the log text at :647.
  ui_pause.cpp is in no group's list.
- **session2/remote_interp_logic.h:40-41** (in my brief, not in APPLY.md's G3 list, so not edited): kPosBuffer
  0x430 -> **0x480**, kRotBuffer 0x4E8 -> **0x538** (H; UpdateInterpolation `lea rbx,[rcx+0x480]`, the rotation setter
  `mov byte [rbx+0x538],1`, count +0x548). Without them every remote_interp resolve() fails: safe, remote_interp off.
- **session2/weather_sync_logic.h:55** (not in any list): kSceneWeather 0xF70 -> **0xF48** (H; all 31 scene-getter
  readers). Without it weather_sync finds no X (vtable check): safe, feature off. Same raw +0xF70 in clock_push.cpp:377
  (clock_probe only).
- Tests that assert old G3 values (coordinator): tests/optd_docked_gimmicks_tests.cpp:461 (`+ 0x748` -> `+ 0x758`),
  :457 comment; tests/optd_mount_sync_tests.cpp:1046 (`kMcEmptyFlag == 0x430` -> 0x480).

## Edits

session2/guest_save_host.cpp
- :62 kGetOrCreate 0x25BD900 -> 0x26A38E0 (comment keeps 3732)
- :63 kGetOrCreateHead {E9 6B DB C3 0A} -> {E9 6B 9D C7 0A}
- :96-97 new 2-line comment (FindSlot stub, eErrNoFailedLoadCharacterGamePlayData, the 3732 pair)
- :98 kErrAbsentSlot {0x2297BEF, 0x71D6988} -> {0x2360555, 0x737BBC0}
- :99 kErrSaveFail.at 0x1A1789A -> 0x1AB577B (global 0x737C074 unchanged)

session2/guest_s3.cpp
- :1203 `mod_base + 0x2114830` -> `mod_base + 0x2065780` (revert of the auto-map; the mod DLL's span, not a game address)

session2/child_hold.cpp
- :898 kCallerNewObservers 0x2DFB82B -> 0x2F3BDC1
- :899 kCallerNewObserversBytes {E8 30 79 00 00} -> {E8 EA 7D 00 00}
- :900 kCallerMovingUser 0x2DFBA2C -> 0x2F3BFAE
- :901 kCallerMovingUserBytes {E8 2F 77 00 00} -> {E8 FD 7B 00 00}

session2/clock_gate.cpp
- :27 new comment line (3840: FM in r14, owner +0x158)
- :28 kTravelOwnerCmp 0x2ECF00D -> 0x30139F1
- :29 kTravelOwnerCmpBytes {39 86 80 01 00 00 0F 85 DB 00 00 00} -> {39 86 58 01 00 00 0F 85 D7 00 00 00}
- :30 kTravelGetterCall 0x2ECF0F4 -> 0x3013AD4
- :31-33 kTravelGetterCallBytes 27 bytes -> 26 bytes {49 8B 1E 48 8D 55 98 48 8B CE E8 CD 80 3D FF 48 8B D0 48 8B CB E8 22 CC 4A FF}
- :34 kTravelResume comment 0x2E620BC -> 0x3013AEE (value is computed)
- :147 travel_mid `ctx.r15` -> `ctx.r14`
- :159 `peek(field + 0x180, owner)` -> `field + 0x158` (log)
- :160 comment `mov rbx,[r15]` -> `[r14]`

session2/mount_sync.cpp
- :51-53 kVf54 16-byte prologue -> {E9 CB 33 E5 08} (+2 comment lines: vf54 is a protection stub on 3840)
- :57 kThunkVf53 {E9 EB 97 D3 08} -> {E9 FB 20 E5 08}
- :58 kThunkRideOff {E9 5B E5 73 0A} -> {E9 6B CF 76 0A}
- :60-61 new comment (3840 vtable slots; 3732 values)
- :62 kClientVf53 0xB857C0 -> 0xBCF620, kRideOffThunk 0x2472600 -> 0x254EE80, kClientVf54 0xB857E0 -> 0xBCF640
- :2120-2129 g_rideoff: was set unconditionally; now `bytes_at(kRideOffThunk, kThunkRideOff, sizeof kThunkRideOff) ?
  (RideOffFn)(g_base + kRideOffThunk) : nullptr` before the hooks go in, plus a log::error when it does not match
  (retire_native already refuses on a null g_rideoff) - approved gate

session2/mount_sync_logic.h
- :1519 kMcEmptyFlag 0x430 -> 0x480

session2/remote_motion.cpp
- :73 kModeFnTable 0x9A5C64 -> 0x9E4C44
- :74-76 kModeFnTableBytes -> {10 4C 9E 00 x4, 0B 4C 9E 00, 10 4C 9E 00 x2}
- :84 kIsLocalTable 0x199987C -> 0x1A2E99C
- :85-87 kIsLocalTableBytes -> {84 E9 A2 01 x4, 7B E9 A2 01, 84 E9 A2 01 x2}
- :96-98 new comment (the sender is vf11 of ClientActorMoveSyncProcessorScript on 3840)
- :99 kWallUpGate 0x994785 -> 0x152EDA0
- :100-106 kWallUpGateBytes 55 -> 74 bytes (G3.md array)
- :107 kWallUpCmp 0x99478F -> 0x152EDAA
- :110 comment (3840 virtual call)
- :112-116 kWallUpCallBytes 38 -> 54 bytes (G3.md array; kWallUpCall 0x9D1525 unchanged)
- :117 kWallUpByte 0x7259480 -> 0x740DDBE (comment: .bss)

session2/remote_motion_logic.h
- :625 kInterpPosBuffer 0x430 -> 0x480

session2/fast_travel.cpp
- :41 kTsFieldMoverField 0x508 + 0x10 -> 0x518 + 0x10
- :42 kFieldOwner 0x180 -> 0x158
- :100-102 new comment (3840 entry and prologue)
- :103 kFastTravel 0x74E830 -> 0x787650
- :104-106 kFastTravelBytes -> {48 89 5C 24 10 48 89 74 24 18 48 89 4C 24 08 55 57 41 54 41 56 41 57 48 8D AC 24 70 FE FF FF 48 81}
- :109 kFastTravelBoundaries {5,9,14,15,16,17,19,21,29} -> {5,10,15,16,17,19,21,23,31}
- :111 kFastTravelPoint 0xBDE530 -> 0xC29570
- :112-113 kFastTravelPointBytes -> {48 89 5C 24 08 44 89 4C 24 20 44 89 44 24 18 55 56 57 41 56}
- :115 kPointCall 0x74E9FC -> 0x787839
- :116 kPointCallBytes {E8 2F FB 48 00} -> {E8 32 1D 4A 00}

session2/fast_travel_logic.h
- :107-108 comment: owner +0x180 / TS+0x4F0 -> 3840 +0x158 / TS+0x518 (+history)
- :219 kApplyVf48Ret 0x2ED481D -> 0x301976C

session2/far_travel.cpp (the coordinator's helper)
- :25-28 new comment (3840 lookup, table global, key at +0; 3732 getter and +8)
- :29 kFieldInfoGetter 0x57B5D0 -> 0x5B1960
- :30 new kFieldInfoTableSlot = 0x73F6478
- :32 kRecordFieldInfoKey 0x08 -> 0x00
- :42 comment (3840 convention)
- :44 `game::info_row(base + kFieldInfoGetter, index)` -> `game::info_row(base + kFieldInfoGetter, base + kFieldInfoTableSlot, index)` (0 -> return 0 kept)

session2/guest_reload_wait.cpp
- :35-36 new comment (3840 machine 0x8BE180, P/M/C registers, 3732 values)
- :37 kWaitHead 0x8834F0 -> 0x8BE8C0; :38-41 kWaitHeadBytes -> 39 new bytes
- :43 kWaitLoop 0x883530 -> 0x8BE910; :44-47 kWaitLoopBytes -> 39 new bytes
- :49 kWaitRemove 0x883557 -> 0x8BE937; :50-53 kWaitRemoveBytes -> 38 new bytes

session2/damage_range.cpp
- :19-20 new comment (3840 instructions; 3732 site and instructions)
- :21 kSite 0x22CFFDE -> 0x239A28D
- :22 kSiteBytes {C5 A2 5C DE C4 C1 32 5C E4} -> {C5 A2 5C E6 C4 C1 32 5C DC}

session2/identity_fix.cpp
- :231 kStatusLoad 0x2C1AB40 -> 0x2D52DC0

session2/remote_interp.cpp
- :57 kHooks[1] {0x13C7D30, 4C 63 1D 61 CE DC 05} -> {0x144E170, 4C 63 1D 21 B1 EE 05}

session2/docked_gimmicks_logic.h
- :718-720 kClientGimmickRequestSlot `kClientGimmickVtbl + 0x748` -> `+ 0x758` (+1 comment line)
- :738 new comment; :739 kDockEquip 0x2B734B0 -> 0x2CA1B00; :740 kDockOther 0x2B741D0 -> 0x2CA2860
- :743-746 NEW kDockOtherHead[20] {4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08 55 53 56 57 41} (+2 comment lines)
- :747 kDockEquipCall comment `0x2C4FCD4: call 0x2B734B0` -> `0x2D88314: call 0x2CA1B00 (3732 ...)` (bytes unchanged)
- :764 kField_Owner 0x180 -> 0x158
- :774-776 kServerUpdateHead 21 bytes -> {48 89 5C 24 10 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 A0} (+1 comment line)

session2/docked_gimmicks.cpp
- :255 comment `[r13+0x180]` -> `[rdi+0x158] on 3840; 3576 [r13+0x180]`
- :568, :582 log text `+0x748` -> `+0x758`
- :634, :636, :644 log text 0x2B734B0 -> 0x2CA1B00
- :635 Check kDockOther: kDockHead -> kDockOtherHead; text 0x2B741D0 -> 0x2CA2860
- :645-646 prepare kDockOther: kDockHead -> kDockOtherHead; text 0x2B741D0 -> 0x2CA2860
- :663, :778, :1168, :1625 log text 0x2B734B0 / 0x2B741D0 -> 0x2CA1B00 / 0x2CA2860
- :788 log text `field owner [r13+0x180]` -> `[rdi+0x158]`

session2/offsets_s2.h
- :129 kTrocInstancesEnd 0x6F4E7B8 -> 0x70F2F38
- :187 kSaveMgrRefreshSlots 0x1A19F90 -> 0x1AB7E40
- :188 kSaveMgrRefreshSlotsHead {E9 DB 0D C9 09} -> {E9 FB 37 D2 09}

game/offsets.h
- :91 kTrocInstancesEnd 0x6F4E7B8 -> 0x70F2F38

## Left as they are

As on 3732 (wrong or dead there too; coordinator's decisions):
- mount_sync.cpp:76 and remote_motion.cpp:123 kMcMethods 0x198 (the method array is mc+0x140 in 3732 and 3840).
- remote_motion.cpp:131 kWallState 0xEE0, kWallId 0x1200, kWallUp 0x1170 (2976 values, never verified).
- guest_s3.cpp kSpawn / kAck / kSpawnAl / kSpawnCall (diag; 3840 needs handler changes, see G3.md).
- game/offsets.h:194-195 kMoveController_Method 0xF0 / kMoveController_WallUp 0x178 (2976 / 3663 values; wrong on 3732;
  local_capture only, vtable-checked).
- game/offsets.h:145/:186 kServerOtherEquipWriter / kServerDockingWriter and game/game_errors.cpp kErrorLogger /
  kActorCreateFailedFrom (2976-era, refused on 3732 too).
Unchanged in 3840 (no edit needed): guest_save_logic.h (coordinator did kRet*), clock_gate.h kTsFieldTime 0x450,
game/offsets.h kControlInner_Physics 0x2D0, every other head/array checked in G3.md; frame_probe.cpp, handle_guard.cpp:
nothing to change. The 2976 addresses inside mount_sync.cpp's description strings (0x9DC90A0, 0xEE58A40, ...) stay text.
