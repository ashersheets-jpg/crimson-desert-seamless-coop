# Port 1.0.0.3732 -> 1.0.0.3840: the hand part (read this first)

Crimson Desert updated on 2026-11-26 from 1.0.0.3732 to 1.0.0.3840. Our mod has two C++ trees with hard-coded game
addresses (RVAs, image base 0x140000000):
- the native base: C:/Users/asher/CrimsonDesert-SeamlessCoop/upstream/cdmp-native/src (its own git repo)
- the Co-op+ layer: C:/Users/asher/CrimsonDesert-SeamlessCoop/upstream/cd-coop-3446/src (in the outer git repo)
Both exes: C:/Users/asher/CrimsonDesert-SeamlessCoop/build/exe-archive/CrimsonDesert-1.0.0.3732.exe and -3840.exe.

DONE already (committed): message numbers (all 3840 now), every address the automatic map placed safely (those
literals in the source are 3840 values NOW), and byte patterns whose instructions are the same (re-read). What is
LEFT, per source file, is in these lists (all in C:/Users/asher/CrimsonDesert-SeamlessCoop/build/port3840):
- judge_native.txt / judge_layer.txt: literals with no safe mapping. The SOURCE STILL HOLDS THEIR 3732 VALUE.
  Columns: verdict, old value, a guess or None, the first source place, the mapper's details.
- thunk_native.txt: for those, the votes of their callers (E8/E9 calls mapped to 3840).
- heads_native.txt / heads_layer.txt: "SHAPE" = a byte array whose instructions changed at the mapped address (the
  source keeps the OLD bytes, so the hook refuses); "NOT FOUND near a mapped address" = arrays not tied to a mapped
  address (many belong to the base author's 2976-era code that was never ported: ignore those unless your file's
  feature uses them on 3732).
- midsites_native.txt / midsites_layer.txt: mid-function sites (hooks, patches, return addresses) whose instruction
  windows differ ("==" blocks, old | new, "!!" marks the differing rows; ">" the site itself).
- stackdiff_native.txt / stackdiff_layer.txt: stack slots and registers at our hook sites that moved.
- structdiff_native.txt / structdiff_layer.txt: struct field displacements that moved in the game functions each file
  uses, and the file's lines holding an old displacement. NOISY (it also flags bytes inside byte arrays): only real
  field offsets the code reads or writes matter.
The original (3732) source is at native commit 59548d2 and outer commit 2317f92:
  git -C upstream/cdmp-native show 59548d2:src/<path>      git -C <outer root> show 2317f92:upstream/cd-coop-3446/src/<path>

Tools (python, run with the working directory build/port3840; capstone + numpy are installed):
- portmap.py: `import portmap as p`; p.OLD / p.NEW images; p.OLD.insns(rva, nbytes) -> capstone instructions;
  p.OLD.rd(rva, n) -> bytes; p.pattern(img, rva, length) -> (regex with relative operands masked, byte count);
  p.code(old) -> (new, hits, runner-up); p.data(old_global) -> (new, votes, sites).
- fmap.py: `import fmap`; fmap.addr(old) -> (new, how); fmap.func(old) -> index i into fmap.A (old (begin, end));
  fmap.PAIRS[i] -> index into fmap.B (new (begin, end)); fmap.pair(old); fmap.target(fn) / fmap.callee(fn): a moved or
  rewritten function through what its callers call now; fmap.data(g); fmap.text_len(img, at, n) / shape_len.
- thunk73.py <old hex> ...: confirms a stub / leaf function through its callers' mapped calls.
- pairdiff.py <old hex>: the old and new function listings side by side. look.py, rtti_vt.py (vtables by RTTI name),
  vtname.py, stubs.py, dcalls.py may help (read their docstrings).
The two builds keep functions in order; a function that grew still has its old code in order with insertions.

Rules:
1. Never guess. Each new value needs evidence: for a function entry, the paired function's prologue compared and,
   when possible, its callers (thunk73) or a vtable slot; for a mid-function site, at least 8 masked instructions
   around it that match (the same registers and fields), or the k-th call to the same (mapped) callee; for a data
   global, two or more code references that agree. Say how sure you are (high / medium / low).
2. For a hook site, also give: the new byte array (the source's head bytes next to it), and whether the registers and
   stack slots its handler reads (ctx.rXX, ctx.rsp + N, ctx.rbp + N, read in the handler's code) are the same in 3840;
   if they moved, the new ones.
3. For struct field constants your files use (structdiff): confirm or reject each with the aligned instructions; give
   the new value.
4. If you cannot place something with confidence, say so, and what the feature loses (most hooks check their bytes
   and refuse, which is safe; a CALL to an unchecked address or a raw read is not safe: flag those).
5. Read only. Do NOT edit any source file, do NOT run git commands that change anything, do NOT build, do NOT start
   the game. Write your findings to build/port3840/hand/<your group>.md (scratch scripts may go in
   build/port3840/hand/<your group>/). Use absolute paths.

Output: one table per file:
| file:line | name | 3732 | 3840 | kind | evidence | confidence |
then, for each byte array, the full new array text as it should read in the source, then a short list of anything
left open with its impact. Keep it factual and compact; the person applying it will check every high-impact row.
