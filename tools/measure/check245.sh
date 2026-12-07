#!/bin/bash
# check245.sh variant set: swing245.c against the library of the variant (out/vb/<variant>, see build.sh), once for each
# run of the set, into out/res/<variant>/swing245.<set>.txt: a line RUN with the run as the set has it, then what
# swing245.c prints. A run is speed:kick:lift:toe:shift:walk, the speed in m/s, the angles in degrees, the shift in
# milliseconds and how much of the angles the slower clip gets, see KICK, LIFT, TOE, SHIFT and WALK in swing245.c.
# eval245.py reads it.
. "$(dirname "$0")/common.sh"
V=$1; G=$2
case $G in
  dev245)
    # Round 245, for development: runs after the faster clip with the knees bent farther, with the thighs ahead and
    # the toes down as well, walks after the slower clip with the same, both with the marks of the clips a keyframe
    # late and early, and both speeds with the clips as the library records them
    RUNS="4.8:30:0:0:0:0.33 4.0:30:0:0:0:0.33 4.4:20:0:0:0:0.33 4.8:26:10:12:0:0.33 4.2:26:10:12:0:0.33 4.8:0:14:18:0:0.33"
    RUNS="$RUNS 1.6:12:0:0:0:1 1.2:12:0:0:0:1 1.6:10:7:9:0:1 1.3:10:7:9:0:1 4.8:26:10:12:17:0.33 4.8:26:10:12:-17:0.33"
    RUNS="$RUNS 1.6:10:7:9:17:1 1.6:10:7:9:-17:1 4.8:0:0:0:17:0.33 1.6:0:0:0:-17:1 4.8:0:0:0:0:0.33 1.6:0:0:0:0:1" ;;
  fresh245)
    # Round 245: speeds, angles and shifts that have not run
    RUNS="4.2337:27:0:0:0:0.33 4.7537:34:0:0:0:0.33 4.5137:23:11:14:0:0.33 5.0637:23:11:14:0:0.33 4.3737:0:13:16:0:0.33"
    RUNS="$RUNS 1.3637:11:0:0:0:1 1.7937:13:0:0:0:1 1.5837:9:8:10:0:1 1.4437:9:8:10:0:1 4.6237:23:11:14:21:0.33"
    RUNS="$RUNS 4.9037:23:11:14:-13:0.33 1.5637:9:8:10:21:1 1.6937:9:8:10:-13:1 4.5737:0:0:0:21:0.33 1.4937:0:0:0:-13:1"
    RUNS="$RUNS 4.6637:0:0:0:0:0.33 1.5437:0:0:0:0:1" ;;
  dev246)
    # Round 246, for development: after the walk and the run of 100STYLE, demo/style_walk.h and demo/style_run.h
    # (REAL), without their root as the demo has them, at the speeds of the two clips and from a slow walk to a run
    export REAL=1 ROOT=0
    RUNS="0.939:0:0:0:0:1 1.918:0:0:0:0:1 0.6:0:0:0:0:1 1.3:0:0:0:0:1 1.6:0:0:0:0:1 2.4:0:0:0:0:1 3.2:0:0:0:0:1"
    RUNS="$RUNS 4.0:0:0:0:0:1 4.8:0:0:0:0:1" ;;
  dev246w)
    # Round 246, for development: the walk of 100STYLE with the run of the library (REAL=2), as the demo has it
    export REAL=2 ROOT=0
    RUNS="0.939:0:0:0:0:1 0.6:0:0:0:0:1 1.0:0:0:0:0:1 1.3:0:0:0:0:1 1.6:0:0:0:0:1 1.918:0:0:0:0:1 2.4:0:0:0:0:1"
    RUNS="$RUNS 3.2:0:0:0:0:1 4.0:0:0:0:0:1 4.8:0:0:0:0:1" ;;
  *) echo "no set $G"; exit 1 ;;
esac
B=$W/box3d; O=$W/vb/$V; R=$W/res/$V
[ -f "$O/libnebenan.a" ] || { echo "no library of $V"; exit 1; }
mkdir -p "$R"
BIN="$R/swing245"
gcc -O2 -DNDEBUG -std=gnu17 -o "$BIN" "$M/swing245.c" -I"$T/include" -I"$T/demo" -isystem "$T/extern/box3d/include" \
  -isystem "$B/extern/box3d/src" "$O/libnebenan.a" "$B/extern/box3d/src/libbox3d.a" -lm -lpthread || exit 1
OUT="$R/swing245.$G.txt"
: > "$OUT.part"
for r in $RUNS; do
  IFS=: read -r speed kick lift toe shift walk <<< "$r"
  echo "RUN $speed $kick $lift $toe $shift $walk" >> "$OUT.part"
  KICK=$kick LIFT=$lift TOE=$toe SHIFT=$shift WALK=$walk "$BIN" "$speed" 8 >> "$OUT.part" || { echo "run $r failed"; exit 1; }
done
mv "$OUT.part" "$OUT"
grep -c "^RUN" "$OUT" | sed "s/^/$V $G: runs /"
