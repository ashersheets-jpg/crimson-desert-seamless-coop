#!/bin/bash
# A REAL-install check (2026-11-11, testers: "no Co-op menu at the title"): the posted package's five files in the
# game folder, the game started the way Steam starts it (no CDMP_ROLE, the package's own ini files), held at the
# TITLE only (no save is loaded, nothing is clicked), screenshots, the game ended, the player's own install put back.
# The real save folder is hashed before and after.   bash realtitle.sh NAME PACKAGE_MOD_DIR [hold seconds]
cd /c/Users/asher/CrimsonDesert-SeamlessCoop/build/native
NAME=${1:?name}; PKG=${2:?package mod dir}; HOLD=${3:-60}
BIN="/d/SteamLibrary/steamapps/common/Crimson Desert/bin64"
KEEP=/c/Users/asher/CrimsonDesert-SeamlessCoop/build/native/user-install-keep-real
SAVE="$LOCALAPPDATA/Pearl Abyss/CD/save"
OUT=$NAME.out
tasklist | grep -qi CrimsonDesert.exe && { echo "CRIMSON DESERT IS RUNNING: not started"; exit 1; }
tasklist | grep -qi "^steam.exe" || { echo "Steam is not running"; exit 1; }
rm -rf $KEEP; mkdir -p $KEEP
for f in cdmp.asi coopplus.asi cdmp.ini coopplus.ini winmm.dll; do cp -p "$BIN/$f" $KEEP/$f || { echo "no $f"; exit 1; }; done
( cd $KEEP && sha256sum cdmp.asi coopplus.asi cdmp.ini coopplus.ini winmm.dll > sums.txt )
for f in cdmp.log coopplus.log cdmp.ini.before-coopplus; do [ -f "$BIN/$f" ] && cp -p "$BIN/$f" "$KEEP/$f.kept"; done
( cd "$SAVE" && find . -type f -exec sha256sum {} + | sort -k2 ) > $NAME.saves-before.txt
{
echo "real install check: package $PKG"
for f in cdmp.asi coopplus.asi cdmp.ini coopplus.ini winmm.dll; do cp "$PKG/$f" "$BIN/$f"; done
rm -f "$BIN/cdmp.log" "$BIN/coopplus.log" "$BIN/cdmp.ini.before-coopplus"
powershell -NoProfile -ExecutionPolicy Bypass -File /c/Users/asher/CrimsonDesert-SeamlessCoop/build/native/reallaunch.ps1
echo "started at $(date +%H:%M:%S)"
for i in $(seq 1 75); do sleep 2; grep -q "Late init: game is up" "$BIN/cdmp.log" 2>/dev/null && break; done
echo "game up (or timeout) at $(date +%H:%M:%S)"
sleep 20
N=$((HOLD / 3))
for k in 1 2 3; do
  sleep $N
  # 2026-11-11 (pp2-real): the plain screen capture showed whatever window was on top (the desktop app covered half of
  # the title). The game window is brought to the front first (actpid.ps1, by pid; no key is sent to the game).
  GP=$(powershell -NoProfile -Command "(Get-Process CrimsonDesert -ErrorAction SilentlyContinue | Select-Object -First 1).Id" | tr -d '\r')
  powershell -NoProfile -ExecutionPolicy Bypass -File /c/Users/asher/CrimsonDesert-SeamlessCoop/build/native/actpid.ps1 -GamePid $GP -Seq "shot:$NAME-0$k-real-title" > /dev/null 2>&1
done
echo "shots done at $(date +%H:%M:%S)"
powershell -NoProfile -Command "Get-Process CrimsonDesert -ErrorAction SilentlyContinue | Stop-Process -Force"
sleep 4
cp "$BIN/cdmp.log" $NAME.real.cdmp.log 2>/dev/null; cp "$BIN/coopplus.log" $NAME.real.coopplus.log 2>/dev/null
cp "$BIN/coopplus.ini" $NAME.real.coopplus.ini.after 2>/dev/null; cp "$BIN/cdmp.ini" $NAME.real.cdmp.ini.after 2>/dev/null
} > $OUT 2>&1
# put the player's install back, whatever happened above
for f in cdmp.asi coopplus.asi cdmp.ini coopplus.ini winmm.dll; do cp -p $KEEP/$f "$BIN/$f"; done
rm -f "$BIN/cdmp.log" "$BIN/coopplus.log" "$BIN/cdmp.ini.before-coopplus"
for f in cdmp.log coopplus.log cdmp.ini.before-coopplus; do [ -f "$KEEP/$f.kept" ] && cp -p "$KEEP/$f.kept" "$BIN/$f"; done
( cd "$BIN" && sha256sum -c $KEEP/sums.txt ) >> $OUT 2>&1
echo "user install restored: $(cd "$BIN" && sha256sum -c $KEEP/sums.txt 2>&1 | grep -c OK)/5 OK" >> $OUT
( cd "$SAVE" && find . -type f -exec sha256sum {} + | sort -k2 ) > $NAME.saves-after.txt
if diff -q $NAME.saves-before.txt $NAME.saves-after.txt > /dev/null; then echo "REAL SAVES UNCHANGED" >> $OUT; else echo "REAL SAVE FOLDER CHANGED:" >> $OUT; diff $NAME.saves-before.txt $NAME.saves-after.txt | cut -c1-200 >> $OUT; fi
tail -12 $OUT
