#!/bin/bash
# The release checklist's runner (docs/tests/RELEASE-CHECKLIST.md). One step per call, so no call runs longer than
# one game session and every step's screenshots can be looked at before the next one starts:
#
#   bash tools/prepost.sh TAG "<package folder>" STEP        STEP = static | real | fresh | xess | fsr | display |
#                                                                   lowsave | chest | revive | loot | crime | leave | shop | farfight | farfight2 | newsave | solostart | mounts | mountfight | nosave |
#                                                                   retry | stuck | mismatch | hostrevive | lagrun | door | armwrest | versus |
#                                                                   summary
#
# TAG names the run (pp1 ...): the test names are TAG-STEP, the report is build/native/prepost-TAG.txt.
# A step appends its checks (PASS / FAIL / INFO lines) to the report. "summary" prints the report and the totals.
# The game steps use the test harness in build/native (two copies on this PC, sandbox saves, the player's install
# put back afterwards); they refuse to start while Crimson Desert runs. Nothing here posts or publishes anything.
ROOT=/c/Users/asher/CrimsonDesert-SeamlessCoop
N=$ROOT/build/native
TAG=${1:?tag}; PKG=${2:?package folder}; STEP=${3:?step}
case "$PKG" in /*|[A-Za-z]:*) ;; *) PKG="$ROOT/$PKG" ;; esac
MOD="$PKG/mod"; MODW=$(cygpath -w "$MOD")
R=$N/prepost-$TAG.txt
NAME=$TAG-$STEP
SCAN='C:\Users\asher\CrimsonDesert-SeamlessCoop\build\native\scan'

say()  { echo "$1" >> "$R"; }
ok()   { say "  PASS  $1"; }
bad()  { say "  FAIL  $1"; }
info() { say "  INFO  $1"; }
has()    { if grep -qE -- "$2" "$1" 2>/dev/null; then ok "$3"; else bad "$3   [no /$2/ in $(basename "$1")]"; fi; }
hasnot() { if grep -qE -- "$2" "$1" 2>/dev/null; then bad "$3   [$(grep -cE -- "$2" "$1") x /$2/ in $(basename "$1")]"; else ok "$3"; fi; }
# the number after WORD in the LAST line matching PAT
lastnum() { grep -E -- "$2" "$1" 2>/dev/null | tail -1 | sed -n "s/.*$3 \([0-9][0-9]*\).*/\1/p"; }
atleast() { local v; v=$(lastnum "$1" "$2" "$3"); if [ -n "$v" ] && [ "$v" -ge "$4" ]; then ok "$5 ($3 $v)"; else bad "$5 ($3 '${v:-none}', wanted >= $4)   [$(basename "$1")]"; fi; }

# The joined player's character key in this run. The server hands it out: usually 0xA0100066, but pp44-loot
# (2026-11-22) had 0xA0100067 and its working share failed a check that named 66. Read from the host's native log
# (the C2 identity line); the usual key when the log has none yet.
jkey() {
  local k; k=$(grep -m1 -oE "user 2 status of character 0xA01000[0-9A-F]{2}" "$N/$NAME.host.log" 2>/dev/null | grep -oE "0xA01000[0-9A-F]{2}")
  echo "${k:-0xA0100066}"
}

# Lines per minute of a log (first to last "[HH:MM:SS" stamp). More than $3 a minute is a FAIL: a player's log must
# not grow by a line or two every second for hours (2026-11-11: the mod's own once-a-second request did that).
growth() {  # log, who, limit per minute
  local f=$1 a b n
  [ -s "$f" ] || return
  a=$(grep -m1 -oE "^\[[0-9]{2}:[0-9]{2}:[0-9]{2}" "$f" | tr -d '['); b=$(grep -oE "^\[[0-9]{2}:[0-9]{2}:[0-9]{2}" "$f" | tail -1 | tr -d '[')
  # Not the loot probe's own lines (a dev key the loot step switches on). Not the base's two diagnostics that are
  # capped per SESSION either (horse: 400 lines + its summaries; stage creation: 300): in a 7-minute test they are
  # up to 100 lines a minute that an evening does not have, and they put the busiest step at 386-434 against 420
  # (pp11-farfight2 failed on 434 with nothing wrong). Their caps are checked below; the limit for the rest came
  # down from 420 to 380 (seen without them: 214-346 in the steps, 319 over the 35-minute soak).
  # 2026-11-21 (pp43-crime): ByJunter's per-NPC activation diagnostics ("NpcActivation [...]") are capped per kind
  # (40 lines, then every 25th: user2_stages.cpp npc_probe_drain), so a burst of NPCs given to the friend's game at
  # once (464 lines in one step) is left out like the other capped diagnostics.
  # 2026-12-03 (pp79-newsavec, 411 a minute: story scenes together, on by default since 0ecc9ea9, adds a burst at
  # the guest's join): the story gate's research lines (probes 150 + 200, prepared 80 per manager), the story
  # doubles' per-NPC lines (the first 40 a run, then every 50th) and user 2's [element] lines (the first 200 a
  # session) are capped per session too: left out here, their caps checked below.
  n=$(grep -vcE "Lootr probe|HorseDiag |User2Stages \[create\]|NpcActivation \[|StoryGate \[(probe|prepared)\]|StoryDouble: (NPC|the host's NPC) 0x|User2Stages \[element\]" "$f")
  local sa=$((10#${a:0:2}*3600 + 10#${a:3:2}*60 + 10#${a:6:2})) sb=$((10#${b:0:2}*3600 + 10#${b:3:2}*60 + 10#${b:6:2}))
  # pp39-lowsave (2026-11-20, 23:54:51 -> 00:00:23): a log that runs past midnight gave a negative span, clamped to
  # 60 s, so 5.5 minutes of lines counted as one minute (8 fails, the real rate 280 a minute). Over midnight: + 24 h.
  local secs=$((sb - sa)); [ $secs -lt 0 ] && secs=$((secs + 86400)); [ $secs -lt 60 ] && secs=60
  local per=$((n * 60 / secs))
  # the single most repeated line (numbers and addresses blanked): more than 30 a minute = something logs every
  # second or two for the whole session
  local top cnt
  # (not the base's horse diagnostics: capped at 400 lines a session by its own counter, horse_diag.cpp kMaxLines;
  # not its stage-creation lines: capped at 300 a session since pp7, user2_stages.cpp kMaxCreateLines, checked below)
  # (not the loot probe either: the loot step switches it on for the test, pp28-loot had the host's own
  # ChangeAIStateReq at 32 a minute in it; the growth count above leaves it out for the same reason)
  top=$(grep -v "HorseDiag \|User2Stages \[create\]\|Lootr probe" "$f" | cut -c29- | sed -E 's/0x[0-9A-Fa-f]+/N/g; s/[0-9]+/N/g' | cut -c1-60 | sort | uniq -c | sort -rn | head -1)
  cnt=$(echo "$top" | awk '{print $1}')
  local tper=$(( ${cnt:-0} * 60 / secs ))
  [ $tper -le 30 ] && ok "$2: no line repeats more than 30 times a minute (the most repeated: $tper a minute)" || bad "$2: one line repeats $tper times a minute: $(echo "$top" | cut -c1-90)"
  local cr=$(grep -c "User2Stages \[create\]" "$f")
  [ $cr -le 301 ] && ok "$2: the stage-creation diagnostic is capped ($cr lines, at most 301)" || bad "$2: $cr stage-creation diagnostic lines (the cap is 300)"
  local hd=$(grep -c "HorseDiag " "$f")
  [ $hd -le 520 ] && ok "$2: the horse diagnostic is capped ($hd lines, at most 520)" || bad "$2: $hd horse diagnostic lines (its cap is 400 and its summaries)"
  local sg=$(grep -cE "StoryGate \[(probe|prepared)\]" "$f")
  [ $sg -le 520 ] && ok "$2: the story gate's research lines are capped ($sg lines, at most 520)" || bad "$2: $sg story gate research lines (its caps: probes 150 + 200, prepared 80 per manager)"
  local sd=$(grep -cE "StoryDouble: (NPC|the host's NPC) 0x" "$f")
  [ $sd -le 120 ] && ok "$2: the story doubles' per-NPC lines are capped ($sd lines, at most 120)" || bad "$2: $sd story double per-NPC lines (its cap: the first 40 a run, then every 50th)"
  local el=$(grep -c "User2Stages \[element\]" "$f")
  [ $el -le 201 ] && ok "$2: user 2's [element] lines are capped ($el lines, at most 201)" || bad "$2: $el [element] lines of user 2's manager (the cap is 200)"
  [ $per -le $3 ] && ok "$2: log growth $per lines a minute without the capped diagnostics ($n lines in $((secs / 60)) min, limit $3)" || bad "$2: log growth $per lines a minute without the capped diagnostics ($n lines in $((secs / 60)) min, limit $3)"
}
# Nothing may record packets to disk in a player's game: the base's log must say so, and no capture of this run may
# be larger than 64 KB.
no_recording() {  # native log, who
  hasnot "$1" "recording through a disk queue" "$2: packets are not recorded to disk"
}

head_step() { say ""; say "== $STEP ($NAME) $(date '+%Y-%m-%d %H:%M') : $1"; }
slow_loops() {  # native log, who: the network loop's "> 250 ms" warnings (2026-11-24: Borque's town session and
  # pp53-armwrest had 196 of them, up to 1.1 s each, and every step passed; a step that expects more sets SLOW_LOOPS)
  local n; n=$(grep -c "Net: one loop took" "$1" 2>/dev/null)
  if [ "${n:-0}" -le "${SLOW_LOOPS:-10}" ]; then ok "$2: the network loop was slow (> 250 ms) ${n:-0} time(s), at most ${SLOW_LOOPS:-10}"
  else bad "$2: the network loop was slow (> 250 ms) $n times, more than ${SLOW_LOOPS:-10}   [Net: one loop took, $(basename "$1")]"; fi
}

overlay_checks() {  # layer log, who
  has    "$1" "Overlay ready"            "$2: overlay ready"
  hasnot "$1" "Overlay disabled"         "$2: overlay never disabled"
  atleast "$1" "Overlay: installed true" "drawn" 100 "$2: overlay draws"
  hasnot "$1" "\] ERR "                  "$2: no error line in the layer log"
  # No step opens the game's photo mode: the overlay must never hide for it (pp26: a false photo-mode id hid it in
  # every step, at loading, after cutscenes and when the friend arrived).
  hasnot "$1" "Hud: the game's Photo Mode opened" "$2: the overlay never hid for photo mode (no step opens it)"
  # Warnings. "Crash log: exception ... at cdmp.asi+0x..." lines are first-chance exceptions; the base's own guarded
  # reads raise some on purpose and catch them (fast_read, guest_seq_route's rd). Each faulting address is named from
  # the build's .pdb (tools/symaddr.py): a known guarded read is INFO, anything else is a FAIL to look into.
  local addrs; addrs=$(grep "Crash log: exception" "$1" 2>/dev/null | sed -n 's/.*exception 0x[0-9A-F]* at \([A-Za-z0-9_.]*+0x[0-9A-F]*\).*/\1/p' | sort -u)
  local a known=0
  for a in $addrs; do
    local m=${a%%+*} o=${a##*+} img="" fn
    [ "$m" = "cdmp.asi" ] && img=$ROOT/upstream/cdmp-native/build/bin/RelWithDebInfo/cdmp.asi
    [ "$m" = "coopplus.asi" ] && img=$ROOT/upstream/cd-coop-3446/build-native-layer/bin/RelWithDebInfo/coopplus.asi
    fn=$([ -n "$img" ] && python $ROOT/tools/symaddr.py "$img" $o 2>/dev/null | cut -d' ' -f3- | tr -d '\r')
    case "$fn" in
      *fast_read*|*guest_seq_route.cpp*|*safe_memory*) known=$((known+1)) ;;
      # No "[src...:line]": dbghelp found no .pdb of THIS build beside the DLL and gave an export name (2026-11-22,
      # pp44 lagrun after a DLL swap). Name it with the package's symbols zip (build/native/dllswap.sh put does).
      *"["*) bad "$2: first-chance exception at $a = $fn (not a known guarded read)" ;;
      ?*) bad "$2: first-chance exception at $a: the .pdb beside the build tree's $m is not this build's (export name only: $fn); name it with the package's symbols zip" ;;
      *) bad "$2: first-chance exception at $a = ${fn:-unknown code} (not a known guarded read)" ;;
    esac
  done
  [ $known -gt 0 ] && info "$2: $known first-chance exception site(s), all the base's own guarded reads (caught by design)"
  local w; w=$(grep "\] WRN " "$1" 2>/dev/null | grep -vc "Crash log: exception")
  [ "${w:-0}" -gt 0 ] && { info "$2: $w other warning line(s) in the layer log:"; grep "\] WRN " "$1" | grep -v "Crash log: exception" | cut -d']' -f3- | cut -c1-150 | sort | uniq -c | sort -rn | head -6 | sed 's/^/          /' >> "$R"; }
}

