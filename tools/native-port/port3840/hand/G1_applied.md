# G1 applied (3732 -> 3840)

Edit tool only, no git, no build. Files: upstream/cdmp-native/src/mod/session2/. Line numbers are the NEW file's. Every
edited line that names a changed value also keeps its 3732 value in a comment. Evidence: hand/G1.md.

## trade_probe.cpp
- :60 inventory key -> index stub 0x3D9980 -> 0x3E51C0
- :63 item key -> index stub 0x3DB280 -> 0x3E6A70
- :164-165 `info_row(base + 0x3DB320, idx)` -> `info_row(base + 0x3EA540, base + 0x73F21D8, idx)` (give's drop entry row; +0x52 unchanged)
- :286 bag index mgr + 0x7A -> mgr + 0x72
- :287 WareHouse index mgr + 0x8A -> mgr + 0x82
- :297 move_route `info_row(base + 0x57B750, from)` -> `info_row(base + 0x5B1C00, base + 0x73F21B8, from)`
- :313 inventory_key_of: the same getter change
- :314 inventory row key row + 8 -> row + 0
- :461 route_text: the same getter change
- :486 stash_dump indices mgr + 0x78 + i*2 -> mgr + 0x70 + i*2
- :517 stash candidates {0x8C, 0x8A} -> {0x84, 0x82}
- :676 item_row_at `info_row(base + 0x3DB320, idx)` -> `info_row(base + 0x3EA540, base + 0x73F21D8, idx)`
- :681, :684 item_key_at key row + 8 -> row + 0
- :686-692 new helper item_name_obj (game::info_name(base + 0x73F21D8, idx) inside __try)
- :697-698 item_name_at: `*(row + 0)` name read -> item_name_obj (log only)
- :720-721 comment: the 3840 discard path range 0x2FB3132..0x2FB323A added (3732 range kept)
- :741 send scope 0x2EC97A0 -> 0x300E390
- :747 delete worker 0x2A54010 -> 0x2B7C140
- :787 money pouch index mgr + 0x78 -> mgr + 0x70
- :815 death penalty search mgr + 0x78 + i*2 -> mgr + 0x70 + i*2
- :992-993 comment: the two stubs' 3840 addresses
- :997 0x3D9980 -> 0x3E51C0 (the [keys] probe)
- :1009 0x3DB280 -> 0x3E6A70 (the [keys] probe)
- :1016-1017 comment: the worker's two error globals named with their 3840 addresses (0x735D6C0 / 0x735D72C)
- :1025-1026 comment, :1029 error-constant scan 0x7126000..0x7166000 -> 0x7350000..0x7380000 (approved)
- :1062 dyn_list IC + 0x90 -> IC + 0x80
- :1063 dyn_list IC + 0x98 -> IC + 0x88
- :1087-1088 on_lookup's filter: the IC count + 0x98 -> + 0x88 (the comps -> IC + 0x98 hop unchanged)
- :1166-1167 kOwnerCmp `... 0x74, 0x0B` -> `... 0x74, 0x16`
- :1169, :1170 the same-user check 0x2E5D7F8 -> 0x2FA075A
- :1174 its log text 0x2E5D7F8 -> 0x2FA075A
- :1178-1179 kErr 0x71D5D08 -> 0x737AF38, 0x71D6F68 -> 0x737C1A4, 0x71D6F6C -> 0x737C1A8
- (:741-743 TLS +0x260 / +0x1FB: the coordinator's, untouched)

## lootr.cpp
- :80 snap_bag's bag index mgr + 0x7A -> mgr + 0x72
- :102-103 comment: the item getter / table and the key at +0
- :107 item_key_of `info_row(base + 0x3DB320, idx)` -> `info_row(base + 0x3EA540, base + 0x73F21D8, idx)`
- :108 item key row + 8 -> row + 0
- :194 comment: spawner +0x290
- :202 read_pickup state comp + 0x270 -> comp + 0x278
- :205-206 read_pickup name: `info_row(base + 0x3DB080, s.row)` + `*(row + 8)` -> `game::info_name(base + 0x73F2200, s.row)`
- :218 read_pickup spawner comp + 0x288 -> comp + 0x290
- :325-327 on_keep_body comment: the 3840 site and its registers
- :329 on_keep_body `ctx.rax = g_zero_row` -> `ctx.rcx = g_zero_row` (dil clear kept)
- :670-671 comment: [field+0x88] (3732 +0x80)
- :781 chest scan (near) comp + 0x270 -> comp + 0x278
- :808 chest scan (near) name -> game::info_name(base + 0x73F2200, f.idx)
- :816-817 chest scan (kept) `info_row(base + 0x3DB080, f.idx)` -> `info_row(base + 0x3EAD20, base + 0x73F2200, f.idx)` (rolls +0x268 unchanged)
- :820 chest scan (kept) name `*(row + 8)` -> game::info_name(base + 0x73F2200, f.idx)
- :829 walk B TS -> field ts + 0x518 -> ts + 0x528
- :830 walk B field + 0x80 -> field + 0x88 (approved, log only)
- :861 walk B row names -> game::info_name(base + 0x73F2200, idx)
- :2120-2121 kLea `48 8D 35 96 F2 0D 03` -> `48 8D 35 37 7F 12 03`
- :2123, :2124 keep-body site 0x2E8E723 -> 0x2FD23BA

## shop_probe.cpp
- :69 kP 0x2B4EFB5 -> 0x2C7D487
- :82 comment: path check 0x2F7E420 (3732 0x2E3C180)
- :111-112 comments: kBF1/2CtxBytes' global 0x7360468 (3732 0x71BB2E8)
- :115 kImageSize3732 = 0x13C7E000 -> kImageSize3840 = 0x13D05000 (renamed; its four uses :549 :556 :815 :1014 follow)
- :150 kField_Owner 0x180 -> 0x158
- :755 comment: path check 0x2F7E420
- :1093 log text 0x2B56870 -> 0x2C84CB0
- :1246 kErrAlreadyPreempted 0x71D6974 -> 0x737BBAC
- :1257-1259 comment: the 3840 error-global range
- :1267 error-page scan `0x7354B88 .. 0x71E0000` -> `0x7350000 .. 0x7380000` (approved)
- :1287 log text 0x2B56870 -> 0x2C84CB0
- :1447 log text 0x2E3C180 -> 0x2F7E420
- :1451, :1452 log text 0x2B56870 -> 0x2C84CB0

## shop_guest.cpp
- :23 comment: the 3732 values
- :24 kCheck 0x243AEB0 -> 0x2516590
- :25 kCheckHead `... 0x48, 0x89, 0x74, 0x24, 0x18` -> `... 0x4C, 0x89, 0x4C, 0x24, 0x20`
- :26 kA 0x243B023 -> 0x251670D (kABytes unchanged)
- :28 kB 0x243B2E3 -> 0x25169CE (comment [rbp-0x41])
- :30 kBBytes byte 16 0xCF -> 0xBF
- :31 kRbpCurrent -0x31 -> -0x41
- :45 comment: storeComp in r15
- :59 a_mid guest_subject(ctx.r13) -> guest_subject(ctx.r15)
- :72 b_mid guest_subject(ctx.r13) -> guest_subject(ctx.r15)

## user2_funnels.cpp
- :156 kOwnerUserStub 0x2315860 -> 0x23E5650
- :157 kOwnerUserStubBytes `E9 0B 6A 53 0A` -> `E9 9B F2 52 0A`
- :185-187 kApplyReload 0x2B5AE00 -> 0x2C89260 (comment: r15 = [rcx+0x18] at +47)
- :189-192 kApplyReloadBytes 59 bytes -> the 51 bytes of 0x2C89260
- :197-199 kApplyCallCtx 0x08B22F5 (the mapper's wrong value; 3732 0x2ED4813) -> 0x3019762
- :201-204 kApplyCallCtxBytes -> the 57 bytes read at 0x3019762
- :214 kTrocInstancesEnd 0x6F4E7B8 -> 0x70F2F38
- :219 kFieldOwner 0x180 -> 0x158 (kFakeOwnerIndex follows: 0x56)
- :632 kTsField 0x518 -> 0x528
- :833 timer guard log read field + 0x180 -> field + kFieldOwner (0x158)
- :1168-1171 comment, :1175 timer vf48 returns 0xE57536A / 0xE57791F / 0xE5780FF -> 0xE59BE9A / 0xE59F5CF / 0xE5A019F
- :2043 verify label: "(3840: mov r15,[rcx+0x18])"
- :2276 quest_policy ingress `ts + 0x500` -> `ts + 0x508` (coordinator: parity)

## guest_x_interaction.cpp
- :385 comment: V 0x2433D98
- :401-403 comment: the vtable 0x5B5DA88 and its +0x180 / +0x188 functions
- :417 kReqAt {0xCA2BDC0 (the mapper's wrong value; 3732 0xAF1530), 0xAF0D60} -> {0xB394B0, 0xB38CA0}
- :419 kReqBytes1 `E9 7B 83 BE 08` -> `E9 0B 90 D7 08`
- :454, :456 log text: 0xB394B0 / 0xB38CA0
- :523 log text 0x2360A4D -> 0x2433D98
- :530 comment: V 0x2433D98
- :610-611 on_node ctx slot ctx.rbp + 0x858 -> ctx.rbp + 0x848
- :614 on_node node slot ctx.rbp + 0x850 -> ctx.rbp + 0x840
- :638 on_node IC count + 0x98 -> + 0x88
- :647 dump_components IC array + 0x90 -> + 0x80
- :648 dump_components IC count + 0x98 -> + 0x88
- :801-802 log text 0x25B7F30 -> 0x269CCE0, 0x1C9FBB0 -> 0x1D45B80
- :855 log text 0x2360B7C -> 0x2433ECC
- :857, :935 log text 0x2360A4D -> 0x2433D98

## interaction_share.cpp
- :16-17 comment: the 3840 frame and list offsets
- :52 scene_of ctx slot c.rbp + 0x858 -> c.rbp + 0x848
- :55 scene_of node slot c.rbp + 0x850 -> c.rbp + 0x840
- :62 on_add IC count + 0x98 -> + 0x88
- :76 on_remove IC array + 0x90 -> + 0x80
- :77 on_remove IC count + 0x98 -> + 0x88

## knowledge_grant.cpp
- :31 kLearnEntry 0x2E82950 -> 0x2FC6490

## ai_handoff.cpp, user2_funnels_logic.h, shop_trade_probe*
- no edit (every ai_handoff row checked unchanged; see below for the others)

## Left as they are (with the reason)
- stage_lookup_logic.h: G2's file. Cross-check of G2's values against mine: identical except kGateAt[2] (P2): G2 0x2433D15
  (`test rax,rax; cmovne rcx,rax`, patch 7, right after the getter call), mine 0x2433D00 (`mov edx,edi; mov rcx,[rip]`, patch
  9, right before it). Same basic block (no branch between 0x2433D00 and 0x2433D1C) and on_gate<2> reads no register, so
  both count the same calls; G2's needs no rip-relative relocation: keep G2's. Everything else (kGateAt[0,1,3,4],
  kGatePatch, kGate1 / kGate4, kEvalAt 0x2433D98, kTailAt 0x2433ECC, kEarlyAt, kPointR / kPointF / kCtxLookup) agrees.
- user2_funnels.cpp :110-111 kPolicyVtableCallRets and user2_funnels_logic.h kQuestEventVf40Ret / kMissionUiVf40Ret /
  kMissionAlarmVf40Ret / kChallengeDiscoverVf40Ret / kChallengeTimerVf40Ret: 2976 values dead on 3732 too (coordinator:
  leave as on 3732). Their 3840 places are in G1.md if wanted later.
- user2_funnels.cpp :500 travel probe TS offsets (kTsPending 0x550, ...): 2976 values, never verified (low).
- lootr.cpp :828 `ts + 0x550`: not placed (low, log only); walk B's scene-object fields and drop_handler's lists: not
  re-verified (log only).
- shop_probe.cpp kElem_Res 0x08 (medium), kScene_Info / kInfo_Name / kStageData_Owner / kStage_Owner98 (low, log only):
  unchanged in the source (no evidence of a move).
- knowledge_grant.cpp kKnowledgeArray / kEntrySize 0x18 (medium): unchanged.
- guest_x_interaction.cpp :40 kInst_Data / kData_Name / kInst_Key (low, log only): unchanged.
- trade_probe.cpp :1067-1082 InterProbe's other log fields (low): unchanged.
- shop_trade_probe.cpp :1041 / :1051 / :1056 0xE402CC0 / 0xE404A10: not placeable, log text of a probe pinned to 2976.
- Historical comments that name 2976 / 3576 / 3663 addresses (e.g. user2_funnels' 0x20DEE60 / 0x2896120 / 0x2BC4950
  labels, shop_probe's 3732 B / BF research block at :89-107 and :479): kept as history.

## Seen in other groups' files (not edited)
- fast_travel_logic.h:218 kApplyVf48Ret (G3) must be 0x301976C (= kApplyCallCtx + 10; the judge's portmap hit agrees).
- game/offsets.h:91 / session2/offsets_s2.h:129 kTrocInstancesEnd (G3): 0x70F2F38, as user2_funnels.cpp :214.
- far_travel.cpp (G3): the field getter 0x5B1960 + *(0x73F6478), key at +0 (coordinator's decision above).
