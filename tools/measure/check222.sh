#!/bin/bash
# check222.sh variant [set]: catch222.c against the library of a variant, see build.sh, for every clip, bone,
# direction, impulse and keep of a set, one line of JSON each into out/res/<variant>/catch222.<set>.jsonl. The headers
# come from H, the source tree of the variant (default NB_SRC): nbSteer::keepStance came with round 222, and against an
# older library catch222.c builds without it (-DCATCH_NO_KEEP).
. "$(dirname "$0")/common.sh"
V=$1; G=${2:-dev222}
H=${H:-$T}
case $G in
  dev222)
    CLIPS="1 2"; BONES="4 1 0"; DIRS="0 45 90 135 180 225 270 315"; IMPULSES="50 70 90 110"; KEEPS="0" ;;
  dev222k)
    CLIPS="1 2"; BONES="4 1 0"; DIRS="0 45 90 135 180 225 270 315"; IMPULSES="50 70 90 110"; KEEPS="1" ;;
  fresh222)
    # Round 222: other bones, directions between those of dev222 and impulses that have not run
    CLIPS="1 2"; BONES="2 3 6"; DIRS="22.5 67.5 112.5 157.5 202.5 247.5 292.5 337.5"; IMPULSES="55 75 95 115"; KEEPS="0" ;;
  fresh222k)
    CLIPS="1 2"; BONES="2 3 6"; DIRS="22.5 67.5 112.5 157.5 202.5 247.5 292.5 337.5"; IMPULSES="55 75 95 115"; KEEPS="1" ;;
  dev228k)
    # Round 228: hits at the neck, which no set had hit, in both stances
    CLIPS="1 2"; BONES="5"; DIRS="0 90 180 270"; IMPULSES="50 90"; KEEPS="0" ;;
  fresh228k)
    # Round 228: hits at bones, from sides and with impulses that have not run, both stances
    CLIPS="1 2"; BONES="5 4 1"; DIRS="11.25 56.25 101.25 146.25 191.25 236.25 281.25 326.25"
    IMPULSES="60 80 100 120"; KEEPS="0" ;;
  *) echo "no set $G"; exit 1 ;;
esac
B=$W/box3d; O=$W/vb/$V; R=$W/res/$V
[ -f "$O/libnebenan.a" ] || { echo "no library of $V"; exit 1; }
NOKEEP=$(grep -q "bool keepStance;" "$H/include/nebenan/types.h" || echo "-DCATCH_NO_KEEP")
gcc -O2 -DNDEBUG -std=gnu17 $NOKEEP -o "$R/catch222" "$M/catch222.c" -I"$H/include" -I"$H/demo" -isystem "$H/extern/box3d/include" \
  -isystem "$B/extern/box3d/src" "$O/libnebenan.a" "$B/extern/box3d/src/libbox3d.a" -lm -lpthread || exit 1
for c in $CLIPS; do for b in $BONES; do for d in $DIRS; do for i in $IMPULSES; do for k in $KEEPS; do
  echo "$c $b $d $i $k"; done; done; done; done; done |
  xargs -P 4 -L 1 sh -c '"$0" "$1" "$2" "$3" "$4" "$5" '"$G" "$R/catch222" | sort > "$R/catch222.$G.jsonl"
echo "$V $G: $(wc -l < "$R/catch222.$G.jsonl") runs"