# The native log's ERR lines outside the known set, one per line (nothing = clean). Known: the harness's own sandbox
# copy, three far-world hooks not ported to this game build, the guest's guarded reads, and the hook library's
# trapped thread. That last one is ONE event with three address forms: while a hook is written, the page of the
# patched bytes and the page of its trampoline are read/write for an instant; a thread running there gets an execute
# fault (kind 0x8) and is retried by the library. Forms: a system DLL's page (at 0x7FF...), the trampoline pages
# right below the exe (at 0x13FFE.... / 0x13FFF....), and the game's own page that is being patched (at exe+0x...;
# 13 logs since tcB69, always the UI time scale hook's page). The exe form is only known when one of the five lines
# before or after it (the fault is logged at once, the hook's own line when it is in) names a hook in the same
# 4 KB page: an execute fault in game code with no hook being written is real.
unknown_errs() {  # native log ($ERR_ALLOW: an error kind a step allows for itself, as $WRN_ALLOW)
  awk -v EXTRA="${ERR_ALLOW:-^this never matches\$}" -v KNOWN='Session2 save redirect: (cannot copy|CDMP_SANDBOX_ADD)|User2Stages: [DSF], .* REFUSED, not hooked|GuestXVeto: unsupported game build|GuestS3 first-chance AV at cdmp.asi|GuestS3 first-chance AV at 0x(7FF|13FF[EF])[0-9A-F]+ kind 0x8' '
    { L[NR] = $0 }
    END {
      for (n = 1; n <= NR; n++) {
        line = L[n]
        if (line !~ /\] ERR /) continue
        known = (line ~ KNOWN) || (line ~ EXTRA)
        if (!known && match(line, /GuestS3 first-chance AV at exe\+0x([0-9A-F]+) kind 0x8/, m) && length(m[1]) > 3) {
          page = "exe\\+0x" substr(m[1], 1, length(m[1]) - 3) "[0-9A-F][0-9A-F][0-9A-F]([^0-9A-F]|$)"
          for (k = n - 5; k <= n + 5; k++)
            if (k >= 1 && k <= NR && k != n && L[k] !~ /\] ERR / && L[k] ~ /hook/ && L[k] ~ page) known = 1
        }
        if (!known) print line
      }
    }
  ' "$1" 2>/dev/null
}
# Warning kinds (tools/wrn-kinds.sh) that tools/known-warnings.txt does not list. A new warning in a run that passes
# is a finding: the overlay watcher's false trigger sat in a passing step's log for three hours (2026-11-12).
# $WRN_ALLOW: a pattern a step allows for itself (latehook: the watcher's own line). [dev] lines are test switches.
new_wrn() {  # who, logs...
  local who=$1; shift
  local n; n=$(bash "$N/../../tools/wrn-kinds.sh" "$@" | grep -v '\[dev\]' | grep -vE "${WRN_ALLOW:-^this never matches$}" | sort -u |
               grep -vxFf <(tr -d '\r' < "$N/../../tools/known-warnings.txt" | sed -n 's/ ## .*//p'))
  if [ -z "$n" ]; then ok "$who: no warning kind that has not been seen before"
  else bad "$who: warning kind(s) never seen before (look, then add to tools/known-warnings.txt with the reason):"; echo "$n" | head -6 | sed 's/^/          /' >> "$R"; fi
}
two_player_checks() {  # [round]: "2" = the harness's second round of restarts (-SecondRound)
  local O=$N/$NAME.out T=${1:-}
  has "$O" "^host in the shared world$T: True"   "host reached the shared world${T:+ (round $T)}"
  has "$O" "^guest in the shared world$T: True"  "guest reached the shared world${T:+ (round $T)}"
  has "$O" "^host alive=True guest alive=True" "both games still running at the end"
  has "$O" "^SAVES OK"                         "the player's saves untouched (SAVES OK)"
  has "$O" "user install restored: 5/5 OK"     "the player's install put back (5/5)"
  for r in host guest; do
    local L=$N/$NAME.coopplus.$r.log
    overlay_checks "$L" "$r"
    atleast "$L" "Net: connected" "remote states" 100 "$r: linked to the friend"
    hasnot "$L" "Prologue: we are in the prologue" "$r: no solo-prologue hold"
    hasnot "$L" "shared loot is ON but"            "$r: no misleading loot warning"
    # ("first-chance AV at 0x7FF... kind 0x8" = a thread ran into a system DLL's page in the instant a hook was being
    # written into it; the hook library traps such threads on purpose and lets them go on. Seen since tc51.
    # "at 0x13FFE.... / 0x13FFF.... kind 0x8" is the same event in the hook library's own trampoline pages right
    # below the exe: safetyhook's trap_threads makes the 'to' page read/write too while it writes a hook, a thread
    # running an earlier hook's trampoline there faults and is retried. 10 logs since tc29, the game went on in all.)
    # native log errors: the known ones (the harness's own sandbox copy, three far-world hooks not ported to this
    # game build, the guest's guarded reads) are counted; any other is a FAIL.
    no_recording $N/$NAME.$r.log "$r"
    slow_loops $N/$NAME.$r.log "$r"
    growth $N/$NAME.$r.log "$r native" ${NATIVE_GROWTH:-380}  # a step in a busy town sets NATIVE_GROWTH (as shop's 480)
    growth "$L" "$r layer" 240
    new_wrn "$r" "$L" $N/$NAME.coopplus.$r.before.log $N/$NAME.$r.log
    local e; e=$(unknown_errs $N/$NAME.$r.log | grep -c .)
    [ "${e:-0}" -eq 0 ] && ok "$r: native log: no error line outside the known set" || { bad "$r: native log: $e unknown error line(s):"; unknown_errs $N/$NAME.$r.log | cut -d']' -f3- | cut -c1-170 | sort | uniq -c | head -5 | sed 's/^/          /' >> "$R"; }
  done
  # 2026-12-03 (cs153q-cs153t): the on-demand tug of war -- each player's client removed (2444) the world objects the
  # other's client had made (trees, windows, a fishing spot's summoner) and the server obeyed, ~every 20 s once both
  # were near. Native ondemand_owner=1 (the host, a release default since adc8a61) keeps each object's maker and skips
  # the other client's removal. The ON line says "NOT checked (its hook refused)" instead of "is skipped" when its key
  # hook failed. The summary comes every 60 s while there is activity; pp81: in all 28 steps that reach the world.
  local HN=$N/$NAME.host.log
  has "$HN" "OnDemandOwner ON \(ondemand_owner=1\).* is skipped" "host: the on-demand owner rule is on (ondemand_owner=1)"
  hasnot "$HN" "OnDemandOwner.*(not the game build|not the expected one|its hook refused|no owners without)" "host: the on-demand owner rule installed whole"
  local os; os=$(grep -h "OnDemandOwner summary" "$HN" 2>/dev/null | tail -1)
  if [ -n "$os" ]; then
    echo "$os" | grep -qE "calls on another thread 0([^0-9]|$)" && ok "host: on-demand owner: every call on the server's thread" || bad "host: on-demand owner: calls on another thread   [$(echo "$os" | grep -o 'calls on another thread [0-9]*')]"
    echo "$os" | grep -qE "odd Acks 0 bad 0 cut 0 not a player 0([^0-9]|$)" && ok "host: on-demand owner: every Ack read whole" || bad "host: on-demand owner: odd, unread or cut Acks   [$(echo "$os" | grep -o 'odd Acks.*not a player [0-9]*')]"
    info "on-demand owner: $(echo "$os" | grep -oE 'unspawn keys [0-9]+.*user 2 [0-9]+\)' | cut -c1-200)"
  else
    info "on-demand owner: no summary line (no on-demand activity, or the step ended within its first minute)"
  fi
  info "screenshots to LOOK AT: $(cd $N/shots && ls $NAME-*.png 2>/dev/null | tr '\n' ' ')"
}

run2() {  # the two-copy harness with $1 = PSARGS   (JUDGE_ONLY=1: no game, the checks again on the files of the last run)
  [ -n "$JUDGE_ONLY" ] && { say "  (checks run again on the existing files, no game run)"; return; }
  tasklist | grep -qi CrimsonDesert.exe && { say "  FAIL  Crimson Desert is running: step not started"; echo "GAME RUNNING"; exit 1; }
  say "  args: $1"
  ( cd $N && PSARGS="$1" bash run_keep.sh $NAME > /dev/null 2>&1 )
}

camp_scripts() {  # the bandit camp's fight scripts (crime, leave): each step starts from the dock again
  # 2026-11-21 (pp43-crime): "tpnear 30" measures from where the player stands, so stepping from bandit to bandit
  # walked the joined player out of the camp to Serkis Estate's people 122 m off (it fought them, got a bounty and was
  # downed, and ~40 of the estate's NPCs went to its game at once). Each step now goes back to the dock first, so the
  # nearest living person is one of the camp's (its bandits are all within 30 m of the dock); with none left the
  # player waits at the dock ("no living person within 30 m").
  { echo "tp -10243 546 -3955"; echo "wait 3000"
    for i in $(seq 1 20); do echo "tp -10243 546 -3955"; echo "wait 500"; echo "tpnear 30 0"; echo "wait 5500"; done
  } > $N/scan/crime_guest_near.txt
  { for i in 1 2 3 4; do echo "wait 10000"; done; echo "tp -10239 546 -3957"; echo "wait 3000"; echo "wait 5000"
    for i in $(seq 1 10); do echo "tp -10239 546 -3957"; echo "wait 500"; echo "tpnear 30 1"; echo "wait 4500"; done
  } > $N/scan/crime_host_near.txt
}

kit_scripts() {  # the loose dev scripts the steps read (2026-11-22: written here; build/ is git-ignored)
  printf 'tp -10344.4 535.9 -3991.8\nwait 3000\n' > $N/scan/tp_chest4_host.txt
  printf 'tp -10338 537.4 -3982\nwait 10000\nwait 10000\nwait 10000\nwait 9000\ntp -10343.4 535.9 -3989.6\nwait 3000\n' \
    > $N/scan/chest_far_guest.txt
  printf 'tp -10343.4 535.9 -3989.6\nwait 10000\nwait 10000\nwait 8000\nkillfriend\nwait 3000\n' \
    > $N/scan/host_kills_guest.txt
  printf 'tp -10243 546 -3955\nwait 3000\n' > $N/scan/tp_dock_guest.txt
  printf 'tp -10239 546 -3957\nwait 9000\nnpcs 40\nwait 9000\nnpcs 40\nwait 8000\nnpcs 40\ntp -10344.4 535.9 -3991.8\nwait 5000\nnpcs 30\n' \
    > $N/scan/ff_host_lure.txt
  { echo "tp -10243 546 -3955"; echo "wait 3000"; echo "npcs 40"
    for i in $(seq 1 12); do echo "wait 9000"; echo "npcs 40"; done; } > $N/scan/ff_guest_watch40.txt
}

FLOW_G="w:3000_shot:$NAME-g0_k:ESC:120_w:3000_shot:$NAME-g1_k:ESC:120_w:1500"
FLOW_H="w:500_shot:$NAME-h0"
BASE="-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant coop-test-bandits"

mkdir -p $N/scan; kit_scripts
case $STEP in
static)
  # The report starts here only when it holds no step yet (pp60 ran four steps before static: ": > $R" wiped them).
  grep -q '^== ' "$R" 2>/dev/null || : > "$R"; say "RELEASE CHECKLIST RUN $TAG   package: $(basename "$PKG")"
  head_step "the package itself (no game)"
  [ -f "$PKG.zip" ] && ok "zip exists ($(du -h "$PKG.zip" | cut -f1))" || bad "zip missing: $PKG.zip"
  a=$(sha256sum "$MOD/cdmp.asi" | cut -c1-64); b=$(sha256sum $ROOT/upstream/cdmp-native/build/bin/RelWithDebInfo/cdmp.asi | cut -c1-64)
  [ "$a" = "$b" ] && ok "package cdmp.asi = the native build the harness tests" || bad "package cdmp.asi differs from the native build output (the game steps would test another file)"
  a=$(sha256sum "$MOD/coopplus.asi" | cut -c1-64); b=$(sha256sum $ROOT/upstream/cd-coop-3446/build-native-layer/bin/RelWithDebInfo/coopplus.asi | cut -c1-64)
  [ "$a" = "$b" ] && ok "package coopplus.asi = the layer build the harness tests" || bad "package coopplus.asi differs from the layer build output"
  ini=$(iconv -f UTF-16LE -t UTF-8 "$MOD/coopplus.ini")
  echo "$ini" | grep -q "^\[dev\]" && bad "package coopplus.ini has a [dev] section" || ok "package coopplus.ini: no [dev] section"
  echo "$ini" | grep -qE "^(onboarded|experimental_asked)=" && bad "package coopplus.ini carries first-launch marks" || ok "package coopplus.ini: a first-time player's (no first-launch marks)"
  echo "$ini" | grep -q "^transport=steam" && ok "package coopplus.ini: transport=steam" || bad "package coopplus.ini: transport is not steam"
  t=$($ROOT/upstream/cd-coop-3446/build-native-layer/bin/RelWithDebInfo/cdmp_tests.exe 2>&1 | tail -1 | tr -d '\r')
  [ "$t" = "All tests passed" ] && ok "layer unit tests: $t" || bad "layer unit tests: $t"
  # native unit tests: since 2026-12-04 ALL pass (the old fixtures were brought to 3850's layouts; the baseline file
  # is empty, so any failure is a finding). Before: 31, then 14 carried fixtures of an older game version (docs/tests/
  # native-unit-baseline.txt, the same set since 2026-11-09); only a test OUTSIDE that list failing is a finding.
  ut_start=$(date '+%Y-%m-%d %H:%M:%S')
  nt=0; nnew=""; nav=""; for t in $ROOT/upstream/cdmp-native/build/bin/RelWithDebInfo/cdmp_tests*.exe; do
    b=$(basename "$t" .exe); nt=$((nt+1)); "$t" > /dev/null 2>&1 || { grep -qx "$b" $ROOT/docs/tests/native-unit-baseline.txt || { [ -f "$t" ] && nnew="$nnew $b" || nav="$nav $b"; }; }
  done 2>/dev/null
  # 2026-11-21 (pp42 / pp42b): Windows Defender's machine-learning heuristic ("Program:Win32/Wacapew.A!ml") quarantines
  # one of these test exes now and then while this step runs it (host_save 13:36, hooks_redirect 17:13; they redirect
  # save paths in temp folders). An exe that vanished is not a test result: named with Defender's detection (relink it
  # and run it by hand); one gone without a detection is a FAIL. This step never changes a security setting.
  for b in $nav; do
    d=$(powershell -NoProfile -Command "\$d = Get-MpThreatDetection -ErrorAction SilentlyContinue | Where-Object { (\$_.Resources -join ' ') -like '*$b.exe*' } | Sort-Object InitialDetectionTime -Descending | Select-Object -First 1; if (\$d) { \$d.InitialDetectionTime.ToString('yyyy-MM-dd HH:mm:ss') }" 2>/dev/null | tr -d '\r')
    [ -n "$d" ] && info "native unit test $b: its exe was QUARANTINED by Windows Defender at $d (a heuristic, not a test result): not run; relink and run it by hand" \
                || bad "native unit test $b: its exe vanished while this step ran (no antivirus detection found)"
  done
  # 2026-11-21 (pp43): Defender can also quarantine an exe WHILE it runs (hooks_redirect 22:08:43): the run fails, the
  # file is still there at the check. A failed test with a detection since this step began is the heuristic's too.
  nnew2=""; for b in $nnew; do
    d=$(powershell -NoProfile -Command "\$d = Get-MpThreatDetection -ErrorAction SilentlyContinue | Where-Object { (\$_.Resources -join ' ') -like '*$b.exe*' -and \$_.InitialDetectionTime -ge [datetime]'$ut_start' } | Sort-Object InitialDetectionTime -Descending | Select-Object -First 1; if (\$d) { \$d.InitialDetectionTime.ToString('yyyy-MM-dd HH:mm:ss') }" 2>/dev/null | tr -d '\r')
    if [ -n "$d" ]; then info "native unit test $b: QUARANTINED by Windows Defender at $d while it ran (a heuristic, not a test result): relink and run it by hand"; else nnew2="$nnew2 $b"; fi
  done
  nnew=$nnew2
  [ -z "$nnew" ] && ok "native unit tests: $nt run, no failure outside the known old list ($(wc -l < $ROOT/docs/tests/native-unit-baseline.txt) old-fixture tests)" || bad "native unit tests: NEW failures:$nnew"
  o=$(cd $ROOT && powershell -NoProfile -ExecutionPolicy Bypass -File tools/test-install-fake.ps1 -Zip "$(cygpath -w "$PKG.zip")" 2>&1 | tr -d '\r')
  echo "$o" | grep -q "All steps passed" && ok "install / uninstall / vanilla on a fake game folder: All steps passed" || { bad "test-install-fake: $(echo "$o" | tail -2 | tr '\n' ' ')"; }
  ( cd $ROOT && powershell -NoProfile -ExecutionPolicy Bypass -File tools/test-diagnose-redact.ps1 > /dev/null 2>&1 ) && ok "diagnose report: names and paths are redacted (test-diagnose-redact)" || bad "test-diagnose-redact failed"
  ( cd $ROOT/upstream/cdmp-native && [ -z "$(git status --porcelain -- src)" ] ) && ok "native source: committed (HEAD $(cd $ROOT/upstream/cdmp-native && git log --format=%h -1))" || bad "native source has uncommitted changes"
  ( cd $ROOT && [ -z "$(git status --porcelain -- upstream/cd-coop-3446/src kit tools)" ] ) && ok "layer / kit / tools: committed (HEAD $(cd $ROOT && git log --format=%h -1))" || bad "layer / kit / tools have uncommitted changes"
  ;;
