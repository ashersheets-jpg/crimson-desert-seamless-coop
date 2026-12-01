#!/bin/bash
[ -f /c/Users/asher/CrimsonDesert-SeamlessCoop/build/native/scan/chain.stop ] && { echo "== $1 skipped (scan/chain.stop)"; exit 0; }
# cs149 (2026-12-01): group photo on 3850 (B16, the owner: no emotes; both players where they stand, no Co-op+ UI in
# the shot). cs38l's pad path on the joined player (Start, RB x3 = Others, down / up to Photo Mode, A = open, B = close),
# the host standing by. Wanted: "Hud: the game's Photo Mode opened" at the A and "closed" at the B in the guest's layer
# log, shot g12 (in photo mode) with the host's character in view and no partner frame / name tag / prompt.
#   bash cs149.sh <name> <package id>
N=/c/Users/asher/CrimsonDesert-SeamlessCoop/build/native
NAME=$1; ID=$2
MODW="C:\Users\asher\CrimsonDesert-SeamlessCoop\dist\CrimsonDesert-SeamlessCoop-0.1.0-alpha+$ID-shared-world\mod"
WN='C:\Users\asher\CrimsonDesert-SeamlessCoop\build\native'
cd $N || exit 1
tasklist | grep -qi CrimsonDesert.exe && { echo "GAME RUNNING: $NAME not started"; exit 1; }
rm -f shots/$NAME-*.png
GK="w:3000_shot:$NAME-g0_pad:0010:150_w:3000_shot:$NAME-g1_pad:0200:150_w:1500_shot:$NAME-g2_pad:0200:150_w:1500_shot:$NAME-g3_pad:0200:150_w:1500_shot:$NAME-g4"
for i in 5 6 7 8 9 10; do GK="${GK}_pad:0002:150_w:900_shot:$NAME-g$i"; done
GK="${GK}_w:3000_pad:0001:150_w:700_pad:0001:150_w:700_pad:0008:150_w:900_shot:$NAME-g11_pad:1000:150_w:3500_shot:$NAME-g12_w:5000_shot:$NAME-g13_pad:2000:150_w:2000_shot:$NAME-g14_pad:2000:150_w:2500_shot:$NAME-g15"
PSARGS="-CoopPlus -Lobby -Fresh -PackageIni $MODW -HostVariant coop-test-bandits -Hold 15 -GuestDev pad_sim=1 -GuestScript ${WN}\\scan\\pad.txt -GuestKeys $GK -HostKeys w:500_shot:$NAME-h0" bash run_keep.sh $NAME > /dev/null 2>&1
echo "== $NAME done $(date +%H:%M)"
grep -h "SAVES\|user install restored\|alive=\|in the shared world" $NAME.out | tail -5 | cut -c1-120
bash coopworld.sh backup
echo "-- photo mode lines (guest layer, host layer)"
grep -h "Photo Mode\|photo-mode" $NAME.coopplus.guest.log | head -10 | cut -c1-220
grep -h "Photo Mode\|photo-mode" $NAME.coopplus.host.log | head -4 | cut -c1-220
ls shots/$NAME-* 2>/dev/null | wc -l
tasklist | grep -i crimson; true
