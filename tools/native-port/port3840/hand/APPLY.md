# Port 3732 -> 3840: applying the hand tables (read with BRIEF.md)

You now EDIT the source: apply your own group's table (your G*.md) to the files your group owns. Same evidence rules as
before; nothing else in BRIEF.md's "Read only" rule 5 still holds except: no git commands that change anything, no
builds, no game.

## Rules
1. Edit only the files listed for your group below. Use the Edit tool (exact replacement). Native files may be CRLF:
   Edit handles that if old_string matches; never write source through bash heredocs or sed.
2. Apply every row you rated high (and "M-H"), with the value / array / handler change your report gives. Medium and
   low rows: no edit, unless approved below.
3. Behaviour parity with 3732 is the goal. Do NOT fix values that were already wrong on 3732 (2976-era values, refused
   hooks, dead paths): leave them as they are and list them under "left as on 3732". Where a field the 3732 code read
   simply moved, port it to where that same field is now (even if that field was the "wrong" one).
4. A comment or log string that states the address of something you changed: update it to the 3840 value (keep the
   "3732: 0x..." history in comments where the file already keeps it).
5. Do not edit tests/ (the coordinator fixes the tests). Do not edit another group's files; if your report found
   something in them, say so in your applied file.
6. When done write build/port3840/hand/<G>_applied.md: per file, every edit (line, old -> new, one line each), then the
   rows you left with the reason. Also write build/port3840/hand/<G>_pairs.txt: one "0xOLD 0xNEW" line per ADDRESS
   (RVA) you changed (not fields, not byte arrays) - the tests' copies get mapped from it. Then reply with a short
   summary (counts, anything you could not apply).

## Already done by the coordinator (working tree)
- kPeTimestamp 0x6B07E5E9 in game/offsets.h, session2/offsets_s2.h, scene_level_share_logic.h; image size 0x13D05000
  (server.cpp, story_gate.cpp kImage...: check yours if you list one); gad::is_denuvo_name knows ".reloc"; the TLS
  block offsets (0x1FB / 0x20E / 0x260) everywhere; the protected save sites / crime return.
- game/info_row.h has the 3840 convention now:
    `uintptr_t info_row(uintptr_t getter, uintptr_t table_slot, uint32_t index)`  (0 = no row; table_slot = base + the
    RVA of the table global), and `uintptr_t info_name(uintptr_t table_slot, uint32_t index)` (the name object the
    old code read at *(row+0) / *(row+8); 0 = none). Callers: lootr.cpp, trade_probe.cpp (G1), far_travel.cpp (G3).

## Ownership (native = upstream/cdmp-native/src/mod/...)
- G1: session2/ trade_probe.cpp, shop_probe.cpp, shop_guest.cpp, lootr.cpp, user2_funnels.cpp, user2_funnels_logic.h,
  guest_x_interaction.cpp, knowledge_grant.cpp, interaction_share.cpp, ai_handoff.cpp, shop_trade_probe*.
  NOT stage_lookup_logic.h (G2 edits it; G2's table places all 13 points there, the same values as G1's R/F/CtxLookup
  and the judge hits 0x2433D98 / 0x2433ECC; G1 may cross-check and tell the coordinator about any disagreement).
- G2: session2/ user2_stages.cpp, user2_stages_logic.h, stage_lookup_logic.h, observer_milestone.cpp,
  observer_stage.cpp, observer_seq_copy.cpp, story_gate.cpp, scene_level_share.cpp, scene_level_share_logic.h,
  owner_fanout_writers.h, guest_sched_load.cpp (+ _logic.h), guest.cpp, guest_seq_route*.{cpp,h},
  guest_seq_restore.cpp, stage_candidate_guard.cpp, scene_req_guard.cpp, user2_shops*.{cpp,h}, merchant_unhide.cpp,
  world_anchor*.{cpp,h}; PLUS the ServerField / TransformSync moves in files nobody owns: field_share.h,
  field_share.cpp, server.cpp (field / TS offsets only), guest_lifecycle.cpp.
- G3: session2/ guest_save_host.cpp, guest_save_logic.h, guest_s3.cpp, child_hold.cpp, clock_gate.cpp (+ .h),
  mount_sync*.{cpp,h}, remote_motion*.{cpp,h}, fast_travel.cpp, fast_travel_logic.h, far_travel.cpp,
  guest_reload_wait.cpp, damage_range.cpp, identity_fix.cpp, remote_interp.cpp, docked_gimmicks*.{cpp,h},
  offsets_s2.h, frame_probe.cpp, handle_guard.cpp; game/offsets.h and game/*.cpp.
- G4: the layer tree only (upstream/cd-coop-3446/src).

## Decisions on the open rows (coordinator)
- far_travel.cpp: apply the source change with the new helper: `game::info_row(base + 0x5B1960, base + 0x73F6478,
  index)`, 0 -> return 0, key = u32 at rec + 0 (kRecordFieldInfoKey 0). Update its comment.
- lootr.cpp / trade_probe.cpp: every info_row call to the 3-argument form (item 0x3EA540 / 0x73F21D8, inventory
  0x5B1C00 / 0x73F21B8, gimmick 0x3EAD20 / 0x73F2200); the name reads through game::info_name(table_slot, idx);
  record keys item +8 -> +0, inventory +8 -> +0, gimmick +0x10 -> +8; the inventory manager's u16 indices -8;
  on_keep_body writes ctx.rcx (keep the dil clear); kLea; lootr field + 0x80 -> + 0x88 (approved, log only).
- shop_guest: ctx.r13 -> ctx.r15, kRbpCurrent -0x41 and the arrays: apply. clock_gate: ctx.r15 -> ctx.r14: apply.
- user2_funnels: kApplyCallCtx 0x3019762 + its 57 bytes, kApplyReload + bytes, kOwnerUserStubBytes, kTsField 0x528,
  kFieldOwner 0x158 (+ the log at :829), kTrocInstancesEnd 0x70F2F38 (also offsets.h / offsets_s2.h: G3): apply.
  `ts + 0x500` at :2270 (a 3732 read of a TS field that moved +8): 0x508 (parity), not the "right" 0x528.
  quest_policy's optional return addresses (kPolicyVtableCallRets, kChallengeDiscoverVf40Ret, ...): leave as on 3732.
- mount_sync: kMcMethods stays 0x198 (wrong on 3732 too: a separate fix with its own test later). kVf54 (the 5-byte
  stub) and the thunks: apply. Approved: gate the RideOff call on the thunk's bytes matching kThunkRideOff (refuse
  the call otherwise), if that is a few lines.
- remote_motion: kWallUp / kWallId / kWallState stay (log only, 2976 values never verified).
- guest_s3: the diag rows (kSpawn / kAck / kSpawnAl / kSpawnCall) stay; revert the mod-DLL span constant at :1203 to
  0x2065780 (not a game address; the auto-map changed it).
- scene_level_share_logic.h: kPeTimestamp (done), kFieldOwner, kDeleteEnd: apply; kCallSite stays the stale array (part
  B stays off exactly as on 3732; turning it on is a later, tested change).
- user2_stages: desc + 0x490 and the medium "unchanged?" fields: no edit. The build_lists log offsets: leave.
- trade_probe :1020 and shop_probe :1266 scan ranges (log only, already wrong on 3732): approved, apply 0x7350000..
  0x7380000.