real)
  head_step "the package as a REAL install on this PC, started as Steam starts it, held at the title"
  ( cd $N && bash realtitle.sh $NAME "$MOD" 60 > /dev/null 2>&1 )
  O=$N/$NAME.out
  has "$O" "user install restored: 5/5 OK" "the player's install put back (5/5)"
  has "$O" "^REAL SAVES UNCHANGED"          "the real save folder unchanged"
  overlay_checks "$N/$NAME.real.coopplus.log" "real install"
  has "$N/$NAME.real.coopplus.log" "Room: hosting" "real install: the Steam room opened (title Co-op menu can invite)"
  no_recording "$N/$NAME.real.cdmp.log" "real install (solo mode at the title)"
  has "$N/$NAME.real.cdmp.log" "not recording packets to disk" "real install: the base says it does not record"
  growth "$N/$NAME.real.cdmp.log" "real install native" 380
  info "screenshots to LOOK AT: $(cd $N/shots && ls $NAME-*.png 2>/dev/null | tr '\n' ' ')"
  ;;
fresh)
  head_step "two first-time players, the package's own settings, title -> shared world"
  run2 "$BASE -Hold 15 -GuestKeys $FLOW_G -HostKeys $FLOW_H"; two_player_checks ;;
xess)
  head_step "the same with Intel XeSS frame generation"
  run2 "$BASE -FrameGen -FrameGenMode Intel_XeSS_Frame_Generation -Upscale Intel_XeSS_3.0 -Hold 15 -GuestKeys $FLOW_G -HostKeys $FLOW_H"; two_player_checks
  has $N/$NAME.coopplus.host.log "frame generation \(XeSS-FG\): its swap chain class is hooked" "host: the XeSS-FG class is hooked" ;;
fsr)
  head_step "the same with AMD FSR frame generation (on this Nvidia card)"
  run2 "$BASE -FrameGen -FrameGenMode AMD_FSR_Frame_Generation -Hold 15 -GuestKeys $FLOW_G -HostKeys $FLOW_H"; two_player_checks
  has $N/$NAME.coopplus.host.log "frame generation \(FSR-FG\): its swap chain class is hooked" "host: the FSR-FG class is hooked" ;;
latehook)
  head_step "no frame through Streamline's class (as on a tester's AMD card): the watcher hooks the class a new swap chain gets, the menu draws"
  WRN_ALLOW='^Overlay: N batches of drawing commands in N s and no frame'
  run2 "$BASE -HostDev overlay_no_streamline=1 -GuestDev overlay_no_streamline=1 -WaitShots -Hold 15 -GuestKeys $FLOW_G -HostKeys $FLOW_H"; two_player_checks
  WRN_ALLOW=
  for r in host guest; do
    for f in $N/$NAME.coopplus.$r.before.log $N/$NAME.coopplus.$r.log; do
      has $f "overlay_no_streamline=1: Streamline's swap chain class is NOT hooked" "$r ($(basename $f | sed 's/.*coopplus.//')): Streamline's class was left unhooked (the test's premise)"
      has $f "batches of drawing commands in [0-9.]+ s and no frame through a hooked swap chain class" "$r: the watcher saw drawing without frames"
      has $f "that swap chain class is hooked: the overlay draws through it" "$r: the class a new swap chain gets was hooked"
      has $f "Overlay ready:" "$r: the overlay drew after that"
    done
  done
  info "seconds from the hooks to the late hook (host, co-op launch): $(grep -h 'Late init: game is up\|batches of drawing' $N/$NAME.coopplus.host.log | cut -c2-13 | tr '\n' ' ')"
  info "LOOK AT: $NAME-Wguest* (the waiting screen must be drawn on the guest), $NAME-L1-host-start-coop (the menu)" ;;
display)
  head_step "the player's own display mode and graphics, frame generation on, Steam lobby, title only"
  # 2026-11-22 (pp43 / pp44): the title-hold shots are of the whole screen and nothing brought the game forward, so
  # they showed whatever window was in front. -HostKeys makes the harness activate the game's window first (actpid);
  # the sequence only waits, nothing is pressed at the title.
  run2 "-CoopPlus -Lobby -Fresh -KeepDisplay -FrameGen -HostTransport steam -TitleHold 45 -HostKeys w:1500"
  O=$N/$NAME.out
  has "$O" "^SAVES OK" "the player's saves untouched (SAVES OK)"; has "$O" "user install restored: 5/5 OK" "the player's install put back (5/5)"
  overlay_checks "$N/$NAME.coopplus.host.log" "host"
  info "screenshots to LOOK AT: $(cd $N/shots && ls $NAME-*.png 2>/dev/null | tr '\n' ' ')" ;;
lowsave)
  head_step "a guest on a new save (1 mission done, its save 1.3 km away) joins the host"
  # the guest also opens its map (M): the new save's map must show what the HOST has explored (fog share)
  run2 "-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant newgame -GuestVariant newgame -Hold 15 -GuestKeys ${FLOW_G}_w:1500_k:M:120_w:4000_shot:$NAME-g2-map_k:ESC:120_w:1500 -HostKeys $FLOW_H"; two_player_checks
  has "$N/$NAME.host.log" "FogShare: the guest's map chunk [0-9]+ sent with the host's explored cells added \\([1-9][0-9]* bytes changed" "the new guest's map got the host's explored cells (fog share)"
  # What this step really is (pp4): the host's co-op world persists, so only the GUEST is on the new save, and that
  # save's place is 1.3 km from the host. The guest must be brought to the host's side by itself.
  L=$N/$NAME.coopplus.guest.log
  has "$L" "Co-op: joined: our save's place was [0-9]+ m from the host: moved to its side" "guest: started far away and was moved to the host's side"
  near=$(grep "Net: connected" "$L" | tail -1 | sed -n 's/.*last remote (\([-0-9.]*\), [-0-9.]*, \([-0-9.]*\)).*/\1 \2/p')
  mine=$(grep "Local: pos" "$L" | tail -1 | sed -n 's/.*pos (\([-0-9.]*\), [-0-9.]*, \([-0-9.]*\)).*/\1 \2/p')
  d=$(echo "$near $mine" | awk 'NF==4{printf "%d", sqrt(($1-$3)^2 + ($2-$4)^2)}')
  [ -n "$d" ] && [ "$d" -le 30 ] && ok "guest: $d m from the host at the end" || bad "guest: ${d:-?} m from the host at the end (wanted within 30 m)"
  has "$N/$NAME.coopplus.guest.log" "Teleport: [0-9]+ m: the game's own travel" "guest: the join's move was the game's own travel (not hops)"
  hasnot "$N/$NAME.coopplus.guest.log" "far travel did not take us there|back where we started" "guest: the travel took at the first try" ;;
stall)
  head_step "the host's server stops answering 25 s while a guest on a new save (1.3 km away) joins (Borque 25 Nov)"
  # The lowsave join with the host's ServerRunThread made to sleep 25 s at user 2's 2nd MoveFieldCompleteReq 2723 (its
  # move into the host's field, where Borque's host stalled; the milestone lines call it "2471", 2976's number) by the
  # TEST-ONLY [session2] dev_server_stall_ms. The guest's far travel to the host (~12 s after it is in the world) must
  # WAIT in the world (no 3074, no loading screen; a note), then go when the server answers, and arrive; the host's
  # stall lines must name the last item and carry stack samples. Its own warnings are allowed here (anywhere else they
  # are a finding).
  WRN_ALLOW='^(SessionN (inject|DEV)|Config: TEST ONLY|Teleport: (the host|the server is still|far travel under way))'
  G="w:3000_shot:$NAME-g0_w:5000_shot:$NAME-g1_w:5000_shot:$NAME-g2_w:5000_shot:$NAME-g3_w:8000_shot:$NAME-g4_w:10000_shot:$NAME-g5_w:8000_shot:$NAME-g6"
  run2 "-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant newgame -GuestVariant newgame -Hold 20 -HostNativeExtra dev_server_stall_ms=25000 -GuestKeys $G -HostKeys $FLOW_H"; two_player_checks
  WRN_ALLOW=
  H=$N/$NAME.host.log; L=$N/$NAME.coopplus.guest.log
  has "$H" "Session2 DEV \(test only\): ServerRunThread T[0-9]+ sleeps 25000 ms now, at user 2's #2 Req (2723|2156)" "host: the test stall ran (25 s at user 2's 2nd MoveFieldCompleteReq: 2723 on 3732, 2156 since 3840)"
  has "$H" "has not taken our buffers .*ServerRunThread's last item: user 2's (2723|2156) entered [0-9]+ ms ago" "host: the stall line names the last item (user 2's MoveFieldCompleteReq)"
  has "$H" "stall sample \(line 1 of this stall\): T[0-9]+ \(ServerRunThread\): rip .*returns: .*cdmp\+0x[0-9A-F]+ \[mod\]" "host: a stack sample of ServerRunThread, our sleep on it"
  hasnot "$H" "stall sample .*(sample failed|not sampled)" "host: every stall sample was taken"
  has "$L" "Teleport: the host says its server has not taken requests for [0-9]+ ms" "guest: the host told it of the stall"
  # cs127c: a trip asked right after the stall, while the guest's own move into the host's field (the stalled 2723) was
  # still completing, was undone by its game; the join now waits for the host's word that that load is done.
  has "$L" "Co-op: joined: the host's server is still finishing our own load: the trip to its side waits for it" "guest: the join's trip waited for its own load on the host's server"
  has "$L" "Co-op: joined: our own load is done on the host's server" "guest: ... and went when the host said it was done"
  has "$L" "Teleport: [0-9]+ m: the game's own travel" "guest: then the game's own travel"
  has "$L" "Teleport: far travel took [0-9.]+ s" "guest: the travel took"
  hasnot "$L" "far travel did not take us there|back where we started|the far travel is given up|the game's travel is asked for once more|still not done on the host's server after 90 s" "guest: no second request, no timeout, no give-up"
  near=$(grep "Net: connected" "$L" | tail -1 | sed -n 's/.*last remote (\([-0-9.]*\), [-0-9.]*, \([-0-9.]*\)).*/\1 \2/p')
  mine=$(grep "Local: pos" "$L" | tail -1 | sed -n 's/.*pos (\([-0-9.]*\), [-0-9.]*, \([-0-9.]*\)).*/\1 \2/p')
  d=$(echo "$near $mine" | awk 'NF==4{printf "%d", sqrt(($1-$3)^2 + ($2-$4)^2)}')
  [ -n "$d" ] && [ "$d" -le 30 ] && ok "guest: $d m from the host at the end" || bad "guest: ${d:-?} m from the host at the end (wanted within 30 m)" ;;
fall)
  head_step "a trip to the friend ends in the air (a place of the friend's story; Brycecco + Arcticwolf 25 Nov): the fall guard"
  # The lowsave flow (both on the newgame saves; the guest's own place 1.3 km from the host) with the TEST-ONLY [dev]
  # fall_guard_test=1 on the guest (no "the friend stands up there" check: here the host stands on the ground). The
  # guest's dev script, after the join's trip (90 s): back to its own place (far travel, ground); a far travel to a point
  # 150 m ABOVE the host (the game holds it in the air until its load is done, then it falls: the testers' Abyss island)
  # where the guard must take it back before it lands; the same point again (refused, a note); the ground beside the
  # host (allowed). Its own warnings are allowed here (anywhere else the guard's line is a finding).
  WRN_ALLOW='^(Config: TEST ONLY|Teleport: N m below the move)'
  { for i in $(seq 1 9); do echo "wait 10000"; done
    echo "tp -9836.4 669.2 -2702.0"; echo "wait 10000"; echo "wait 10000"
    echo "tp -10349.5 685.6 -3919.6"; echo "wait 10000"; echo "wait 10000"; echo "wait 10000"
    echo "tp -10349.5 685.6 -3919.6"; echo "wait 5000"
    echo "tp -10347.5 536.1 -3917.6"; echo "wait 10000"; echo "wait 10000"; } > $N/scan/fall_guest.txt
  G="w:3000_shot:$NAME-g0"; for i in $(seq 1 20); do G="${G}_w:9000_shot:$NAME-g$i"; done
  run2 "-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant newgame -GuestVariant newgame -Hold 10 -GuestDev fall_guard_test=1 -GuestScript $SCAN\\fall_guest.txt -GuestKeys $G -HostKeys $FLOW_H"; two_player_checks
  WRN_ALLOW=
  L=$N/$NAME.coopplus.guest.log
  has "$L" "Config: TEST ONLY \[dev\] fall_guard_test=1" "guest: the test switch is on (the friend check skipped)"
  has "$L" "Teleport: [0-9]+ m: the game's own travel \(field 0x[0-9A-F]+, to \(-10350, 686, -3920\)\)" "guest: the far travel to the point in the air"
  has "$L" "Teleport: [0-9]+ m below the move's goal \(-10350, 686, -3920\) and falling [0-9]+ m/s straight down.*back to where the move started \(-9836, 669, -2702\)" "guest: the fall guard took it back while it fell"
  has "$L" "Teleport: a move to \(-10350, 686, -3920\) is refused: [0-9]+ m from where our game had no ground" "guest: the same point again was refused"
  hasnot "$L" "Revive: our death notice|Revive: death [0-9]" "guest: never died (it did not land)"
  last=$(grep "Teleport: arrived" "$L" | tail -1)
  echo "$last" | grep -qE "arrived \(-1034[0-9], -39(1[0-9]|2[0-9])\)" && ok "guest: the last move (the ground beside the host) arrived" || bad "guest: the last arrival was not beside the host: ${last:-none}"
  # pp61: the lowest "Local: pos" height was the ground beside the host (535.56 m: the join and the last move), not
  # the fall. The guard's own line says how far below the point (686 m) it took the guest back: under 120 m = above
  # the ground (536 m), i.e. it never landed.
  drop=$(grep -o "Teleport: [0-9]* m below the move's goal (-10350, 686, -3920)" "$L" | head -1 | sed -n 's/Teleport: \([0-9]*\) m.*/\1/p')
  [ -n "$drop" ] && [ "$drop" -lt 120 ] && ok "guest: taken back $drop m below the point (the ground is 150 m below: it never landed)" || bad "guest: taken back ${drop:-?} m below the point (wanted under 120)"
  near=$(grep "Net: connected" "$L" | tail -1 | sed -n 's/.*last remote (\([-0-9.]*\), [-0-9.]*, \([-0-9.]*\)).*/\1 \2/p')
  mine=$(grep "Local: pos" "$L" | tail -1 | sed -n 's/.*pos (\([-0-9.]*\), [-0-9.]*, \([-0-9.]*\)).*/\1 \2/p')
  d=$(echo "$near $mine" | awk 'NF==4{printf "%d", sqrt(($1-$3)^2 + ($2-$4)^2)}')
  [ -n "$d" ] && [ "$d" -le 30 ] && ok "guest: $d m from the host at the end" || bad "guest: ${d:-?} m from the host at the end (wanted within 30 m)" ;;
