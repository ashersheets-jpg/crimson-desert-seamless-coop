# Port 1.0.0.3850 -> 1.0.0.4014 (patch 2.07.00 / 2.07.01): MEASURED, NOT DONE

Written 2026-12-11, the last day of development. The game's patch 2.07.00 came out on 2026-12-10; Steam installed
it on the developer's PC on 2026-12-11 at 07:39 (Steam build id 27311695, exe file version **1.0.0.4014**, sha256
starts `99663eedd467a04b`, 318,307,736 bytes). The final Co-op+ build (bb7b02f9) is for 1.0.0.3850 and switches
itself off on this exe (its title screen says "GameVersion : 2.07.01"). Nothing was ported. This file says how big the job is and where to start.

**Verdict: a large port, the size of 3732 -> 3840 (`port-3840.md`) or larger, with one new obstacle: the class
names are gone from the exe.** The 3840 port took several days of work with the checklist (26 Nov to 30 Nov in
`PROGRESS.md`); expect at least that.

## What was measured (tools in `tools/native-port/port4014/`, made by `tools/native-port/make_port4014.py`)

| What | 3850 -> 4014 | Compare |
|---|---|---|
| Code section | 0x57A4000 -> 0x57F5000 bytes (+0x51000) | 3732 -> 3840: +0x18D000; 3840 -> 3850: +0 |
| Section names and layout | scrambled again. Code is ".sdata" (0x1000). Data now comes right after the code: ".bss" 0x57F6000 (read-only data), ".sbss" 0x6CFA000 (writable), ".trace" 0x742E000, ".link", ".arch", ".tls" 0x7713000, ".shared" 0x7743000. The protection is ".ecode" 0x790D000 (0xB6EA168 bytes; 3850: ".sxdata" 0x7C78000). | every literal data address moves by a different amount per section |
| Functions (.pdata) | 226,555 -> 226,310; **218,601 paired by fmap (96.5%)**: 128,342 by anchor, 85,247 by size, 5,012 by position | 3840: 92.3%; 3850: 98.8% |
| RTTI class names | **15,188 ".?AV" names -> 1,644.** None of the 1,193 `TrocTr<Message>` names is left ("TrocTr" occurs 80 times as text, 1,273 before); "ServerSkillActorComponent" and the like are gone too. The error names ("eErrNo...", 1,544) are still there. | new: every earlier build had the names |
| Message numbers | **renumbered again**: of the 1,114 messages that could be followed, 1,047 have another number (e.g. MoveActorReq 2561 -> 3107, MoveActorAck 2890 -> 2116, StartActionReq 2221 -> 2210, DoFrameEventReq 3090 -> 2606) | 3840: 1,068 of 1,176 changed; 3850: none |
| Struct fields, stack frames, TLS block | not measured (`structdiff.py`, `dispsurvey.py` are in the folder) | 3840: many fields moved |

## The new obstacle: no class names

Every tool that finds a class by its RTTI name stops working on 4014: `troc63.py` (the message table), the
vtable lookups in `pins*.py` / `judge`, `tools/ghidra/RttiFix.java`'s reason for existing, and any runtime code in
the mod that identifies an object by its RTTI name (grep both trees for `.?AV` and for `rtti`).

What still works is following CODE instead of names. `port4014/troc86.py` does it for the messages:

1. old exe: name -> the message's static object (its vtable, its number at +0x0C), as `troc63.py` reads it;
2. the old vtable's slots 0..5 -> the functions -> `fmap.pair()` -> the same functions in the new exe;
3. new exe: every static object built the same way (`lea reg, [vtable]; mov [object], reg`; 1,533 of them in the
   data sections 0x57F6000..0x7743000) -> its vtable's slots;
4. a new object whose vtable holds a paired function in the same slot is the same message.

Result (`troc_3850_4014.csv`: name, old number, new number, votes, runner-up): **1,114 of 1,193 found, each by ONE
vote** (only the handler in one slot is the message's own; the other slots are shared), 4 new numbers given to
two names, 79 not found (their handler was not paired by fmap, or sits in the protection: ActorLoadDataAck and
MoveFieldCompleteReq are among them). So the table is a strong first draft, not a finished map. To finish it:

- the 79: pair their handlers by hand (`fmap.addr`, `fuzzy.py`), or use the order: the static objects are laid
  probably laid out in the same order in both builds (a guess, not checked), so an unknown one would sit between
  two known neighbours;
- check the whole table the way 3840's was checked: `opmap.py` / `optests.py` against a recorded session, and the
  mod's own start-up self-checks (each feature refuses to switch on when its bytes do not match).

The same trick (old vtable -> its functions -> fmap -> the new vtable that holds them) replaces every other
lookup by class name.

## How to do the port

Follow `port-3840.md` step by step (it is the recipe for a renumbering port); `port-3850.md` shows the small
variant and lists the steps that were once forgotten. In short:

1. `python tools/native-port/make_port4014.py` (done; makes `build/port4014` from `build/port3850`'s tools), then
   make `p86.py` / `p86_hand.py` from `p85.py` the way `make_port3850.py` makes `p85.py` (new limits: CODE_HI
   0x57F6000; the protection starts at 0x790D000; note that data now lies BETWEEN them in several sections).
2. Message numbers first (above), then `op84.py`-style rewriting of every number in both trees and in the unit
   tests' map (`native-base/tests/opmap_2976.h`).
3. `p86 scan / judge / apply / heads / inline`, `pins`, `stubbytes`, `body73`, `tests`, `layer_table`, `kit`.
   Last time: 680 literals in 66 native files, 66 in 11 layer files, 39 in the tests.
4. `structdiff.py` and `dispsurvey.py` for moved struct fields before trusting any offset.
5. The build stamps (the mod refuses any exe it was not ported to: that is what keeps players safe today), then
   `fresh` from the checklist until it has no refusals, then the whole checklist.

## What the final build does on 4014

Checked on 2026-12-11 (run pp89: the final package as a real install on 1.0.0.4014, started and held at the title
for four minutes). The layer logs "Co-op+ is off: this mod was made for game version 1.0.0.3850, not 1.0.0.4014.
The game runs normally; update Co-op+ to play together." and the base logs "Game reader DISABLED: unsupported game
build". No error line, no crash; the game reached its title screen; no Co-op menu (as intended); the player's
saves were unchanged and the install was put back 5 of 5. So players on the new patch get the plain game.

The measuring tools (`troc86.py`, the patched `troc63.py`, `troc_3850_4014.csv`) are in
`tools/native-port/port4014/`; the rest of the folder is made by `make_port4014.py` from `build/port3850`, which
you get by running the earlier make_port scripts in order (see `tools/native-port/README.md`).
