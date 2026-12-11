# G2 applied (port 3732 -> 3840)

Edits made with the Edit tool only (no git, no build). Line numbers are the new ones. Every changed address and byte
array was read back from the edited sources and compared with the 3840 image (hand/G2/verify_applied.py: all match,
except the three 2976 points D / S / F left as on 3732). All edited files keep their CRLF line endings.
Addresses changed: hand/G2_pairs.txt (26 pairs). NB: 0x2A11A20 -> 0x2B38940 is kEnqueueFn (user2_stages.cpp:163)
only; the same number in owner_fanout_writers.h:219 is a 2976 table row and must NOT be mapped.

## user2_stages.cpp
- :74 kOBytes {E9 4B F2 42 0A} -> {E9 DB E1 43 0A} (comment: 3840 jmp 0xC79E190)
- :80 kPoints L {0x2B40C80, .. "L .. 0x2B40C80"} -> {0x2C6D950, .. "L .. 0x2C6D950"}
- :87 kPoints O {0x2296870, .. "O, ServerActor::Logout 0x2296870 .."} -> {0x235FFB0, .. "0x235FFB0 .."}
- :117..119 new comment (the 3840 collector, patch and frame)
- :120 kGate2 0x2BE6AFA -> 0x2D1D34C, kGate2Ctx 0x2BE6ABB -> 0x2D1D30D
- :121 kGate2Patch 7 -> 8
- :122..123 kGate2Bytes (18) -> {48 8B D3 48 8D 4C 24 70 E8 77 74 6C FD 90 BB 01 00 00 00} (19)
- :124..127 kGate2CtxBytes -> {E8 0E D9 19 00 90 80 7D B0 00 75 05 48 8B DE EB 1A 48 8B 45 A8 48 8B 88 D0 00 00 00 48 8B 41 68 48 8B 88 A8 00 00 00 48 8B 59 18}
- :128 kG2_CallerRsi / kG2_Ret / kG2_Field 0x1C2F0 / 0x1C308 / 0x1C318 -> 0x1D2C0 / 0x1D2D8 / 0x1D2E8 (comment updated)
- :144 kElem 0x2B4EE30 -> 0x2C7D2F0
- :157 kNoStageCode 0x71D6F94 -> 0x737C1D0
- :159 kArmFn 0x2B42650 -> 0x2C6F3F0; :160 kArmFnBytes {E9 DB 89 61 0B} -> {E9 EB B1 50 0B}
- :161 kLoadFn 0x2B40C80 -> 0x2C6D950
- :163 kEnqueueFn 0x2A11A20 -> 0x2B38940; :164 kEnqueueFnBytes {E9 EB 71 54 0B} -> {E9 BB 82 49 0B}
- :182 kListFn 0x2B5BD00 -> 0x2C89FD0; :183 kListFnBytes {4C 89 44 24 18 48 89 54 24 10 48 89} -> {4C 89 44 24 18 48 89 4C 24 08 55 53}
- :217 kQ2 0x2BE6A90 -> 0x2D1D2E2; :219 kQ2Bytes {44 3B C0 0F 85 08 1C 00 00} -> {44 3B C0 0F 85 76 1D 00 00}
- :1126 comment: + "3840: [desc+0x518]"; :1130 rdp(desc + 0x510) -> 0x518
- :1205 host_owns: rd(field + 0x180, ..) -> 0x158
- :1648 gate_impl: rd(field + 0x180, ..) -> 0x158; :1650 comment [r15+0x180] -> [r15+0x158]
- :2064, :2366, :2396, :2478, :2587 rdp(.. desc + 0x510) -> 0x518
- :3268 kLogoutFn 0x2296870 -> 0x235FFB0
- :7286 log text "Q2, the collector's owner check 0x2BE6A90" -> 0x2D1D2E2

## user2_stages_logic.h
- :98 kTs_Field 0x518 -> 0x528 (TS field mover +0x518, +0x10)
- :695 kField_Owner 0x180 -> 0x158