chest)
  head_step "chest: the host opens it, the guest is away, comes back and gets its own share"
  A="w:800_shot:$NAME-h0_kd:E_w:2800_ku:E_w:3600_shot:$NAME-h1_w:10500"
  run2 "$BASE -Hold 10 -HostScript $SCAN\\tp_chest4_host.txt -GuestScript $SCAN\\chest_far_guest.txt -HostWalkTo -10347.8_-3991.8_-10347.8_-3991.8 -AfterWalkKeys $A"; two_player_checks
  H=$N/$NAME.host.log
  has "$H" "Lootr: chest 0x[0-9A-F]+ at .* opened by 0xA0100001: [0-9]+ item kind" "chest opened by the host, a share kept for the guest"
  has "$H" "the share waits for $(jkey)"                                        "the share waited while the guest was away"
  has "$H" "$(jkey) is there and got its own share .* its bag gained [1-9]"     "the guest got its share at the chest (bag grew)"
  has "$N/$NAME.coopplus.guest.log" "Your friend opened a chest"                   "the guest was told (notice)" ;;
revive)
  head_step "going down: death screen, input held, Q revive (the guest)"
  GA=""; for i in $(seq 1 60); do GA="${GA}click:L:90_w:900_"; done
  G="w:9000_shot:$NAME-g0_${GA}shot:$NAME-g1_kd:W_w:2500_ku:W_shot:$NAME-g2_k:Q:300_w:8000_shot:$NAME-g3_kd:W_w:1500_ku:W_w:500_shot:$NAME-g4"
  run2 "$BASE -Hold 10 -HostScript $SCAN\\host_kills_guest.txt -GuestScript $SCAN\\tp_dock_guest.txt -GuestKeys $G"; two_player_checks
  L=$N/$NAME.coopplus.guest.log
  has "$L" "Input: the game's own input held \(we are down\)" "guest: input held while down"
  has "$L" "our death notice goes to the client"              "guest: the death reaches the client (the character lies down)"
  has "$L" "game-over state is skipped"                       "guest: the game's own game-over state is skipped (HUD kept)"
  has "$L" "Revive: instant revive asked"                     "guest: Q asked for the instant revive"
  has "$L" "Revive: we are alive again"                       "guest: alive again"
  has "$L" "input back \(up again\)"                          "guest: input back" ;;
loot)
  head_step "enemy loot: the host kills ten bandits and loots the bodies, the guest nearby gets its own share"
  # 2026-11-11: reworked twice. (1) The old step needed an incidental hit to trigger a test cheat (failed twice, pp4).
  # Now the host waits at its start until the guest stands at the dock, goes there, and its script kills the nearest
  # bandit (KillCheatReq) and asks for that body's loot (the game's own request). (2) What a body gives is a ROLL:
  # most requests take nothing ("pool 4 -> 4" in the probe), about one in six takes an item, and the friend's share
  # exists only when the looter's bag gained something (t5: 0 of 2, t6: 0 of 6, t7: 1 of 6, lt1: 1 of 2). So: ten
  # bodies, each asked twice. If still no body gave anything, the FAIL line says so: run the step once more.
  { printf 'wait 10000\nwait 10000\nwait 5000\ntp -10239 546 -3957\nwait 3000\n'
    for i in 1 2 3 4 5 6 7 8 9 10; do printf 'killnear 15\nwait 3000\nlootlast\nwait 1500\nlootlast\nwait 1500\n'; done; } > $N/scan/loot_host.txt
  run2 "$BASE -Hold 10 -HostNativeExtra lootr_probe=1 -HostScript $SCAN\\loot_host.txt -GuestScript $SCAN\\tp_dock_guest.txt -GuestKeys w:2000_shot:$NAME-g0 -HostKeys w:40000_shot:$NAME-h0"; two_player_checks
  H=$N/$NAME.host.log
  has "$N/$NAME.coopplus.host.log" "killnear: KillCheatReq on 0x" "the host's script killed a bandit"
  has "$N/$NAME.coopplus.host.log" "lootlast: the body 0x[0-9A-F]+ looted" "the host's script asked for that body's loot"
  has "$H" "Lootr probe: body loot by 0xA0100001 of body 0x[0-9A-F]+ .* err 0" "the server took the host's loot requests (err 0)"
  took=$(grep -c "Lootr: body 0x[0-9A-F]* at .* looted by 0xA0100001" "$H" 2>/dev/null)
  asked=$(grep -c "Lootr probe: body loot by 0xA0100001" "$H" 2>/dev/null)
  if [ "${took:-0}" -gt 0 ]; then
    ok "$took of $asked loot requests gave the host an item, a share kept each time"
    has "$H" "$(jkey) is there and got its own share .* its bag gained [1-9]" "the guest got its own share (bag grew)"
  else
    bad "none of $asked loot requests gave the host an item (a roll, about one in six): the share was not exercised; run this step again"
  fi ;;
crime)
  head_step "fight at the bandit camp: guest hits count and are no crime, host fights too"
  GA=""; for i in $(seq 1 12); do GA="${GA}click:L:90_w:350_kd:E_w:1200_ku:E_w:500_"; done
  HA=""; for i in $(seq 1 6); do HA="${HA}kd:E_w:2200_ku:E_w:1200_click:L:90_w:300_"; done
  # The host comes to the camp 40 s after its script starts (crime_host_late.txt), about when the guest's keys start:
  # the guest's held E has to meet a bandit that is not fighting yet (an assassinate, crime type 5). With the host
  # there first, the bandits went for it and killed it before the guest's keys (pp22, pp22b: 2 of 4 runs on 0245f27d).
  # 2026-11-18 (pp31, pp31b, pp32 failed, pp31c passed, same binaries): the guest's swings hit only when a bandit
  # happened to come to it (37-55 hits seen when it passed, 2-6 when it failed). Both scripts now step beside a bandit
  # every few seconds (tpnear: the nearest living person, all bandits within 30 m of the dock): the guest the nearest,
  # the host the second nearest once it arrives. 2026-11-21 (pp43): each step from the dock again (camp_scripts).
  camp_scripts
  run2 "$BASE -Hold 10 -HostScript $SCAN\\crime_host_near.txt -GuestScript $SCAN\\crime_guest_near.txt -GuestKeys w:2000_shot:$NAME-g0_${GA}shot:$NAME-g1 -HostKeys w:1000_shot:$NAME-h0_${HA}shot:$NAME-h1 -GuestAfterWalkKeys w:1000_shot:$NAME-g2_${GA}shot:$NAME-g3"; two_player_checks
  H=$N/$NAME.host.log
  has "$N/$NAME.coopplus.guest.log" "Dev script: tpnear: 0xB" "the guest's script stood beside a bandit (tpnear)"
  has "$H" "AntiGrief: crime type [0-9]+ of the guest .* skipped" "a guest's hit on a bandit was not booked as a crime"
  # Only the hit and kill paths: the same function also gets the game's property crimes (type 1 Vandalism: a swing
  # broke something that belongs to an NPC; the "victim" is the owner). Those are the game's own rule for any player
  # (the host gets them too, tcB384) and are left alone on purpose; they are listed, not failed.
  hasnot "$H" "AntiGrief: crime type [0-9]+ of the guest .* on 0xB[0-9A-F]+ from exe\\+0x[0-9A-F]+ \\(a (hit|kill)\\).*(left to the game|punished too)" "no guest hit on an NPC at the bandit camp was booked as a crime"
  info "property crimes of the guest with an owner (the game's own rule, not a hit): $(grep -cE 'AntiGrief: crime type [0-9]+ of the guest .* on 0xB[0-9A-F]+ from exe\+0x[0-9A-F]+ \(another path\)' "$H")"
  info "AntiGrief last summary: $(grep -h 'AntiGrief' "$H" | grep -v 'crime type' | tail -1 | cut -d']' -f3- | cut -c1-260)"
  # B18 (2026-11-17, cs45a-e): the combat stream sends the enemies fighting near the friend (they were ~1.1 s behind on
  # its screen); on 3663 a MoveActorAck is 239 bytes (2976's 235 dropped every one, silently).
  has "$H" "CombatFollow summary \\[1, v2\\].* made [1-9]" "B18: the combat stream sent the enemies near the friend"
  hasnot "$H" "sizes to user 2: MoveActorAck [0-9]+ \\(not 239 B: [1-9]" "B18: every MoveActorAck to the friend has 3663's size"
  info "B18 stream: $(grep -h 'CombatFollow summary' "$H" | tail -1 | grep -o 'decisions \[[^]]*\]' | cut -c1-200)"
  # 2026-11-17 (cs52-cs55): the host's layer took the guest's character load for its own (one server: the guest's load
  # reaches the host's client too), and the party scaling ("Enemy health with a guest") then followed the guest's
  # blows only, and its "fighting us" gate (the relay's, off here) let 2 of 10 through.
  HL=$N/$NAME.coopplus.host.log
  has "$HL" "Capture: the character load of 0xA01000[0-9A-F]+ .* is the other player's, not ours \\(0xA0100001\\)" "host layer: the guest's character load is not taken for the host's own"
  hasnot "$HL" "Capture: user template \\(user 0x[0-9A-F]+, player $(jkey)" "host layer: its own character stays 0xA0100001"
  has "$HL" "Scaling: x1\\.50 \\| gave back [1-9]" "host: enemy health with a guest is applied to the players' blows (heal-back)" ;;
leave)
  # 2026-11-21 (the departure sweep, ai_handoff.h): the friend's game closes in a fight (a crash / Alt+F4). The guest
  # fights at the bandit camp like the crime step (its script steps beside the nearest bandit every 6 s), so the fight
  # rule gives the bandits it hits to its game; the host comes to the dock 40 s in and does not fight. Right after the
  # guest's second round of swings its game is killed (-GuestLeave) and the host plays on 60 s.
  head_step "the friend's game closes mid-fight: the host plays on, the NPCs the friend's game ran come back to the host's"
  GA=""; for i in $(seq 1 12); do GA="${GA}click:L:90_w:350_kd:E_w:1200_ku:E_w:500_"; done
  { echo "wait 10000"; echo "wait 10000"; echo "wait 10000"; echo "wait 10000"; echo "tp -10239 546 -3957"; echo "wait 10000"; } > $N/scan/leave_host.txt
  camp_scripts
  run2 "$BASE -Hold 1 -GuestLeave -HostScript $SCAN\\leave_host.txt -GuestScript $SCAN\\crime_guest_near.txt -GuestKeys w:2000_shot:$NAME-g0_${GA}shot:$NAME-g1 -HostKeys w:1000_shot:$NAME-h0 -GuestAfterWalkKeys w:500_${GA}shot:$NAME-g2"
  O=$N/$NAME.out; H=$N/$NAME.host.log; HL=$N/$NAME.coopplus.host.log
  has "$O" "^host in the shared world: True"  "host reached the shared world"
  has "$O" "^guest in the shared world: True" "guest reached the shared world"
  has "$O" "guest leaves \\(its game is killed\\)" "the guest's game was closed mid-fight"
  has "$O" "host running 60 s after the guest left: True" "the host plays on for 60 s after"
  has "$O" "^host alive=True" "the host's game still running at the end"
  has "$O" "^SAVES OK"                     "the player's saves untouched (SAVES OK)"
  has "$O" "user install restored: 5/5 OK" "the player's install put back (5/5)"
  has "$H" "AiHandoff: fight rule: NPC 0x[0-9A-F]+ \\(type [0-9]+\\) -> the other player" "the fight rule gave the friend's game a bandit it fought"
  # cs81a (2026-11-21): when the friend's game is killed, the host's server takes back the NPCs it ran by itself; the
  # sweep then finds none left (a load, cs81's other case, leaves them with the friend's game: there it gives them back)
  has "$H" "AiHandoff: departure sweep [0-9]+: the other player is not in the world;" "a departure sweep ran after the friend's game closed"
  hasnot "$H" "AiHandoff: departure sweep [0-9]+: .* [1-9][0-9]* farther wait" "no NPC left waiting on the friend's game"
  hasnot "$H" "AiHandoff: departure sweep [0-9]+: .* [1-9][0-9]* did not go through" "every NPC of the sweep went back"
  info "the sweep: $(grep -h 'AiHandoff: departure sweep' "$H" | head -2 | cut -d']' -f3- | cut -c1-230 | tr '\n' ' ')"
  info "the host's client took back: $(grep -c 'AiHandoff: this client now runs NPC' "$H") NPC(s) over the run"
  overlay_checks "$HL" "host"
  no_recording "$H" "host"
  # pp42 (this step's first checklist run): the host starts far from the friend, so U-1 arms user 2's own world
  # (User2Stages control / element / close and NpcActivation lines, ~800 more than crime at the same camp: ~400 a
  # minute); the friend's game is KILLED, so the host's tunnel stops after 15 s (ERR) and U-1 says goodbye while armed
  # (WRN). Both are this step's scenario.
  growth "$H" "host native" 440
  growth "$HL" "host layer" 240
  WRN_ALLOW='^UserNStages \[goodbye while ARMED\]'
  new_wrn "host" "$HL" $N/$NAME.coopplus.host.before.log "$H"
  WRN_ALLOW=
  ERR_ALLOW='Session2: the Troc tunnel stops: the guest has been gone for [0-9]+ s'
  e=$(unknown_errs "$H" | grep -c .)
  [ "${e:-0}" -eq 0 ] && ok "host: native log: no error line outside the known set (the tunnel's stop after the friend's game was killed is this step's)" || { bad "host: native log: $e unknown error line(s):"; unknown_errs "$H" | cut -d']' -f3- | cut -c1-170 | sort | uniq -c | head -5 | sed 's/^/          /' >> "$R"; }
  ERR_ALLOW=
  info "screenshots to LOOK AT: $(cd $N/shots && ls $NAME-*.png 2>/dev/null | tr '\n' ' ')" ;;
