#!/bin/bash
# The harness (twocopy.ps1) copies the BUILD TREE's cdmp.asi / coopplus.asi into the game, whatever package's ini it
# is given. A research build made after a candidate's checklist pass replaces those files, so the candidate's re-runs
# would test the research build (and its static step fails on the hash). 2026-11-22.
# The .pdb files go with them (tools/prepost.sh names exception sites from the .pdb beside the build tree's DLL;
# another build's .pdb gives export names: pp44 lagrun's "cdmp_chest_events+0x825D6" was fast_read).
#   bash dllswap.sh save <tag>        copy the build tree's two DLLs to build/native/dll-<tag>/
#   bash dllswap.sh put <package id>  copy that package's two DLLs into the build tree
#   bash dllswap.sh back <tag>        copy dll-<tag>/'s two DLLs back into the build tree
#   bash dllswap.sh show              which package (or saved tag) the build tree's DLLs are
R=/c/Users/asher/CrimsonDesert-SeamlessCoop
NAT=$R/upstream/cdmp-native/build/bin/RelWithDebInfo/cdmp.asi
LAY=$R/upstream/cd-coop-3446/build-native-layer/bin/RelWithDebInfo/coopplus.asi
N=$R/build/native
tasklist | grep -qi CrimsonDesert.exe && { echo "GAME RUNNING: nothing swapped"; exit 1; }
h() { sha256sum "$1" 2>/dev/null | cut -c1-16; }
NATD=$(dirname "$NAT"); LAYD=$(dirname "$LAY")
case "$1" in
save)
  [ -n "$2" ] || { echo "save needs a tag"; exit 1; }
  mkdir -p $N/dll-$2 && cp -f "$NAT" "$LAY" "$NATD/cdmp.pdb" "$LAYD/coopplus.pdb" $N/dll-$2/ && echo "saved: cdmp $(h $N/dll-$2/cdmp.asi) coopplus $(h $N/dll-$2/coopplus.asi) (and their .pdb) -> dll-$2" ;;
put)
  M="$R/dist/CrimsonDesert-SeamlessCoop-0.1.0-alpha+$2-shared-world/mod"
  [ -f "$M/cdmp.asi" ] && [ -f "$M/coopplus.asi" ] || { echo "no package $2"; exit 1; }
  cp -f "$M/cdmp.asi" "$NAT" && cp -f "$M/coopplus.asi" "$LAY"
  [ "$(h $M/cdmp.asi)" = "$(h $NAT)" ] && [ "$(h $M/coopplus.asi)" = "$(h $LAY)" ] && echo "build tree = package $2's DLLs" || echo "COPY FAILED"
  Z="$R/dist/CrimsonDesert-SeamlessCoop-0.1.0-alpha+$2-shared-world-symbols-KEEP-PRIVATE.zip"
  if [ -f "$Z" ]; then
    unzip -o -q "$Z" cdmp.pdb -d "$NATD" && unzip -o -q "$Z" coopplus.pdb -d "$LAYD" && echo "  and its .pdb files (from the symbols zip)" || echo "  .pdb COPY FAILED: exception sites will have no names"
  else
    echo "  no symbols zip for $2: the build tree's .pdb files are another build's (exception sites will have no names)"
  fi ;;
back)
  [ -f $N/dll-$2/cdmp.asi ] || { echo "no dll-$2"; exit 1; }
  cp -f $N/dll-$2/cdmp.asi "$NAT" && cp -f $N/dll-$2/coopplus.asi "$LAY"
  [ -f $N/dll-$2/cdmp.pdb ] && cp -f $N/dll-$2/cdmp.pdb "$NATD/" && cp -f $N/dll-$2/coopplus.pdb "$LAYD/"
  [ "$(h $N/dll-$2/cdmp.asi)" = "$(h $NAT)" ] && echo "build tree = dll-$2" || echo "COPY FAILED" ;;
show)
  a=$(h "$NAT"); b=$(h "$LAY"); echo "build tree: cdmp $a coopplus $b"
  for M in $R/dist/*-shared-world/mod; do
    [ "$(h $M/cdmp.asi)" = "$a" ] && [ "$(h $M/coopplus.asi)" = "$b" ] && echo "  = $(basename $(dirname $M))"
  done
  for d in $N/dll-*; do [ -d "$d" ] && [ "$(h $d/cdmp.asi)" = "$a" ] && [ "$(h $d/coopplus.asi)" = "$b" ] && echo "  = $(basename $d)"; done; true ;;
*) echo "save <tag> | put <package id> | back <tag> | show" ;;
esac