## stage_lookup_logic.h
- :185..188 new comment (3840 function 0x2433AF0, the swapped guard / result slots)
- :189 kPointR 0x2360965 -> 0x2433C85, kPointF 0x2360C09 -> 0x2433F59
- :192 kBytesR comment only (the array already held F0 08)
- :197 kCtxLookup 0x2360916 -> 0x2433C36
- :204..207 new comment (the 3840 gates); :208 kGateAt {0x236097A, 0x236099E, 0x23609D9, 0x2360A2A, 0x2360A3E} -> {0x2433C9A, 0x2433CBE, 0x2433D15, 0x2433D75, 0x2433D89}
- :209 kGatePatch {7, 10, 7, 7, 7} -> {7, 7, 7, 7, 7}
- :212 new comment; :213 kEvalAt 0x2360A4D -> 0x2433D98, kTailAt 0x2360B7C -> 0x2433ECC
- :219 kEarlyAt {0x2433AF0, 0x2360820, 0x236083F, 0x2433B7D} -> {0x2433AF0, 0x2433B40, 0x2433B5F, 0x2433B7D}
- :226 kGate1 {41 8B 7E 78 89 BD E0 08 00 00} -> {41 8B 7E 78 83 FF FF}
- :227 kGate2 {48 8D 8D F0 08 00 00} -> {48 85 C0 48 0F 45 C8}
- :229 kGate4 {48 8B 8D F0 08 00 00} -> {48 8B 8D E0 08 00 00}
- :231 comment: + "3840: 0x2433C73..79"

## guest_sched_load.cpp
- :55 kLoader fnv 0xEC85DF2ECF441D62 -> 0xC8C77DA754072621 (comment: why)
- :56 kReader fnv 0x6A5CAA67B9BB12CC -> 0x7F2E31CBADCD7642 (comment: why)
- :57 kLookup fnv 0xF3BD9AA017A1D44E -> 0xC4A7046A433EB343
- :58 kRelease: comment only (the same bytes, fnv unchanged)

## observer_milestone.cpp
- :75 new comment; :76 kSite3066Bytes (76 bytes) -> the 72-byte 3840 array (stack slots moved, the module reads none)
- :92 region {0x2ED74D4, .. "send in 0x2ED6F20"} -> {0x301CD04, .. "send in 0x301C740"}
- :93 region text "MoveFieldCompleteCore 0x2ED78B0" -> 0x301D0E0
- :102 kTS_Field 0x508 + 0x10 -> 0x518 + 0x10
- :104 kField_Owner 0x180 -> 0x158, kField_Key 0x2D0 -> 0x2D8

## observer_stage.cpp
- :92 comment (the 3840 instructions)
- :94 kEntryBytes {49 8B 87 D8 02 00 00 48 85 C0 75 07 B8 FF FF 00} -> {49 8B 87 E0 02 00 00 48 85 C0 74 04 0F B7 70 04} (kEntryPatch stays 7)
- :109 kField_Owner 0x180 -> 0x158, kField_Key 0x2D0 -> 0x2D8

## scene_level_share_logic.h
- :66 kFieldOwner 0x180 -> 0x158
- :84 kDeleteEnd 0x2AD8483 -> 0x2C025C6 (and its comment: the 3840 .pdata range)