shop)
  # 2026-11-21 (cs82c; Borque 20 Nov "client still not able to interact with npcs"): the friend opens the Hernand
  # butcher's shop alone with the host 440 m away (its OWN shop scene), then again with the host beside the butcher
  # (ShopTwin: the friend's private twin of the host's shop scene; its branches are answered locally). The host parks
  # 94 m above the Rodbel dock (the dock's bandits downed it in cs82a/b), comes back at T+70 and stands beside her.
  # One Esc closes a shop menu (a second opens the game menu, which then swallows the next R: cs82a/b).
  head_step "the friend opens a shop alone (host 440 m away) and with the host beside the shopkeeper (the twin)"
  sw() { local n=$1; while [ $n -ge 10 ]; do echo "wait 10000"; n=$((n - 10)); done; [ $n -gt 0 ] && echo "wait $((n * 1000))"; }
  # pp61: the far spot was the hill above the bandit camp (-10238 640 -3958): the bandits killed the host there; now its
  # own start, 330 m from the market (the same in shop).
  { echo "wait 3000"; echo "tp -10349.5 536.0 -3919.6"; sw 67; echo "tp -10678.5 612 -3904.2"; sw 25; echo "tpnear 4 0"; sw 60; } > $N/scan/shop_host.txt
  { echo "wait 3000"; echo "tp -10678.5 612 -3904.2"; sw 25; echo "npcs 4"; sw 120; } > $N/scan/shop_guest.txt
  OPEN="py:facesweep2:-10677.6,-3905.4,-30,30,10,82,1500,u2,70_w:1500"
  CLOSE="k:ESC:150_w:2500"
  GK="w:15000_${OPEN}_shot:$NAME-a0_${CLOSE}_shot:$NAME-a1_w:38000_${OPEN}_shot:$NAME-a2_${CLOSE}_shot:$NAME-a3"
  run2 "-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant usercopy -Hold 20 -HostScript $SCAN\\shop_host.txt -GuestScript $SCAN\\shop_guest.txt -GuestKeys $GK -HostKeys w:2000_shot:$NAME-h0"
  O=$N/$NAME.out; H=$N/$NAME.host.log; G=$N/$NAME.guest.log; HL=$N/$NAME.coopplus.host.log
  has "$O" "^host in the shared world: True"  "host reached the shared world"
  has "$O" "^guest in the shared world: True" "guest reached the shared world"
  has "$O" "^host alive=True guest alive=True" "both games still running at the end"
  has "$O" "^SAVES OK"                     "the player's saves untouched (SAVES OK)"
  has "$O" "user install restored: 5/5 OK" "the player's install put back (5/5)"
  n=$(grep -cE "USER 2 asked: requester $(jkey) .* interaction 0x000F4321 .* ACCEPTED" "$H" 2>/dev/null)
  [ "${n:-0}" -ge 2 ] && ok "the friend's shop requests reached the host's server and were accepted: $n (alone, then with the host there)" \
                      || bad "the friend's shop requests accepted by the host's server: ${n:-0} of 2 (alone, then with the host there)"
  # 2026-12-02 (pp79-shop): two paths. The twin (the friend's game got the host's butcher scene and made its twin), or
  # native a11's conflict hold: the host's scene waits behind user 2's OWN booked butcher scene (the same shopkeeper),
  # no copy reaches the friend's game and its menu is its own scene's. Either way the host's scene is not driven by it.
  if grep -qE "ShopTwin \[prepared\] the host's shop scene 0x[0-9A-F]+ \(resource 0x978345CA\)" "$G" 2>/dev/null; then
    ok "the friend's game made its twin of the host's butcher scene"
    has "$G" "ShopTwin \\[branch\\] twin 0x1[0-9A-F]+ -> branch 0 answered locally with state 2" "the twin's shop menu was answered on the friend's game (the host's scene untouched)"
  elif grep -qE "User2Shops \[prepared\] .*\(resource hash 0x978345CA\): a cd_seq_funcnpc_\* \(its own shop scene: booked\)" "$H" 2>/dev/null; then
    ok "the friend's own butcher scene (booked on its own manager) holds the shopkeeper: the host's copy waits behind it (a11 conflict hold), no twin needed"
    d=$(grep -oE "ObserverSeqCopy summary .*C>S dropped: host sequencer [0-9]+" "$H" 2>/dev/null | tail -1 | grep -oE "[0-9]+$")
    [ "${d:-x}" = "0" ] && ok "the friend's game sent nothing about the host's scenes (C>S dropped: host sequencer 0)" \
                        || bad "the friend's game and the host's scenes: C>S dropped about a host sequencer ${d:-(no summary)}, expected 0"
  else
    bad "the friend's menu: neither a twin of the host's butcher scene (guest log) nor its own booked butcher scene (host log)"
  fi
  has "$H" "AiHandoff: talk rule: NPC 0x[0-9A-F]+ \\(type 3\\) -> the talker's game" "the talk rule handed the shopkeeper to the friend's game"
  overlay_checks "$HL" "host"
  no_recording "$H" "host"
  # pp42 (this step's first run): the host parked 440 m away arms U-1 (user 2's own world: ~460 lines a minute, as in
  # leave); when it comes back while the friend's own shop is open, User2Shops drains it ("[drain NOT held]") and its
  # routing may note a nested vf48 (a counted diagnostic, the first of each kind); the host's teleport to its spot
  # above the dock can stop short (still ~400 m away).
  growth "$H" "host native" 480
  growth "$HL" "host layer" 240
  WRN_ALLOW='^(UserNShops \[(drain NOT held|nested vfN)\]|Teleport: stopped N m short)'
  new_wrn "host" "$HL" $N/$NAME.coopplus.host.before.log "$H"
  WRN_ALLOW=
  e=$(unknown_errs "$H" | grep -c .)
  [ "${e:-0}" -eq 0 ] && ok "host: native log: no error line outside the known set" || { bad "host: native log: $e unknown error line(s):"; unknown_errs "$H" | cut -d']' -f3- | cut -c1-170 | sort | uniq -c | head -5 | sed 's/^/          /' >> "$R"; }
  info "screenshots to LOOK AT (a0: the menu alone, a2: the menu with the host there): $(cd $N/shots && ls $NAME-*.png 2>/dev/null | tr '\n' ' ')" ;;
talkwhile)
  # 2026-11-25 (cs125a; the testers' BUG 2 of 16 Nov): while the host held a focus stage (its talk to another NPC), the
  # friend's talk to ANY NPC was refused with the busy-NPC error 0x58C8345D: the host's stage manager has one focus slot
  # for both players (docs/research/taming-refusal-3732.md). The friend at the butcher FIRST (the host far: its own shop
  # scene; a friend teleported into a market whose host scenes already run gets no shop twins, the known limit), the host
  # then at the Hernand inn table 73 m away (617.5: the table's floor), and three opens of the butcher's shop by the
  # friend: the host far / at the inn, not talking / IN A TALK with the arm-wrestling organizer (left open); then the
  # host's Esc. The key lists run one after another: guest keys (#1, #2), host keys (the talk), guest after-walk keys
  # (#3), host after-walk keys.
  # OUT OF THE RELEASE LIST again (2026-11-25 evening): the per-player slot (user2_focus_slot) is off after three
  # host story stops on a03a63b9, so #3 is refused again by design until it comes back. It was IN THE RELEASE
  # LIST from cs128 (2026-11-25: 28 / 0, BUG 2 fixed by C0). Before it #3 FAILED on every build (cs125a-e; cs126a without the host's talk
  # opens all three). cs125b's "the friend's talks with its own focus did not cure it" ran on the network thread
  # (cs125d), so it tested nothing; the error 0x58C8345D is neither preempt error (cs127c). The fix under test: C0, the
  # talk window on the logic thread (its checks below). Run it by hand (bash tools/prepost.sh <tag> <pkg> talkwhile).
  head_step "the friend opens a shop while the host is in a talk with another NPC (the testers' bug 2, fixed 2026-11-25)"
  sw() { local n=$1; while [ $n -ge 10 ]; do echo "wait 10000"; n=$((n - 10)); done; [ $n -gt 0 ] && echo "wait $((n * 1000))"; }
  { echo "wait 3000"; echo "tp -10349.5 536.0 -3919.6"; sw 67; echo "tp -10661.5 617.5 -3830.0"; sw 150; } > $N/scan/talkwhile_host.txt
  { echo "wait 3000"; echo "tp -10678.5 612 -3904.2"; sw 25; echo "npcs 4"; sw 160; } > $N/scan/talkwhile_guest.txt
  AIM=$(cat $N/scan/b13_aim.txt 2>/dev/null || echo -10662.0,-3831.1)
  OPEN="py:facesweep2:-10677.6,-3905.4,-30,30,10,82,1500,u2,70_w:1500"
  CLOSE="k:ESC:150_w:2500"
  GK="w:15000_${OPEN}_shot:$NAME-a1_${CLOSE}_shot:$NAME-a2_w:30000_${OPEN}_shot:$NAME-b1_${CLOSE}_shot:$NAME-b2"
  HK="w:2000_py:facesweep:${AIM},-180,160,20,82,1500,host_w:500_w:3000_shot:$NAME-h1"
  GA="w:1000_${OPEN}_shot:$NAME-c1_${CLOSE}_shot:$NAME-c2"
  AW="w:500_shot:$NAME-h2_k:ESC:150_w:3000_shot:$NAME-h3"
  run2 "-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant usercopy -Hold 15 -HostScript $SCAN\\talkwhile_host.txt -GuestScript $SCAN\\talkwhile_guest.txt -GuestKeys $GK -HostKeys $HK -GuestAfterWalkKeys $GA -AfterWalkKeys $AW"
  O=$N/$NAME.out; H=$N/$NAME.host.log; G=$N/$NAME.guest.log; HL=$N/$NAME.coopplus.host.log; GL=$N/$NAME.coopplus.guest.log
  has "$O" "^host in the shared world: True"  "host reached the shared world"
  has "$O" "^guest in the shared world: True" "guest reached the shared world"
  has "$O" "^host alive=True guest alive=True" "both games still running at the end"
  has "$O" "^SAVES OK"                     "the player's saves untouched (SAVES OK)"
  has "$O" "user install restored: 5/5 OK" "the player's install put back (5/5)"
  has "$H" "host asked: requester 0xA0100001 .* interaction 0x000F431C .* ACCEPTED" "the host's talk to the arm-wrestling organizer accepted"
  has "$H" "ShopProbe \\[focus\\] .* SET to 0x[0-9A-F]+ \\(a flagged branch\\) in manager 0x[0-9A-F]+ \\|" "the host's talk took its manager's focus (the case is exercised)"
  n=$(grep -cE "USER 2 asked: requester $(jkey) .* interaction 0x000F4321 .* ACCEPTED" "$H" 2>/dev/null)
  [ "${n:-0}" -ge 3 ] && ok "the friend's three shop requests accepted by the host's server: $n" \
                      || bad "the friend's shop requests accepted by the host's server: ${n:-0} of 3"
  m=$(grep -cE "ShopTwin \\[branch\\] twin 0x1[0-9A-F]+ -> branch 0 answered locally with state 2" "$G" 2>/dev/null)
  [ "${m:-0}" -ge 2 ] && ok "the friend's shop menu opened with the host at the inn, before AND during the host's talk: $m" \
                      || bad "the friend's shop menu with the host at the inn: ${m:-0} of 2 (before / during the host's talk)"
  hasnot "$GL" "was refused: busy with another player" "the friend's talks never refused as busy (the host talked to another NPC)"
  has "$H" "per-player focus slot \\(the logic thread T[0-9]+\\): .* its talks [1-9][0-9]* \\(.*the C0 window hooked\\)" "the friend's talks ran with its own focus slot (C0, the logic thread)"
  has "$H" "per-player focus slot \\(the logic thread T[0-9]+\\): .* failed 0 overflow 0 unbalanced 0" "the focus slot's swaps: none failed or unbalanced"
  overlay_checks "$HL" "host"
  no_recording "$H" "host"
  growth "$H" "host native" 480
  growth "$HL" "host layer" 240
  WRN_ALLOW='^(UserNShops \[(drain NOT held|nested vfN)\]|Teleport: stopped N m short)'
  new_wrn "host" "$HL" $N/$NAME.coopplus.host.before.log "$H"
  WRN_ALLOW=
  e=$(unknown_errs "$H" | grep -c .)
  [ "${e:-0}" -eq 0 ] && ok "host: native log: no error line outside the known set" || { bad "host: native log: $e unknown error line(s):"; unknown_errs "$H" | cut -d']' -f3- | cut -c1-170 | sort | uniq -c | head -5 | sed 's/^/          /' >> "$R"; }
  info "screenshots to LOOK AT (a1 host far, b1 host at the inn, c1 DURING the host's talk, h1 the host's talk): $(cd $N/shots && ls $NAME-*.png 2>/dev/null | tr '\n' ' ')" ;;
farfight)
  # 2026-11-17 (pp26: farfight and mountfight, the guest swung at the air with the bandits beside and behind it;
  # 7 of 35 fight checks since pp11 failed that way): a mouse turn every 3 swings sweeps the guest around.
  head_step "a guest fights 108 m from the host: the host draws its bandits to the dock and leaves, the guest stays and swings"
  # The guest STANDS among the bandits for 24 s before it swings (it is at the dock 2 s after its script starts).
  # Until pp11 it swung after 7 s, and every swing steps forward: in pp8 and pp11 fifty swings carried it 58-60 m
  # out of the camp, three bandits dead and no blow taken, and "the guest lost health" failed on the scene's luck
  # (2 of 6 runs). What the step has to show is that a far NPC's blow takes the guest's health; standing still shows
  # it whatever the swings do afterwards.
  # 2026-11-17 pp28: with the combat stream (B18) the bandits' blows land where they really are; standing 26 s the guest
  # took 12 blows and was down before its first swing (pp27b: 5 blows, still up). It stands 12 s now.
  # 2026-11-18 pp33: 17 hits, no kill, and the guest was down at g1 ("Death has found you", 13 bandit blows): the
  # swing bot never blocks or dodges, so among five bandits it can go down before a kill (pp28 too). A Q tap (the
  # instant revive, the revive step's key) after the first 50 swings, then 30 more swings, gives it a second life.
  GA=""; for i in $(seq 1 50); do GA="${GA}click:L:90_w:800_"; [ $((i % 3)) -eq 0 ] && GA="${GA}move:350:0:10_w:200_"; done
  GB=""; for i in $(seq 1 30); do GB="${GB}click:L:90_w:800_"; [ $((i % 3)) -eq 0 ] && GB="${GB}move:350:0:10_w:200_"; done
  run2 "$BASE -Hold 10 -HostScript $SCAN\\ff_host_lure.txt -GuestScript $SCAN\\ff_guest_watch40.txt -GuestKeys w:12000_shot:$NAME-g0_${GA}shot:$NAME-g1_k:Q:300_w:6000_shot:$NAME-g1q_${GB}shot:$NAME-g1b_w:20000_shot:$NAME-g2 -HostKeys w:500_shot:$NAME-h0"; two_player_checks
  H=$N/$NAME.host.log
  has "$H" "DamageRange ON" "host: the damage range hook is in"
  has "$H" "DamageRange: on .* counted because another player was in range [1-9]" "hits far from the host counted because the guest was in range"
  has "$H" "kills host [0-9]+ guest [1-9]" "the guest killed at least one enemy far from the host"
  hurt=$(grep "Local:.*hp" $N/$NAME.coopplus.guest.log 2>/dev/null | grep -vc "hp 300.0/300.0")
  [ "${hurt:-0}" -gt 0 ] && ok "the guest lost health far from the host ($hurt samples below full)" || bad "the guest never lost health far from the host"
  ;;
