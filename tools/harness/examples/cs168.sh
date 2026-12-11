#!/bin/bash
[ -f /c/Users/asher/CrimsonDesert-SeamlessCoop/build/native/scan/chain.stop ] && { echo "== $1 skipped (scan/chain.stop)"; exit 0; }
# cs168 (2026-12-04): a long ACTIVE session (cs120a/b on 3732 were 45 min idle in town: clean, no leak; "not covered:
# fights, travel"). Both players travel together for ~40 minutes on 3850: ten rounds of Hernand tavern (60 s), a far
# spot 1.2 km north (60 s), the bandit camp (12 s: the bandits engage, a short fight), the dock (50 s), the town's upper
# road (60 s); the joined player 3 s after the host, 1.5 m beside it. The same sampler (working sets every 120 s) and
# end checks as cs120, plus the deaths / revives and the on-demand owner summary at the end.
#   bash cs168.sh <name> <package id> [hold seconds]
N=/c/Users/asher/CrimsonDesert-SeamlessCoop/build/native
NAME=$1; ID=$2; HOLD=${3:-2700}
MODW="C:\Users\asher\CrimsonDesert-SeamlessCoop\dist\CrimsonDesert-SeamlessCoop-0.1.0-alpha+$ID-shared-world\mod"
WN='C:\Users\asher\CrimsonDesert-SeamlessCoop\build\native'
BS='\'
cd $N || exit 1
tasklist | grep -qi CrimsonDesert.exe && { echo "GAME RUNNING: $NAME not started"; exit 1; }
ROUND_H='tp -10666.0 618.5 -3835.0|w60|tp -9836.4 669.2 -2702.0|w60|tp -10239 546 -3957|w12|tp -10349.5 536.0 -3919.6|w50|tp -10665 634.5 -3701|w60'
mk() {  # mk <dx> <first wait ms> > file: ten rounds of ROUND_H, x shifted by dx
  echo "wait $2"
  for r in $(seq 1 10); do
    echo "$ROUND_H" | tr '|' '\n' | while read a b c d; do
      if [ "$a" = tp ]; then awk -v x="$b" -v dx="$1" -v y="$c" -v z="$d" 'BEGIN{printf "tp %.1f %s %s\n", x+dx, y, z}'
      else n=${a#w}; while [ $n -gt 0 ]; do s=$(( n > 10 ? 10 : n )); echo "wait $((s*1000))"; n=$((n-s)); done; fi
    done
    echo "npcs 30"
  done
}
mk 0 30000 > scan/${NAME}_host.txt
mk 1.5 33000 > scan/${NAME}_guest.txt
rm -f shots/$NAME-*.png $NAME.mem.txt
GK="w:20000_shot:${NAME}-g0"
HK="w:20000_shot:${NAME}-h0"
( sleep 360; n=$(( (HOLD + 300) / 120 )); for i in $(seq 1 $n); do
    tasklist | grep -q CrimsonDesert.exe || break
    echo "$(date +%H:%M:%S) $(MSYS_NO_PATHCONV=1 tasklist /FI "IMAGENAME eq CrimsonDesert.exe" /FO CSV /NH | tr -d '\r' | tr '\n' ' ')" >> $N/$NAME.mem.txt
    sleep 120; done ) &
SAMPLER=$!
PSARGS="-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant usercopy -Hold $HOLD -HostScript ${WN}${BS}scan${BS}${NAME}_host.txt -GuestScript ${WN}${BS}scan${BS}${NAME}_guest.txt -GuestKeys $GK -HostKeys $HK" bash run_keep.sh $NAME > /dev/null 2>&1
kill $SAMPLER 2>/dev/null
echo "== $NAME done $(date +%H:%M)"
grep -h "SAVES\|user install restored\|alive=\|in the shared world\|keys at" $NAME.out | tail -6 | cut -c1-120
TW="$LOCALAPPDATA/Pearl Abyss/CD/coop_worlds/with_127_0_0_1/STEAM_ACCOUNT_ID"
for sl in slot0 slot1 slot2; do [ -d "$TW/$sl" ] && mv "$TW/$sl" $N/$NAME-autosave-$sl && echo "the game's save of the host ($sl) moved out of the test world"; done
bash coopworld.sh backup
for f in $NAME.host.log $NAME.guest.log $NAME.coopplus.host.log $NAME.coopplus.guest.log; do
  echo "-- $f: $(wc -l < $f) lines | WRN $(grep -c ' WRN ' $f) | ERR $(grep -c ' ERR ' $f) | slow loops $(grep -c 'Net: one loop took' $f) | host ticks $(grep -c 'Net: host tick' $f)"
done
echo "-- the newest warnings (kinds)"
grep -h ' WRN ' $NAME.host.log $NAME.guest.log | cut -d']' -f3- | cut -c1-90 | sort | uniq -c | sort -rn | head -8
echo "-- RTT (coopplus Net: connected), first and last"
for r in host guest; do grep -h "Net: connected" $NAME.coopplus.$r.log | sed -n '1p;$p' | cut -c1-200; done
echo "-- fps (Overlay diag: frames), first and last"
for r in host guest; do grep -h "Overlay diag: frames" $NAME.coopplus.$r.log | sed -n '1p;$p' | cut -c1-200; done
echo "-- memory (working sets every 120 s)"
cat $NAME.mem.txt 2>/dev/null | sed -E 's/"CrimsonDesert.exe","([0-9]+)","[^"]*","[^"]*","([^"]*)"/pid \1 \2 |/g' | head -30
echo "-- deaths / revives / owner rule (last summary)"
grep -h "Revive\|revive screen\|Death\|down" $NAME.coopplus.host.log $NAME.coopplus.guest.log | grep -vi "photo\|cooldown" | head -6 | cut -c1-160
grep -h "OnDemandOwner.*summary\|on-demand owner.*summary" $NAME.host.log | tail -1 | cut -c1-220
echo "-- teleports done (host / guest)"
echo "$(grep -c "Dev script: teleport" $NAME.coopplus.host.log) / $(grep -c "Dev script: teleport" $NAME.coopplus.guest.log)"
echo "-- crash or error lines"
grep -h -i "crash\|exception\|access violation\|game fault" $NAME.host.log $NAME.guest.log | grep -v "crash guard\|HandleGuard\|TextGuard\|slot guard\|report guard\|Config:\|UiPause" | head -6 | cut -c1-200
ls shots/$NAME-* 2>/dev/null | wc -l
tasklist | grep -i crimson; true
