#!/bin/bash
# The player's saves around a test (2026-11-05: the user plays on this PC now, so the reference is no longer a fixed
# old backup: a fixed backup + --fix would have rolled their new progress back).
#   --snapshot     at the START of a test: copies the player's save slots (not slot103, not the game's temporary
#                  _new / _backup folders) to SaveBackups/reference-<time>/ and the game's cdmp.ini to
#                  build/port3479/cdmp.ini.player (unless it is a leftover test ini); savecheck.ref names the snapshot.
#   (no option)    compares the slots with the snapshot: "SAVES OK" or each differing file.
#   --fix          the same, and restores a differing file from the snapshot (the overwritten one is kept under
#                  SaveBackups/overwritten-by-test-<time>/). Only for what a TEST changed: run it right after a test.
#   --restore-ini  puts cdmp.ini.player back as the game's cdmp.ini.
# The game's own settings files directly in save\ (keys, graphics) are never compared or restored.
H=/c/Users/asher/CrimsonDesert-SeamlessCoop/build/port3479
BK=/c/Users/asher/OneDrive/Documents/CrimsonDesert-CoopPlus-SaveBackups
S="/c/Users/asher/AppData/Local/Pearl Abyss/CD/save"
BIN="/d/SteamLibrary/steamapps/common/Crimson Desert/bin64"
slots() { (cd "$1" && find . -mindepth 2 -type f | grep -v '/slot103/' | grep -vE '/slot[0-9]+_' | grep -v steam_autocloud | sort); }
if [ "$1" = "--snapshot" ]; then
  R="$BK/reference-$(date +%Y-%m-%d_%H-%M-%S)"; mkdir -p "$R"
  slots "$S" | while read -r f; do mkdir -p "$R/$(dirname "$f")"; cp -p "$S/$f" "$R/$f"; done
  echo "$R" > $H/savecheck.ref
  if iconv -f UTF-16 -t UTF-8 "$BIN/cdmp.ini" 2>/dev/null | grep -qaE '^(coop_world|script|coop_world_partner)='; then
    echo "snapshot $(basename "$R") (cdmp.ini looks like a leftover test ini: player ini kept as it was)"
  else
    cp "$BIN/cdmp.ini" $H/cdmp.ini.player; echo "snapshot $(basename "$R") + player ini"
  fi
  exit 0
fi
if [ "$1" = "--restore-ini" ]; then
  [ -f $H/cdmp.ini.player ] && cp $H/cdmp.ini.player "$BIN/cdmp.ini" && echo "player ini back" || echo "NO PLAYER INI"
  exit 0
fi
B=$(cat $H/savecheck.ref 2>/dev/null)
[ -d "$B" ] || { echo "NO SNAPSHOT (run --snapshot before a test)"; exit 1; }
bad=0
while read -r f; do
  if ! cmp -s "$B/$f" "$S/$f"; then
    echo "DIFF $f ($(date -r "$S/$f" '+%F %T' 2>/dev/null))"; bad=1
    if [ "$1" = "--fix" ]; then
      K="$BK/overwritten-by-test-$(date +%Y-%m-%d_%H-%M)/$(dirname "$f")"; mkdir -p "$K"
      cp -p "$S/$f" "$K/" 2>/dev/null; cp "$B/$f" "$S/$f" && echo "  restored $f (kept the overwritten one in $K)"
    fi
  fi
done < <(slots "$B")
extra=$(slots "$S" | comm -23 - <(slots "$B"))
[ -n "$extra" ] && { echo "NEW FILES: $extra"; bad=1; }
[ -d "$S/STEAM_ACCOUNT_ID/slot103" ] && { echo "TEST SAVE slot103 IS IN THE PLAYER'S FOLDER"; bad=1; }
[ $bad = 0 ] && echo "SAVES OK"