farfight2)
  head_step "a guest fights 484 m from the host, in another direction: the host draws its bandits, then goes to Hernand"
  # 2026-11-12 (of1-of3): the first far-fight fix read two registers of the wrong actor and still passed the 108 m
  # step, because the host stood 36 m away along one map axis. This placement differs along both axes.
  printf 'tp -10239 546 -3957\nwait 9000\nnpcs 40\nwait 9000\nnpcs 40\nwait 8000\nnpcs 40\ntp -10665 634.5 -3701\nwait 5000\nnpcs 30\n' > $N/scan/ff_host_lure430.txt
  GA=""; for i in $(seq 1 50); do GA="${GA}click:L:90_w:800_"; [ $((i % 3)) -eq 0 ] && GA="${GA}move:350:0:10_w:200_"; done
  run2 "$BASE -Hold 10 -HostScript $SCAN\\ff_host_lure430.txt -GuestScript $SCAN\\ff_guest_watch40.txt -GuestKeys w:26000_shot:$NAME-g0_${GA}shot:$NAME-g1_w:20000_shot:$NAME-g2 -HostKeys w:500_shot:$NAME-h0"; two_player_checks
  H=$N/$NAME.host.log
  has "$H" "DamageRange: on .* counted because another player was in range [1-9]" "hits 484 m from the host counted because the guest was in range"
  has "$H" "DamageRange: a hit [34][0-9][0-9] m from the field owner's character counts: another player is [0-9] m from the victim" "the hook's own numbers are right: the hit is 300-499 m from the host and under 10 m from a player"
  hurt=$(grep "Local:.*hp" $N/$NAME.coopplus.guest.log 2>/dev/null | grep -vc "hp 300.0/300.0")
  [ "${hurt:-0}" -gt 0 ] && ok "the guest lost health 484 m from the host ($hurt samples below full)" || bad "the guest never lost health 484 m from the host"
  ;;
newsave)
  head_step "New Co-op Save: the host starts the story in a brand-new co-op world, the guest joins it"
  # 2026-11-11 (nc5-nc7): never run on the shared world before today, and broken: the guest hung on "Waiting for Host"
  # because its login came before the new world had a save of the host's. The test co-op world is backed up and put
  # back around the run (build/native/coopworld.sh); in the TEST copy the harness answers the game's own agreement
  # and difficulty for the host.
  bk=$(cd $N && bash coopworld.sh backup 2>&1 | tail -1); say "  test co-op world: $bk"
  case "$bk" in *"backed up"*|*"backup is current"*) ;; *) bad "the test co-op world could not be backed up: step not run"; sed -n "/^== $STEP /,\$p" "$R"; exit 1 ;; esac
  # 2026-12-03 (pp79-newsavec, 411 a minute; 380 even without the capped diagnostics): story scenes together and the
  # friend's own quest, on by default since 0ecc9ea9, put the guest's join into the story's intro: 1649 of the
  # 6-minute Continue's 2605 host lines came in its two join minutes (414 the next two, 125 after). A bounded burst in
  # a short step, not a flow: these two runs allow 420, as the town steps allow 480.
  NATIVE_GROWTH=420
  run2 "-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostChoice 3 -Hold 30 -GuestKeys w:3000_shot:$NAME-g0_w:15000_shot:$NAME-g1 -HostKeys w:500_shot:$NAME-h0"
  # 2026-11-12 (the owner's rule, fs1 / fs2): a New Co-op Save gives the friend a new save too, a copy of the host's
  # first REAL save (not the 5 KB stub written at world entry), and Continue of that world brings that character
  # back, whatever save the friend has of its own. So a second run continues the world this one made, the guest with
  # ANOTHER save of its own; only then the test world is put back.
  FIRST=$NAME
  NAME=${FIRST}c
  run2 "-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant keep -KeepSlots -GuestVariant coop-test-bandits -Hold 30 -GuestKeys w:3000_shot:$NAME-g0_w:15000_shot:$NAME-g1 -HostKeys w:500_shot:$NAME-h0"
  NAME=$FIRST
  if [ -z "$JUDGE_ONLY" ]; then
    rs=$(cd $N && bash coopworld.sh restore $NAME 2>&1 | tail -1)
    case "$rs" in *"identical to the backup"*|*"is the backup's"*) ok "the test co-op world is back ($rs)" ;; *) bad "the test co-op world: $rs" ;; esac
  fi
  two_player_checks
  H=$N/$NAME.host.log
  has "$H" "user 2's LoginUserToFieldServerReq waits" "the guest's login waited for the host's new game"
  has "$H" "this co-op world has a save of the host's now" "the wait ended when the host's first save was there"
  has "$H" "new co-op save: marker .* written \\(user2_character=pending" "new world: marked as one whose friend gets a new character"
  has "$H" "is checked and kept aside, NOT staged" "the friend's own save was checked and NOT used"
  has "$H" "only the new game's first stub" "the host's 5 KB first save was not taken"
  has "$H" "the friend gets a new character, the host's save: staged a copy of the host's own slot" "the friend's character is a copy of the host's first real save"
  hasnot "$H" "co-op world\\): FAILED" "no fall-back to the friend's own save"
  has "$H" "the staged guest slot moved in" "the friend's new save moved into the new world"
  hasnot "$H" "C2 identity: refused user 2" "the guest's character login was not refused"
  info "the seeded save: $(grep -h 'the friend gets a new character' "$H" | sed -n 's/.*\(save [0-9]* B\).*/\1/p' | head -1)"
  # 2026-12-03 (P1, the prologue tag): the host's prologue camera has a view matrix 20 km from the camera (pp79 / pp81
  # newsave "view eye a 20628"); the layer hides the friend's floating tag while that lasts. Only once the layer has it.
  # (tag82: the layer's text is split over two source lines, so the gate greps its second half only.)
  if grep -q "floating tag is hidden while it lasts" $ROOT/upstream/cd-coop-3446/src/mod/render/hud.cpp 2>/dev/null; then
    if grep -qE "Overlay diag: .*view eye a [0-9]{3,}" "$N/$NAME.coopplus.host.log" 2>/dev/null; then
      has "$N/$NAME.coopplus.host.log" "Overlay: this camera's view matrix is [0-9]+ m from the camera" "host: the prologue's odd camera hides the friend's tag (not drawn off to the side)"
    else
      info "the prologue's odd camera did not come up on the host this run"
    fi
  fi
  say "  -- Continue of that world (${NAME}c), the guest with another save of its own:"
  NAME=${FIRST}c; two_player_checks; NAME=$FIRST; NATIVE_GROWTH=
  C=$N/${NAME}c.host.log
  has "$C" "marker .*user2_character=world" "Continue: the world knows its friend's character"
  has "$C" "is checked and kept aside, NOT staged" "Continue: the friend's own save was NOT used"
  has "$C" "marker world .*: (staged the newest generation of that line|no mailbox generation of that line.*: staged last session's guest slot)" "Continue: the friend came back as this world's character"
  hasnot "$C" "LOST and made anew|co-op world\\): FAILED" "Continue: the character was neither lost nor replaced"
  info "LOOK: $NAME-g1 and ${NAME}c-g1: the guest in the new game's clothes at the host's side, with the story's first objective on ITS screen" ;;
solostart)
  head_step "Start From My Solo Progress: a new co-op world is made from the host's own save, the guest joins it"
  # 2026-11-11: the second way a session begins; the harness had not taken it since 2026-11-09 (it always pressed
  # the first card, Continue Our Co-op Save). Replaces the test co-op world: backed up and put back.
  bk=$(cd $N && bash coopworld.sh backup 2>&1 | tail -1); say "  test co-op world: $bk"
  case "$bk" in *"backed up"*|*"backup is current"*) ;; *) bad "the test co-op world could not be backed up: step not run"; sed -n "/^== $STEP /,\$p" "$R"; exit 1 ;; esac
  run2 "-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant coop-test-bandits -HostChoice 2 -Hold 20 -GuestKeys $FLOW_G -HostKeys $FLOW_H"
  if [ -z "$JUDGE_ONLY" ]; then
    rs=$(cd $N && bash coopworld.sh restore $NAME 2>&1 | tail -1)
    case "$rs" in *"identical to the backup"*|*"is the backup's"*) ok "the test co-op world is back ($rs)" ;; *) bad "the test co-op world: $rs" ;; esac
  fi
  two_player_checks
  has "$N/$NAME.coopplus.host.before.log" "Co-op lobby: Start From My Solo Progress" "the host chose Start From My Solo Progress"
  has "$N/$NAME.host.log" "Co-op save: folder .* \\(seed copy\\)" "the co-op world was made as a copy of the host's own save"
  has "$N/$NAME.host.log" "the earlier co-op save .* set aside as" "the earlier co-op world was set aside, not deleted"
  has "$N/$NAME.host.log" "LoadSlot .* = user 2 \\| slot [0-9]+ -> REMAP 204" "the guest's lobby was loaded from its own slot"
  hasnot "$N/$NAME.host.log" "C2 identity: refused user 2" "the guest's character login was not refused" ;;
mounts)
  head_step "horses: each player calls its horse, mounts and rides; each sees the other mounted"
  # 2026-11-11 (mr1-mr4). The horse is called with a pad: D-pad Up held, right stick down, Up released (a simulated
  # pad, dev key pad_sim; its two spare bits are the sticks). The script then goes to the horse (tphorse), presses E
  # (Ride) and rides forward. Screenshots g0-g2 are the guest's view (both mounted), h0 the host's.
  # 2026-11-14 (pp13 / pp14 / pp14b / pp14c, 4 of 6 failed on the host): both players called and rode at the same
  # moment, so the horses came to the same spot; at 1.4 m from the guest the host's E met the GUEST's "Interact"
  # prompt instead of Ride, and once the horse had walked on after the teleport (pp14c). The test's own timing, not
  # the mod: the guest now rides 12 s after the host, and both go to the horse again right before E. pp14d: the host's
  # E picked a flower ('peony_01', the horses stand in a flower patch at Nas River): a second E 1.5 s later rides
  # (on horseback E does nothing harmful; dismount is R). pp15: the first E started gathering the flower (about 2 s)
  # and swallowed the second; now E, E 4 s later, E 1.5 s after that (pp14e: an E while riding does nothing).
  printf 'pad 0001 700\npad 0401 1300\npad 0400 400\nwait 5000\ntphorse\nwait 2500\ntphorse\nwait 800\nkey 45 200\nwait 4000\nkey 45 200\nwait 1500\nkey 45 200\nwait 3500\nkey 57 3000\nwait 2000\n' > $N/scan/mount_ride.txt
  printf 'wait 12000\npad 0001 700\npad 0401 1300\npad 0400 400\nwait 5000\ntphorse\nwait 2500\ntphorse\nwait 800\nkey 45 200\nwait 4000\nkey 45 200\nwait 1500\nkey 45 200\nwait 3500\nkey 57 3000\nwait 2000\n' > $N/scan/mount_ride_late.txt
  run2 "$BASE -Hold 15 -HostDev pad_sim=1 -GuestDev pad_sim=1 -HostScript $SCAN\\mount_ride.txt -GuestScript $SCAN\\mount_ride_late.txt -GuestKeys w:27000_shot:$NAME-g0_w:3000_shot:$NAME-g1_w:4000_shot:$NAME-g2 -HostKeys w:500_shot:$NAME-h0"; two_player_checks
  for r in host guest; do
    has "$N/$NAME.coopplus.$r.log" "Dev script: teleport beside actor 0xB[0-9A-F]+: \\(" "$r: its called horse was there (the script went to it)"
    has "$N/$NAME.$r.log" "MountSync summary .* published Begin [1-9][0-9]* Commit [1-9]" "$r: mounted (its mount was published to the other player)"
    # 2026-11-18 (cs63a-d, Borque): the host never showed the guest mounted (the 3663 StartActionAck is 729 B, the
    # "no attachment" type 12); the logs above could not see it. Now: the other player's rider is seated here.
    has "$N/$NAME.$r.log" "MountSync summary .*mount_seat 1: seat \[seated [1-9]" "$r: the other player's rider is seated on its horse here (it shows mounted)"
    hasnot "$N/$NAME.$r.log" "MountSync summary .*game faults [1-9]" "$r: no game fault in the mount code"
  done ;;
mountfight)
  # 2026-11-17 (pp26: farfight and mountfight, the guest swung at the air with the bandits beside and behind it;
  # 7 of 35 fight checks since pp11 failed that way): a mouse turn every 3 swings sweeps the guest around.
  head_step "a mounted guest fights: it mounts at the dock while the bandits sleep, the host arrives and wakes them"
  # 2026-11-12 (mc1-mc4). The test's teleport does not move a mounted rider, so the guest mounts where the enemies
  # are before the host (whose quest they belong to) comes. Screenshots g1 / g2: the guest in the saddle in the fight.
  { printf 'tp -10243 546 -3955\nwait 2500\npad 0001 700\npad 0401 1300\npad 0400 400\nwait 5000\ntphorse\nwait 2500\nkey 45 200\nwait 5000\nnpcs 30\n'; for i in 1 2 3 4 5 6; do printf 'wait 9000\nnpcs 30\n'; done; } > $N/scan/mc4_guest.txt
  { printf 'wait 10000\nwait 10000\nwait 10000\nwait 10000\nwait 5000\ntp -10239 546 -3957\nwait 3000\nnpcs 30\n'; for i in 1 2 3 4 5 6; do printf 'wait 9000\nnpcs 30\n'; done; } > $N/scan/mc4_host.txt
  GA=""; for i in $(seq 1 40); do GA="${GA}click:L:90_w:800_"; [ $((i % 3)) -eq 0 ] && GA="${GA}move:350:0:10_w:200_"; done
  run2 "$BASE -Hold 10 -GuestDev pad_sim=1 -HostScript $SCAN\\mc4_host.txt -GuestScript $SCAN\\mc4_guest.txt -GuestKeys w:19000_shot:$NAME-g0_w:9000_shot:$NAME-g1_${GA}shot:$NAME-g2_w:2000_shot:$NAME-g3 -HostKeys shot:$NAME-h0"; two_player_checks
  H=$N/$NAME.host.log
  has "$N/$NAME.coopplus.guest.log" "Dev script: teleport beside actor 0xB[0-9A-F]+: \\(" "guest: its called horse was there"
  has "$N/$NAME.guest.log" "MountSync summary .* published Begin [1-9][0-9]* Commit [1-9]" "guest: mounted (its mount was published to the host)"
  # 2026-11-16 (pp25): the tally above is logged once a minute and the run can end before the next one; pp25's guest
  # hit 17 times and killed 2 in its last 40 s, none of it in a tally. The host's per-hit lines count too.
  gb=$(grep -cE "AntiGrief: crime type [0-9]+ of the guest .* \\(a (hit|kill)\\)" "$H" 2>/dev/null)
  if grep -qE "blows from the guest's client: guest>NPC [1-9]" "$H" 2>/dev/null || [ "${gb:-0}" -gt 0 ]; then
    ok "the mounted guest's blows on enemies were seen (tally or $gb per-hit lines)"
  else
    bad "the mounted guest's blows on enemies were seen   [no guest>NPC in a tally and no per-hit line in $NAME.host.log]"
  fi
  hurt=$(grep "Local:.*hp" $N/$NAME.coopplus.guest.log 2>/dev/null | grep -vc "hp 300.0/300.0")
  [ "${hurt:-0}" -gt 0 ] && ok "the mounted guest lost health ($hurt samples below full)" || bad "the mounted guest never lost health (not exercised: were the enemies there?)"
  info "mounted guest's kills (its kill feed): $(grep -c 'Kill feed: we took down' $N/$NAME.coopplus.guest.log 2>/dev/null) (pp19-pp22: 0-4; B06)"
  info "LOOK: $NAME-g1 / -g2 must show the guest IN THE SADDLE (prompt Dismount) with enemies around; the logs cannot tell mounted from on foot"
  ;;
