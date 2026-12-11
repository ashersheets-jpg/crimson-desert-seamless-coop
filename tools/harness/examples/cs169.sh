#!/bin/bash
[ -f /c/Users/asher/CrimsonDesert-SeamlessCoop/build/native/scan/chain.stop ] && { echo "== $1 skipped (scan/chain.stop)"; exit 0; }
# cs169 (2026-12-04, B19 / T17): the protected-person rule on 3850, by eye and by log. The rule (tcB356, 2026-11-11,
# before the shared world): a person the HOST has talked to (InteractionDoStepReq 3073 names it) and that has a dialog
# list is safe from the joined player's blows (AntiGrief drops the guest's hit before the host's server); one the host
# fights is not. Every armwrest / versus step since pp80 logs "is protected" for the inn table's organizer when the host
# talks to it, but no run has swung at it since. Here (the harness runs GuestKeys, HostKeys, GuestAfterWalkKeys,
# AfterWalkKeys in turn):
#   HostKeys: the host at the inn table talks to the organizer (armwrest's sweep, R held), Esc out of the talk;
#   GuestAfterWalkKeys: the joined player goes 1 m beside the person the host's log names as protected (protactor.py:
#   tpactor <key>), faces it, swings 10 times (left click), shots before / after;
#   AfterWalkKeys: the host's shots of the person after the blows.
# Expected: "AntiGrief: the guest's hit on NPC 0xK ... dropped" (or "... taken out"), no crime of the guest on 0xK, the
# organizer standing on both screens. If the rule fails the guest assaults a townsperson: a crime in the TEST world only.
#   bash cs169.sh <name> <package id>
N=/c/Users/asher/CrimsonDesert-SeamlessCoop/build/native
NAME=$1; ID=$2
MODW="C:\Users\asher\CrimsonDesert-SeamlessCoop\dist\CrimsonDesert-SeamlessCoop-0.1.0-alpha+$ID-shared-world\mod"
WN='C:\Users\asher\CrimsonDesert-SeamlessCoop\build\native'
BS='\'
SCAN="${WN}${BS}scan"
cd $N || exit 1
tasklist | grep -qi CrimsonDesert.exe && { echo "GAME RUNNING: $NAME not started"; exit 1; }
for f in facesweep.py faceto.py protactor.py; do [ -f $N/$f ] || { echo "$f missing in build/native"; exit 1; }; done
rm -f shots/$NAME-*.png
AIM=$(cat scan/b13_aim.txt 2>/dev/null || echo -10662.0,-3831.1)
# armwrest's spots: the host at the table (-10661.5, -3830.0), the joined player 5 m off (-10657.5, -3826.5).
{ for i in 1 2 3; do echo "wait 10000"; done; echo "tp -10661.5 617.5 -3830.0"; for i in $(seq 1 18); do echo "wait 10000"; done; } > scan/${NAME}_host.txt
{ echo "wait 8000"; echo "tp -10657.5 617.5 -3826.5"; for i in $(seq 1 18); do echo "wait 10000"; done; } > scan/${NAME}g.txt
SW=""; for i in $(seq 1 10); do SW="${SW}click:L:90_w:700_"; done
GK="w:500_shot:${NAME}-g0"
HK="w:45000_shot:${NAME}-h0_py:facesweep:${AIM},-180,160,20,82,1500,host_w:500_w:3000_shot:${NAME}-h1_k:ESC:150_w:2500_shot:${NAME}-h2"
# cs169b: from 1 m east of the organizer, facing west, the blows hit the patron beside it (0xB01005CE, unprotected:
# killed) and never named the organizer. cs169c: three tries, each from a fresh tpactor (protactor again: the key is
# already in the log), facing west, then a little north, then a little south, 3 swings each.
S3=""; for i in 1 2 3; do S3="${S3}click:L:90_w:700_"; done
GA="w:500_py:protactor:${NAME}g.txt,60_w:1500_py:faceto:R-1,0_w:500_shot:${NAME}-g1_${S3}w:1500"
GA="${GA}_py:protactor:${NAME}g.txt,60_w:1500_py:faceto:R-1,0.6_w:500_shot:${NAME}-g2_${S3}w:1500"
GA="${GA}_py:protactor:${NAME}g.txt,60_w:1500_py:faceto:R-1,-0.6_w:500_shot:${NAME}-g3_${S3}w:1500_shot:${NAME}-g4"
HA="w:500_shot:${NAME}-h3_w:4000_shot:${NAME}-h4"
PSARGS="-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant usercopy -Hold 10 -HostScript ${SCAN}${BS}${NAME}_host.txt -GuestScript ${SCAN}${BS}${NAME}g.txt -GuestKeys $GK -HostKeys $HK -GuestAfterWalkKeys $GA -AfterWalkKeys $HA" bash run_keep.sh $NAME > /dev/null 2>&1
echo "== $NAME done $(date +%H:%M)"
grep -h "SAVES\|user install restored\|alive=\|in the shared world\|keys at" $NAME.out | tail -7 | cut -c1-120
TW="$LOCALAPPDATA/Pearl Abyss/CD/coop_worlds/with_127_0_0_1/STEAM_ACCOUNT_ID"
for sl in slot0 slot1 slot2; do [ -d "$TW/$sl" ] && mv "$TW/$sl" $N/$NAME-autosave-$sl && echo "the game's save of the host ($sl) moved out of the test world"; done
bash coopworld.sh backup
echo "-- the steps (scan/steps.log): the host's sweep, protactor, faceto"
grep -h "facesweep\|protactor\|faceto" scan/steps.log | tail -14 | cut -c1-200
echo "-- the host's talk and the protection"
grep -h "host asked: requester 0xA0100001" $NAME.host.log | tail -3 | cut -c1-230
grep -h "AntiGrief" $NAME.host.log | grep -v "Config:" | tail -14 | cut -c1-230
K=$(grep -ho "AntiGrief: NPC 0x[0-9A-F]* is protected" $NAME.host.log | tail -1 | grep -o "0x[0-9A-F]*")
echo "-- the protected key: ${K:-none}"
[ -n "$K" ] && { echo "guest hits on it dropped: $(grep -c "hit on NPC $K .*dropped" $NAME.host.log) | crimes of the guest on it: $(grep -c "crime type [0-9]* of the guest .* on $K" $NAME.host.log)"; }
grep -h "Dev script: tpactor\|Dev script: line" $NAME.coopplus.guest.log | tail -3 | cut -c1-200
echo "-- crash or error lines"
grep -h -i "crash\|exception\|access violation\|game fault" $NAME.host.log $NAME.guest.log | grep -v "crash guard\|crash capture\|HandleGuard\|TextGuard\|slot guard\|report guard\|Config:\|UiPause\|save guard\|summary\|HostMoveGuard" | head -6 | cut -c1-200
ls shots/$NAME-* 2>/dev/null | wc -l
tasklist | grep -i crimson; true
