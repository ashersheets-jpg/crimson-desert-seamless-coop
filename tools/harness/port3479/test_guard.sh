# Sourced at the top of every game test script (2026-11-05). The user plays on this PC: a test never closes a game it
# did not start, and the player's saves and cdmp.ini are snapshotted first (savecheck.sh compares / restores against
# that snapshot, never an old backup).
if tasklist //FI "IMAGENAME eq CrimsonDesert.exe" 2>/dev/null | grep -qi CrimsonDesert.exe; then
  echo "CRIMSON DESERT IS RUNNING (the user may be playing): test NOT started"; exit 1
fi
bash /c/Users/asher/CrimsonDesert-SeamlessCoop/build/port3479/savecheck.sh --snapshot | tail -1
