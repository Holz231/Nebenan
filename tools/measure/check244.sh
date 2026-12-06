#!/bin/bash
# check244.sh variant set: swing244.c against the library of the variant (out/vb/<variant>, see build.sh), once for each
# run of the set, into out/res/<variant>/swing244.<set>.txt: a line RUN with the speed in m/s and the two kicks in
# degrees, see KICK and KICKWALK in swing244.c, then what swing244.c prints. eval244.py reads it.
. "$(dirname "$0")/common.sh"
V=$1; G=$2
case $G in
  dev244)
    # Round 244, for development: runs with the knees of the faster clip bent 30 degrees farther, walks with those of
    # the slower clip 25 degrees farther, and both speeds with the clips as the library records them
    RUNS="4.8:30:0 4.0:30:0 4.4:20:0 1.6:0:25 1.2:0:25 4.8:0:0 1.6:0:0" ;;
  fresh244)
    # Round 244: speeds and kicks that have not run
    RUNS="4.2123:24:0 4.4181:37:0 4.6423:24:0 4.8623:37:0 5.0723:24:0 1.3469:0:22 1.5769:0:28 1.8223:0:22 4.5323:0:0"
    RUNS="$RUNS 1.4381:0:0" ;;
  *) echo "no set $G"; exit 1 ;;
esac
B=$W/box3d; O=$W/vb/$V; R=$W/res/$V
[ -f "$O/libnebenan.a" ] || { echo "no library of $V"; exit 1; }
mkdir -p "$R"
BIN="$R/swing244"
gcc -O2 -DNDEBUG -std=gnu17 -o "$BIN" "$M/swing244.c" -I"$T/include" -isystem "$T/extern/box3d/include" \
  -isystem "$B/extern/box3d/src" "$O/libnebenan.a" "$B/extern/box3d/src/libbox3d.a" -lm -lpthread || exit 1
OUT="$R/swing244.$G.txt"
: > "$OUT.part"
for r in $RUNS; do
  IFS=: read -r speed kick kickwalk <<< "$r"
  echo "RUN $speed $kick $kickwalk" >> "$OUT.part"
  KICK=$kick KICKWALK=$kickwalk "$BIN" "$speed" 8 >> "$OUT.part" || { echo "run $r failed"; exit 1; }
done
mv "$OUT.part" "$OUT"
grep -c "^RUN" "$OUT" | sed "s/^/$V $G: runs /"