## story_gate.cpp
- :605 base + 0x6F4550 -> base + 0x72BC70 (the RAW call; the comment says so)
- :637 log text "(0xE5FDF0 -> 0x6F4550)" -> 0x72BC70
- (:742 image size 0x13D05000: already the coordinator's)

## world_anchor_logic.h (applied together, as decided)
- :75 kFieldOwner 0x180 -> 0x158, kFieldGen 0x2D0 -> 0x2D8
- :76 kFieldSlotOn 0x198 -> 0x170
- :77 kFieldSlotKey 0x19C -> 0x174
- :80 kTsField 0x508 + 0x10 -> 0x518 + 0x10

## merchant_unhide.cpp
- :64 fast_read(ctx.rcx + 0x180, ..) -> + 0x158

## guest.cpp
- :2205 g_base + 0x7183D98 -> 0x7328268; :2212 log text [exe+0x7183D98] -> [exe+0x7328268]

## field_share.h (unowned; ServerField / TS moves)
- :45..47 new comment (the 3840 evidence)
- :48 kOwner 0x180 -> 0x158
- :49 kUsers 0x2A8 -> 0x2B0
- :50 kUserCount 0x2B0 -> 0x2B8
- :51 kUserActors 0x2B8 -> 0x2C0
- :52 kKey 0x2D0 -> 0x2D8
- :53 kLevelEntry 0x2D8 -> 0x2E0
- :55 comment; :56 kTsFieldMover 0x508 -> 0x518
  Evidence (new, beyond G2.md): the ServerField user vector moved +8 with its block: 0x2DF9360 -> 0x2F38E80
  `mov rdi,[rbx+0x2a8]` / `mov [rbx+0x2a8],rdi` / `mov [rbx+0x2b0],rdi` -> +0x2B0 / +0x2B0 / +0x2B8; the anchors
  0x2E024E0 -> 0x2F42F30 and 0x2E02C90 -> 0x2F436E0 `[r+0x2a8]` data / `[r+0x2b0]` count -> +0x2B0 / +0x2B8;
  ServerField::Reset `[rbx+0x2b0]` count, `lea rcx,[rbx+0x2c0]` -> +0x2B8 / +0x2C8 (so the u32 at +0x2B8 between them
  -> +0x2C0); AcquireField 0x2E0CFB0 -> 0x2F4F3C0 `mov [r14+0x180],ecx` -> `[r14+0x158]`, and there the FieldManager
  hash (+0x48 / +0x4C / +0x58 / +0x60), the FieldAttacher (+8 / +0x10 / +0x18 / +0x20 / +0x24), the field's
  +0x18 lock and +0x4A open are unchanged. kRefs 0x10, kLock2Ptr 0x08, kFmFieldKey 0x08, kFmField 0x10, kFmBusy 0x4A:
  unchanged (EnterField 0x2ECF680 -> 0x3014090 aligned; FieldMover getter identical).

## server.cpp (unowned; TS offsets only)
- :1349 `*ts + 0x558` (the 'sector' log read, FieldMover + 0x50) -> `*ts + 0x568` (the TS block from +0x508 moved +0x10:
  TS+0x548 -> +0x558, TS+0x588 -> +0x598 aligned)
- :1353 comment "3549: TS+0x518" -> "3840: TS+0x528 (3549..3732: TS+0x518)" (the code uses fld::, changed in field_share.h)

## field_share.cpp, guest_lifecycle.cpp (unowned): no edit
- they use only fld:: (field_share.h, above) and constants that did not move (user +0x60 / +0xD0, actor +0xA0,
  [[pj+0x68]+0x1A0], guest_lifecycle.h c4::kTsMoving 0x3DC (TS+0x3DC aligned x5) and kFmMoving 0x48 (FieldMover getter
  identical)); the hooks' head arrays in field_share.cpp match the 3840 image.

## Left as they are (with the reason)
- user2_stages.cpp:79 / :84 / :85 points D / S / F (0x2808D80 / 0x2822D00 / 0x27FBD60, kDBytes / kSBytes / kFBytes) and
  :137..141 H (kEval / kEvalCtx): 2976 values, refused on 3732 and on 3840 (left as on 3732).
- user2_stages.cpp:2160 `desc + 0x490`, and the medium "unchanged?" fields (kMgr_SeqList / SeqCount / KeepCount, kSm_Actor /
  Weight / Pending, kSt_Pos / kSt_Scale / kData_Id, kActor_TypeInfo, kElem_Class2): no edit (coordinator).
- user2_stages.cpp:2963 / :2970 / :2971 build_lists' `mgr + 0x158` / `+ 0x408` (log): already wrong on 3732, left.
- user2_stages.cpp:3174..3175 `mgr + 0x70 / 0x74` (log, not verified): left.
- user2_stages.cpp:927 log text "0x100E70A0" (a 2976 .xtls address, text only): left.
- scene_level_share_logic.h:104 kCallSite: stays the stale array (coordinator; part B off exactly as on 3732).
- owner_fanout_writers.h:219 (0x2A11A20, a 2976 table row) and the 262 base-author rows: left (owner_fanout was
  refused on 3732: its hook address is a 2976 one).
- guest_seq_route.cpp:1098..1114 (stage teardown guard 0x43B0B6 etc.) and :256..268 (0xA9E55B + kLookup*): 2976
  values, refused on 3732 and 3840; guest_seq_route_logic.h:366 "0x88E5F80" (log text): left.
- guest_seq_present.cpp:130 kRaLifetime (2976, never ported; not a G2 edit target): left.
- user2_shops_logic.h:171..187 the 2976 / .xtls numbers in the site names (text only): left; kProtectedBegin / End are the
  coordinator's.
- world_anchor.cpp:517 log text "+0x2E4/+0x2E8" (2976 text, already wrong on 3732): left.
- merchant_unhide.cpp:190..192 the client stage's "+0x180" (another struct, log only, not verified): left.
- observer_scene_copy.cpp's kReturnRva 0x287981E (2976, not a G2 file): the scene copy stays inert as on 3732.
- story_gate.cpp, guest_sched_load*: the TLS immediates are the coordinator's (already done).
- Not G2 files, same facts reported in G2.md: user2_funnels.cpp (G1: kTsField / kFieldOwner, decided by the
  coordinator), fast_travel.cpp:41 (G3: TS mover 0x508 -> 0x518), guest_x_interaction.cpp's log names
  "0x2360B7C" / "0x2360A4D" (G1: text only, the values come from stage_lookup_logic.h).
