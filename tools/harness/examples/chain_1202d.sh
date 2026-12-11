#!/bin/bash
# 2026-12-02 chain d (after chain c's results are read, and the source switches it decided applied and COMMITTED by
# hand: story scenes on if cs151g2 passed, Lootr kept across sessions on, the versus step if cs150d passed): the build
# and its unit tests, the package (tools\package-native.ps1, its id = the outer commit), then the full checklist on it.
#   bash chain_1202d.sh <pass name> <step> [step ...]      (no game may run; ~4.5 h)
N=/c/Users/asher/CrimsonDesert-SeamlessCoop/build/native
ROOT=/c/Users/asher/CrimsonDesert-SeamlessCoop
PASS=$1; shift
cd $N || exit 1
tasklist | grep -qi CrimsonDesert.exe && { echo "GAME RUNNING: chain not started"; exit 1; }
[ -n "$(git -C $ROOT/upstream/cdmp-native status --porcelain -- src)" ] && { echo "native src not committed: no package"; exit 1; }
date
bash $ROOT/build/scratch-keep/next_batch_build.sh > $N/chain_1202d.build.txt 2>&1
rc=$?
cat $N/chain_1202d.build.txt
[ $rc -ne 0 ] && { echo "BUILD FAILED: no package"; exit 1; }
grep -q "NEW FAILURE" $N/chain_1202d.build.txt && { echo "NEW UNIT TEST FAILURE: no package"; exit 1; }
grep -q "== layer tests: All tests passed" $N/chain_1202d.build.txt || { echo "LAYER TESTS DID NOT ALL PASS: no package"; exit 1; }
cd $ROOT || exit 1
powershell -NoProfile -ExecutionPolicy Bypass -File tools/package-native.ps1 > $N/chain_1202d.package.txt 2>&1
rc=$?
tail -5 $N/chain_1202d.package.txt
[ $rc -ne 0 ] && { echo "PACKAGE FAILED"; exit 1; }
ZIP=$(grep -o "CrimsonDesert-SeamlessCoop-[^ ]*-shared-world.zip" $N/chain_1202d.package.txt | head -1)
ID=$(echo "$ZIP" | sed -n 's/.*alpha+\([0-9a-f]*\)-shared-world.zip/\1/p')
[ -z "$ID" ] && { echo "no package id in the packager's output"; exit 1; }
[ -d "dist/CrimsonDesert-SeamlessCoop-0.1.0-alpha+$ID-shared-world/mod" ] || { echo "no stage folder for $ID"; exit 1; }
echo "== package $ID ($ZIP) $(date +%H:%M); the pass $PASS: $*"
bash $ROOT/build/scratch-keep/run_pp.sh $PASS $ID "$@"
date