nosave)
  head_step "a guest who has never played (no save at all) tries to join"
  # 2026-11-11/12 (gn1-gn5): such a guest waited on 'Waiting for Host' for ever. Now its game goes back to solo by
  # itself with the instruction on the title menu, and the host is told. (The harness stops the run there.)
  run2 "$BASE -GuestVariant none -ExpectNoSave"
  O=$N/$NAME.out
  has "$O" "^SAVES OK"                         "the player's saves untouched (SAVES OK)"
  has "$O" "user install restored: 5/5 OK"     "the player's install put back (5/5)"
  has "$O" "^lobby flow done \\(the guest has no save\\)" "the harness saw the guest's game say it has no save"
  has "$N/$NAME.coopplus.guest.before.log" "this player has no save of their own: co-op cannot start for them yet" "guest: its game found it has no save and stopped the join"
  has "$N/$NAME.coopplus.guest.log" "back in solo after a join without a save of our own: the menu says what to do" "guest: back at the solo title with the instruction"
  has "$N/$NAME.coopplus.host.log" "has no save of their own: co-op cannot start with them yet" "host: was told why its friend left"
  hasnot "$N/$NAME.coopplus.host.log" "in the shared world" "host: did not load into its world alone"
  info "LOOK: $NAME-nosave-guest (the title with 'You have no character yet...') and $NAME-nosave-host (the reason on the host's menu)"
  ;;
retry)
  head_step "a second Start Co-op in the same launch: both games restart again (the guest is already a guest), both reach the world"
  # rt1a / rt1b (2026-11-12): the host's tunnel took the guest's old process for a conversation and was dead for the
  # whole launch. [dev] lobby_retry=1: the host's first automatic start is a second Start Co-op instead.
  run2 "$BASE -HostDev lobby_retry=1 -WaitShots -Hold 10 -GuestKeys $FLOW_G -HostKeys $FLOW_H"; two_player_checks
  has "$N/$NAME.coopplus.host.before.log" "lobby_retry: instead of starting, a second Start Co-op" "host: the second Start Co-op ran (the test's premise)"
  has "$N/$NAME.coopplus.guest.before.log" "the host is back in co-op: this game restarts as its guest" "guest: restarted again although it already was a guest"
  has "$N/$NAME.host.log" "the guest's connection was replaced by a new one before anything was said on it" "host: the guest's old connection was replaced, the tunnel goes on"
  hasnot "$N/$NAME.host.log" "the Troc tunnel stops" "host: the tunnel was never stopped"
  ;;
stuck)
  head_step "a guest that is not let in: both are told; the host leaves the session and starts again; both reach the world"
  # rt2a / rt3a / rt3b (2026-11-12). [dev] lobby_skip_play=1: the guest does not press Play (as when the host's game
  # never answers). [dev] lobby_recover=1: the host answers its card with Leave the session and a new Start Co-op.
  run2 "$BASE -GuestDev lobby_skip_play=1 -HostDev lobby_recover=1 -SecondRound -WaitShots -Hold 10 -GuestKeys $FLOW_G -HostKeys $FLOW_H"; two_player_checks 2
  HB=$N/$NAME.coopplus.host.before.log; GB=$N/$NAME.coopplus.guest.before.log
  has "$N/$NAME.out" "^guest in the shared world: False" "round 1: the guest did not get in (the test's premise)"
  has "$GB" "Play was pressed [0-9]+ s ago and the host's world has not come: the host is told" "guest: said it is stuck"
  has "$HB" "pressed Play [0-9]+ s ago and is still not in our world" "host: was told"
  has "$HB" "Leave: the friend never got into our world: goodbye sent, back to the title now" "host: Leave went back to the title at once"
  has "$GB" "the host ended the session while we were at the title: back to the menu, still in the party" "guest: stayed in the party at its menu"
  has "$HB" "Native mode: restarting the game \\(the host starts co-op\\)" "host: the second Start Co-op restarted the game (it had been in a world)"
  has "$GB" "the host is back in co-op: this game restarts as its guest" "guest: restarted for the second start"
  hasnot "$N/$NAME.host.log" "the Troc tunnel stops" "host: the tunnel was never stopped"
  info "LOOK: $NAME-g* / $NAME-Wguest4* (the guest's 'has not let you in yet' screen), $NAME-R0-guest-after-leave and $NAME-R0-host-after-leave (both menus after the Leave, the notes readable), $NAME-L3-*2* / L5 (both in the world)"
  ;;
mismatch)
  head_step "two different builds: both title menus say so and nothing starts"
  # mm1a (2026-11-12). Two testers played a whole session with one build each and were told nothing: the handshake
  # compared a number frozen at CMake's last configure. Now a hash of the installed files; [dev] build_id gives the
  # guest another one.
  run2 "$BASE -GuestDev build_id=11112222 -ExpectMismatch"
  O=$N/$NAME.out
  has "$O" "^SAVES OK"                         "the player's saves untouched (SAVES OK)"
  has "$O" "user install restored: 5/5 OK"     "the player's install put back (5/5)"
  has "$O" "^lobby flow done \\(two builds" "the harness ended at the title (no start)"
  for r in host guest; do
    has "$N/$NAME.coopplus.$r.log" "Build for the handshake: [0-9A-F]{8}" "$r: its build is a hash of its installed files"
    has "$N/$NAME.coopplus.$r.log" "Co-op lobby: Can't play together: .* has another Co-op\\+ build" "$r: its title menu's line says the friend has another build"
    hasnot "$N/$NAME.coopplus.$r.log" "in the shared world" "$r: nothing started"
  done
  info "LOOK: $NAME-mismatch-host and $NAME-mismatch-guest: the bottom line of both menus, Start Co-op greyed on the host" ;;
u2revive)
  head_step "the guest revives at its checkpoint (U), then the host goes 430 m away: the guest's own townsfolk arm"
  # 2026-11-25 (Brycecco + Arcticwolf, two PCs: the joined player's town empty while the host was on an Abyss island
  # 3 km away). The layer's checkpoint revive sends the game's revive requests and a GameLoadingStartReq itself; the
  # server answers with a reload in the same field and the client sends nothing more, so the native base kept user 2's
  # move phase at MOVE_ASKED until its next travel (12 minutes there) and U-1 (the joined player's own townsfolk far
  # from the host) never armed meanwhile. The tracker now ends such a reload at its LoadingFieldDataAck. The host stands
  # 108 m from the guest (under U-1's 4 cells) until after the revive, so an arm can only come after it.
  { printf 'tp -10343.4 535.9 -3989.6\nwait 10000\nwait 10000\nwait 8000\nkillfriend\nwait 10000\nwait 10000\nwait 6000\n'
    printf 'tp -10665 634.5 -3701\nwait 5000\nnpcs 30\n'; for i in 1 2 3 4 5 6 7; do printf 'wait 6000\nnpcs 30\n'; done; } > $N/scan/u2rv_host.txt
  G="w:9000_shot:$NAME-g0_w:24000_shot:$NAME-g1_k:U:300_w:12000_shot:$NAME-g2_w:30000_shot:$NAME-g3_w:20000_shot:$NAME-g4"
  run2 "$BASE -Hold 10 -HostScript $SCAN\\u2rv_host.txt -GuestScript $SCAN\\tp_dock_guest.txt -GuestKeys $G"; two_player_checks
  L=$N/$NAME.coopplus.guest.log; H=$N/$NAME.host.log
  has "$L" "our death notice goes to the client" "guest: went down (the host's KillCheatReq)"
  has "$L" "Revive: checkpoint revive, step 3" "guest: U asked for the checkpoint revive"
  has "$L" "Revive: we are alive again" "guest: alive again"
  has "$H" "user 2 move phase STABLE \([^)]*\) \| revive reloads [1-9]" "host: the guest's revive reload ended its move (STABLE, revive reloads counted)"
  info "user 2's move phases seen: $(grep -o 'user 2 move phase [A-Z_]*' "$H" | uniq -c | sed 's/user 2 move phase //' | tr -s ' ' | tr '\n' ';' | cut -c1-300)"
  # pp63a: the host left before the revive (U came 47 s after the kill), U-1 armed while the guest lay dead and the
  # revive's first request reset its manager: ABORTED for the session. Kept on purpose (the host leaves 26 s after the
  # kill): the revive must drain the armed manager first (no abort), and U-1 must arm again after the revive.
  hasnot "$H" "User2Stages \[ABORT" "host: U-1 never aborted (a revive drains an armed manager first)"
  rv=$(grep -m1 "Revive: checkpoint revive, step 3" "$L" | cut -c2-13)
  aa=$(grep -h "User2Stages \[ARMED\]" "$H" | cut -c2-13 | awk -v t="$rv" '$1 > t' | head -1)
  [ -n "$rv" ] && [ -n "$aa" ] && ok "host: the guest's own townsfolk armed at $aa, after its revive at $rv (the host 430 m away)"     || bad "host: no U-1 arm after the guest's revive (revive '${rv:-none}', arms: $(grep -c 'User2Stages \[ARMED\]' "$H"))"
  # 2026-11-26 (B10, cs135b, pp65): the host's 430 m teleport reloads its world and the server re-sends it its
  # game-level states (ChangeGameLevelStateAck, three of 333 entries); with level_state_share (on by default) each goes
  # to the joined player too, under its own character key.
  has "$H" "LevelStateShare \\[2669\\] .* COPIED to user 2 as 0xA01000" "host: its game-level states after its far teleport went to the joined player too"
  hasnot "$H" "LevelStateShare \\[2669\\] .* NOT copied: the queue refused" "host: no game-level state copy refused by the queue"
  info "revive: $(grep -h 'Revive: ' "$L" | cut -d']' -f3- | tr '\n' ';' | cut -c1-300)"
  info "U-1: $(grep -h 'User2Stages \[\(ARM requested\|ARMED\|DRAIN requested\|DRAINED\)' "$H" | cut -c2-13,60-200 | tr '\n' ';' | cut -c1-400)"
  info "LOOK: $NAME-g1 (down), $NAME-g2 (the warp to the checkpoint), $NAME-g3 / -g4 (townsfolk around the guest)" ;;
hostrevive)
  head_step "the host goes down beside the guest and revives at the checkpoint (its world reloads with the guest in it)"
  # tg2a (2026-11-12). A tester's host crashed here: a schedule timer ran while the reloading owner had no manager.
  # The guard puts such a timer off and runs it when the owner is back. The race itself is rare (313 reloads before it
  # hit); this step proves the reload with a guest attached and that the timers go on afterwards.
  printf 'wait 3000\ntp -10239 546 -3957\nwait 2000\n' > $N/scan/tg_host_dock.txt
  run2 "$BASE -Hold 20 -HostScript $SCAN\\tg_host_dock.txt -GuestScript $SCAN\\tp_dock_guest.txt -HostKeys w:100000_shot:$NAME-h0_k:U:300_w:12000_shot:$NAME-h1_w:25000_shot:$NAME-h2 -GuestKeys w:3000_shot:$NAME-g0_w:120000_shot:$NAME-g1"; two_player_checks
  L=$N/$NAME.coopplus.host.log; H=$N/$NAME.host.log
  has "$L" "our death notice goes to the client" "host: went down"
  has "$L" "Revive: checkpoint revive, step 3" "host: asked for the checkpoint revive"
  has "$L" "Revive: at the checkpoint" "host: stands at the checkpoint again"
  has "$L" "Teleport: arrived" "host: the move to the checkpoint arrived"
  has "$H" "reason 19" "host: its stages closed 'at the owner's load' (the reload happened with the guest in the world)"
  # (pp65: this reload re-sends the host no game-level states; the level_state_share check is in u2revive.)
  hasnot "$H" "the Troc tunnel stops" "host: the tunnel was never stopped"
  asked=$(grep -h 'timer guard: schedule timers' "$H" | tail -1 | sed -n 's/.*asked \([0-9]*\).*/\1/p')
  [ "${asked:-0}" -ge 500 ] && ok "host: schedule timers went on to the end (asked $asked)" || bad "host: schedule timers asked ${asked:-none} (wanted >= 500: about 220 a minute)"
  hasnot "$H" "timer guard: schedule timer .* given up" "host: no timer was given up"
  info "timer guard: $(grep -h 'timer guard: schedule timers' "$H" | tail -1 | sed 's/.*timer guard: //' | cut -c1-200)"
  info "LOOK: $NAME-h0 (the death screen with both choices), $NAME-h1 (the game's own warp), $NAME-h2 (at the checkpoint)" ;;
lagrun)
  head_step "the joined player runs with internet-like lag (TEST sim_lag): the host must not see it freeze mid-run"
  # 2026-11-21 (Borque / Jay: the other player's "running animation freeze", two PCs only): the other player's samples
  # arrive late for their stamps; the game reads them 200 ms back and holds the pose. TEST sim_lag (both tunnels:
  # 30 + 0..60 ms, 400 ms stalls at 3 per mille) reproduced it on one PC (cs74c: 53 mid-run holds <= 100 ms, 2 longer);
  # remote_interp_char (on by default) gives the character a delay of its own (cs74d: 1 + 1).
  printf 'wait 10000\ntp -10362 533 -3861\nwait 10000\n' > $N/scan/lag_host.txt
  printf 'wait 10000\ntp -10365 533 -3864\nwait 10000\n' > $N/scan/lag_guest.txt
  LX="sim_lag_delay_ms=30,sim_lag_jitter_ms=60,sim_lag_spike_ms=400,sim_lag_spike_per_mille=3"
  RUN="kd:W_w:12000_ku:W_w:1500_kd:S_w:12000_ku:S_w:1500_kd:W_w:12000_ku:W_w:1500_kd:S_w:12000_ku:S"
  # (pp41: its own TEST switch announces itself as a warning on purpose; allowed here only, as latehook's line)
  WRN_ALLOW='TEST sim_lag on the tunnel'
  run2 "$BASE -Hold 25 -HostScript $SCAN\\lag_host.txt -GuestScript $SCAN\\lag_guest.txt -GuestKeys w:16000_shot:$NAME-g0_${RUN}_shot:$NAME-g1 -HostKeys w:500_shot:$NAME-h0 -HostNativeExtra $LX -GuestDev native_extra=${LX//,/+}"; two_player_checks
  WRN_ALLOW=
  H=$N/$NAME.host.log
  has "$H" "TEST sim_lag 30\+0\.\.60 ms" "host: the TEST lag was on (the host's tunnel held what it got)"
  has "$N/$NAME.guest.log" "TEST sim_lag 30\+0\.\.60 ms" "guest: the TEST lag was on"
  has "$H" "RemoteInterp \[remote character delay\] remote_interp_char=1" "host: remote_interp_char is on (the release default)"
  m=$(grep -h "remote character mid-run holds\] $(jkey)" "$H" | tail -1)
  s=$(echo "$m" | sed -n 's/.*\[<=100 \([0-9]*\), <=300 \([0-9]*\), <=1000 \([0-9]*\), >1000 \([0-9]*\)\].*/\1 \2 \3 \4/p')
  read -r h1 h2 h3 h4 <<< "$s"
  if [ -z "$m" ] || [ -z "$s" ]; then
    bad "host: no mid-run hold line for the guest's character (the run did not happen?)"
  else
    [ "$h1" -le 8 ] && ok "host: short mid-run holds of the running guest: $h1 (<= 8; without the fix ~50)" || bad "host: short mid-run holds of the running guest: $h1 (wanted <= 8; without the fix ~50)"
    [ $(( h2 + h3 + h4 )) -le 3 ] && ok "host: longer mid-run holds: $(( h2 + h3 + h4 )) (<= 3)" || bad "host: longer mid-run holds: $(( h2 + h3 + h4 )) (wanted <= 3)"
  fi
  info "host: $(echo "$m" | grep -o 'holds a new.*' | cut -c1-260)"
  info "host: $(grep -h 'remote character delay\]' "$H" | tail -1 | grep -o 'delay now.*' | cut -c1-120)"
  ;;
door)
  head_step "doors: the joined player reaches the Hernand tavern door first and opens it (scene_level_share, on by default)"
  # 2026-11-22 (T23, cs88a / cs88b): a scene level the joined player's game loads first was never marked ready on the
  # host's server (only the field owner's load does that), so its doors answered "not ready" to BOTH players until a
  # fast travel (cs88a: the joined player's door requests 13-15 Nak, 0 Ack). scene_level_share (the native base's S43,
  # on for the host by default since 677c87bb) marks user 2's load ready too (cs88b: Req -> Ack 1, Nak 0). door_trace
  # only counts the door's packets; its native-result hook is 2976's, so on 3732 it logs one ERR (allowed here only).
  # The host starts at its own save's spot ~300 m off and comes after ~110 s; the joined player is at the door at once.
  { for i in $(seq 1 11); do echo "wait 10000"; done; echo "tp -10666.0 618.5 -3835.0"; echo "wait 2000"; echo "npcs 6"; echo "wait 10000"; } > $N/scan/door_host.txt
  { echo "wait 8000"; echo "tp -10667.1 618.5 -3836.4"; echo "wait 3000"; echo "npcs 6"; echo "wait 10000"; } > $N/scan/door_guest.txt
  DOOR="-10668.8,-3838.3"
  GK="w:15000_py:faceto:${DOOR}_w:500_shot:$NAME-g0_kd:E_w:1500_ku:E_w:1500_shot:$NAME-g1_kd:W_w:2000_ku:W_shot:$NAME-g2_kd:E_w:1500_ku:E_w:1500_shot:$NAME-g3_kd:W_w:3000_ku:W_shot:$NAME-g4"
  HK="w:4000_py:faceto:${DOOR}_w:500_shot:$NAME-h0_kd:E_w:1500_ku:E_w:1500_shot:$NAME-h1"
  ERR_ALLOW='DoorTrace REFUSED'
  # 2026-11-30 (pp71-door, 3840: 437 lines a minute; 3732: 370-377 against 380): the same Hernand inn as armwrest and
  # shop, which allow 480; 3840's shop scenes add level-delete and stage-close lines (SceneLevelShare, User2Stages).
  NATIVE_GROWTH=480
  run2 "-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant usercopy -HostNativeExtra door_trace=1 -GuestDev native_extra=door_trace=1 -Hold 10 -HostScript $SCAN\\door_host.txt -GuestScript $SCAN\\door_guest.txt -GuestKeys $GK -HostKeys $HK"; two_player_checks
  ERR_ALLOW=; NATIVE_GROWTH=
  H=$N/$NAME.host.log; G=$N/$NAME.guest.log
  has "$H" "SceneLevelShare ON \(scene_level_share=1\)"                           "host: scene_level_share on (the release default)"
  has "$H" "SceneLevelShare \[ready for user 2\].*sector_-42_-15.*actor $(jkey)" "host: the tavern's levels the joined player loaded first were made ready for it"
  m=$(grep -h "DoorTrace \[resumen\] invitado-entrega" "$G" | tail -1)
  ack=$(echo "$m" | sed -n 's/.*Ack2145 \([0-9]*\).*/\1/p'); nak=$(echo "$m" | sed -n 's/.*Nak2953 \([0-9]*\).*/\1/p')
  if [ -n "$ack" ] && [ "$ack" -ge 1 ]; then ok "guest: the server answered its door request (Ack $ack)"; else bad "guest: no door Ack (last summary: '${m:-none}')"; fi
  if [ "${nak:-x}" = "0" ]; then ok "guest: no door request refused (Nak 0)"; else bad "guest: door requests refused (Nak ${nak:-none}): the T23 bug"; fi
  info "guest: $(echo "$m" | grep -o 'candidata:.*' | cut -c1-90)" ;;
armwrest)
  head_step "arm wrestling: the joined player plays its own match at the Hernand inn table (the twin, on by default), then the host its own"
  # 2026-11-22 (B14, cs95b / cs103): the host's server makes a table match's grip only for the host, so the joined
  # player's game gets its own copy of the table's scene (ShopTwin twin_extra=94FEA6AE) and makes the grip itself
  # (twin_extra_chart=3); the layer writes both into its native ini (no dev override here). The joined player talks to
  # the organizer (R), Participate (E held 2 s), mashes E (a win), Back (Esc); then, off the spot, the host does the same.
  AIM=$(cat $N/scan/b13_aim.txt 2>/dev/null || echo -10662.0,-3831.1)
  # 2026-11-25 (cs122b / cs122c): y 617.5, not 619: 619 is inside the gallery's floor above the table (620.76) and the
  # game may push the character up there instead of letting it fall to the table's floor (617.09).
  { for i in 1 2 3; do echo "wait 10000"; done; echo "tp -10657.5 617.5 -3826.5"; for i in $(seq 1 12); do echo "wait 10000"; done
    echo "wait 5000"; echo "tp -10661.5 617.5 -3830.0"; for i in $(seq 1 10); do echo "wait 10000"; done; } > $N/scan/armwrest_host.txt
  { echo "wait 8000"; echo "tp -10661.5 617.5 -3830.0"; for i in $(seq 1 12); do echo "wait 10000"; done; echo "wait 2000"
    echo "tp -10657.5 617.5 -3826.5"; for i in $(seq 1 12); do echo "wait 10000"; done; } > $N/scan/armwrest_guest.txt
  MASH=""; for i in $(seq 1 240); do MASH="${MASH}k:E:40_w:43_"; done
  GK="w:15000_py:facesweep:${AIM},-180,160,20,82,1500,u2_w:500_w:4000_shot:$NAME-g0_kd:E_w:2000_ku:E_w:12000_shot:$NAME-g1_${MASH}shot:$NAME-g2_w:8000_shot:$NAME-g3_k:ESC:150_w:3000_shot:$NAME-g4"
  HK="w:60000_shot:$NAME-h0_py:facesweep:${AIM},-180,160,20,82,1500,host_w:500_w:4000_shot:$NAME-h1_kd:E_w:2000_ku:E_w:6000_shot:$NAME-h2_${MASH}shot:$NAME-h3_w:8000_shot:$NAME-h4_k:ESC:150_w:3000_shot:$NAME-h5"
  # pp45: in the Hernand inn the host's native log runs ~390 lines a minute (the door fix's level lines, the town's
  # story stages), the same town as the shop step, whose own check allows 480.
  NATIVE_GROWTH=480
  run2 "-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant usercopy -Hold 10 -HostScript $SCAN\\armwrest_host.txt -GuestScript $SCAN\\armwrest_guest.txt -GuestKeys $GK -HostKeys $HK"; two_player_checks
  NATIVE_GROWTH=
  H=$N/$NAME.host.log; G=$N/$NAME.guest.log
  has "$G" "ShopTwin \\[extra\\] twin_extra .*0x94FEA6AE"                    "guest: the table's twin is on (from the layer's ini)"
  has "$G" "ShopTwin \\[extra chart\\] twin_extra_chart=3"                     "guest: the grip is made on its own game (twin_extra_chart=3)"
  has "$G" "ShopTwin \\[table\\] twin 0x1[0-9A-F]+ \\(resource 0x94FEA6AE\\) state 6 branch 0 -> 7" "guest: its match started (state 7)"
  has "$G" "answered with a grip made here"                                   "guest: the match's grip made on its game"
  has "$G" "ShopTwin \\[table\\] twin 0x1[0-9A-F]+ \\(resource 0x94FEA6AE\\) state 7 branch 0 -> 8" "guest: it WON (state 8)"
  # 2026-12-01 (1.0.0.3840+, pp77s): after the win the client shows no result screen, sends its own
  # UnspawnMiniGameCharacterReq and stands up; no branch 7 comes (3732: "Play Again / Back", the test's Esc = branch 7).
  has "$G" "ShopTwin \\[table\\] twin 0x1[0-9A-F]+ \\(resource 0x94FEA6AE\\) state 1[01] branch [0-9] -> (11|0)|UnspawnMiniGameCharacterReq names twin 0x1[0-9A-F]+" "guest: back from the table (state 11 / 0, or on 3840+ its own UnspawnMiniGameCharacterReq after the win)"
  n=$(grep -cE "host asked: requester 0xA0100001 .* ACCEPT" "$H" 2>/dev/null)
  [ "${n:-0}" -ge 1 ] && ok "host: its own talk to the organizer accepted after the joined player's match ($n)" || bad "host: no talk of its own accepted at the table"
  info "screenshots to LOOK AT (g2: the joined player's won match, h3: the host's): $(cd $N/shots && ls $NAME-*.png 2>/dev/null | tr '\n' ' ')" ;;
versus)
  head_step "arm wrestling against each other (B13): the host challenges, the joined player accepts, both play the inn table one after the other, one shared bar; the host mashes and wins on both screens"
  # 2026-12-02 (cs150c-cs150m): each game plays the inn's one table in its own scene (the joined player's is ShopTwin's
  # copy) and both players use its one chair. A second player who sits down while the first one's match is still
  # starting takes the chair on the first one's game and that match hangs (cs150j / cs150k); after the first one's bar
  # is up it is safe, and the layer tells the second player so (kVersus live 2: "is sitting down", then "bar is up").
  # The harness runs GuestKeys, HostKeys, GuestAfterWalkKeys, AfterWalkKeys in turn: each sweep only opens its
  # organizer's dialog, the friend's Participate is in GA with 20 s after it (its bar is up ~14 s after), then the
  # host's in HA. The first match waits up to 60 s for the other (the bar held at 50).
  AIM=$(cat $N/scan/b13_aim.txt 2>/dev/null || echo -10662.0,-3831.1)
  { for i in 1 2 3; do echo "wait 10000"; done; echo "tp -10660.8 617.5 -3830.6"; echo "wait 5000"; echo "challenge 16005100"
    for i in $(seq 1 24); do echo "wait 10000"; done; } > $N/scan/versus_host.txt
  { echo "wait 8000"; echo "tp -10661.5 617.5 -3830.0"; echo "wait 12000"; echo "acceptch"
    for i in $(seq 1 24); do echo "wait 10000"; done; } > $N/scan/versus_guest.txt
  MASH=""; for i in $(seq 1 240); do MASH="${MASH}k:E:40_w:43_"; done
  GK="w:15000_py:facesweep:${AIM},-180,160,20,82,1500,u2_w:500_w:2000_shot:$NAME-g0"
  HK="w:300_shot:$NAME-h0_py:facesweep:${AIM},-180,160,20,82,1500,host_w:500_w:2000_shot:$NAME-h1"
  GA="kd:E_w:2000_ku:E_w:1500_shot:$NAME-g1_w:14000_shot:$NAME-g2_w:6000_shot:$NAME-g3"
  HA="kd:E_w:2000_ku:E_w:5000_shot:$NAME-h2_${MASH}shot:$NAME-h3_w:4000_shot:$NAME-h4_k:ESC:150_w:2000"
  NATIVE_GROWTH=480
  run2 "-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant usercopy -Hold 10 -HostScript $SCAN\\versus_host.txt -GuestScript $SCAN\\versus_guest.txt -GuestKeys $GK -HostKeys $HK -GuestAfterWalkKeys $GA -AfterWalkKeys $HA"; two_player_checks
  NATIVE_GROWTH=
  H=$N/$NAME.coopplus.host.log; G=$N/$NAME.coopplus.guest.log
  has "$H" "Activity: challenge action 1 sent \\(arm wrestling\\)"            "host: the challenge sent"
  has "$G" "Activity: challenge action 2 sent \\(arm wrestling\\)"            "guest: the challenge accepted"
  has "$H" "Guest is sitting down: told to wait for their bar"                 "host: told to wait while the friend sat down (the order signal)"
  has "$H" "Guest's bar is up: told to start now"                              "host: told to start once the friend's bar was up"
  has "$H" "Guest is sitting down at this table .*: our controls wait for their bar" "host: its controls waited while the friend sat down at the same table (the seat hold)"
  has "$H" "our controls back after .* \\(their bar is up"                    "host: its controls back once the friend's bar was up"
  has "$G" "versus arm wrestling: our match is on, waiting up to 60 s"         "guest: its match on first, the bar held for the host"
  has "$H" "Activity: versus arm wrestling with Guest"                          "host: the versus on (both in a match)"
  has "$G" "Activity: versus arm wrestling with Host"                           "guest: the versus on (both in a match)"
  has "$H" "Activity: versus arm wrestling over: we won"                        "host: it won (it mashed)"
  has "$G" "Activity: versus arm wrestling over: they won"                      "guest: the host's win on its screen too"
  has "$G" "Activity: we finished arm wrestling"                                "guest: its match ended on its game (the layer's match state closed)"
  if grep -q "did not start a match in" "$G" "$H" 2>/dev/null; then bad "a player's match did not come within the other's wait"
  else ok "each match came within the other's wait"; fi
  if grep -q "was still starting at the same table" "$G" "$H" 2>/dev/null; then bad "a player sat down while the other's match was still starting"
  else ok "one at a time at the table"; fi
  info "screenshots to LOOK AT (h3: the host's bar during the mash, g2 / g3: the joined player's bar held at 50 with the 'waiting' banner, h1: the host's 'sitting down' banner): $(cd $N/shots && ls $NAME-*.png 2>/dev/null | tr '\n' ' ')" ;;
summary)
  cat "$R"; echo; echo "TOTAL: $(grep -c '^  PASS' "$R") pass, $(grep -c '^  FAIL' "$R") fail, steps run: $(grep -c "^== " "$R") (32 in the list)"; exit 0 ;;
*) echo "unknown step $STEP"; exit 2 ;;
esac
sed -n "/^== $STEP /,\$p" "$R"
