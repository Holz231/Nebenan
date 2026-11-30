#!/bin/bash
# check202.sh variant [set]: stance202.c against the library of a variant, see build.sh, for every stance and every walk
# of a set, one line of JSON each into out/res/<variant>/stance202.<set>.jsonl. A stance is
# back:ahead:wide:out:drop:rootBack:yaw:side and a walk speed:angle:face, see stance202.c.
# The groups dev206 and fresh206 of round 206 run with UPPER=1, the upper body of the fighting stance of the demo.
. "$(dirname "$0")/common.sh"
V=$1; G=${2:-dev}
case $G in
  dev)
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.20:0:0:0:0:0:0:0 0:0:0.12:20:0.03:0:0:1"
    STANCES="$STANCES 0.40:0.15:0.05:60:0.06:0.05:25:0 0.10:0.05:0.02:15:0:0.03:5:1"
    WALKS="1.4:0:1 1.4:0:0 1.0:180:0 1.2:90:0 1.2:-90:0 0.8:45:0 2.0:0:1 3.5:0:1" ;;
  dev206)
    # Round 206: the stances and walks of dev with the upper body of the fighting stance of the demo, see UPPER
    export UPPER=1
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.20:0:0:0:0:0:0:0 0:0:0.12:20:0.03:0:0:1"
    STANCES="$STANCES 0.40:0.15:0.05:60:0.06:0.05:25:0 0.10:0.05:0.02:15:0:0.03:5:1"
    WALKS="1.4:0:1 1.4:0:0 1.0:180:0 1.2:90:0 1.2:-90:0 0.8:45:0 2.0:0:1 3.5:0:1" ;;
  fresh206)
    export UPPER=1
    STANCES="0.28:0.06:0.05:35:0.03:0.07:15:0 0.16:0.04:0.02:20:0.01:0.03:8:1 0.36:0.10:0.08:50:0.05:0.09:22:1"
    STANCES="$STANCES 0.08:0.14:0.04:10:0.02:0.02:4:0 0.24:0:0.06:30:0.04:0.06:16:1"
    WALKS="1.3:0:1 0.9:0:0 1.1:170:0 1.0:75:0 1.2:-70:0 0.7:-30:0 2.2:0:1 3.3:10:1" ;;
  fresh202)
    STANCES="0.25:0.05:0.04:30:0.02:0.06:10:0 0.15:0.10:0:0:0.05:0:0:1 0.35:0:0.10:50:0.03:0.10:20:1"
    STANCES="$STANCES 0.05:0.05:0.08:35:0:0.02:8:0 0:0.20:0.03:10:0.04:0.04:15:1"
    WALKS="1.6:0:1 1.1:0:0 0.9:180:0 1.3:60:0 1.0:-120:0 0.6:-45:0 2.4:0:1 3.0:20:1" ;;
  fresh205)
    STANCES="0.22:0.08:0.03:25:0.03:0.05:12:1 0.32:0.04:0.06:40:0.05:0.08:18:0 0.12:0.12:0:0:0.02:0:0:0"
    STANCES="$STANCES 0.18:0:0.09:55:0:0.04:6:1 0:0.15:0.05:20:0.03:0.02:10:0"
    WALKS="1.2:180:0 0.8:150:0 1.1:-150:0 1.3:120:0 0.9:-100:0 1.5:0:1 1.0:30:0 3.2:0:1" ;;
  *) echo "no set $G"; exit 1 ;;
esac
B=$W/box3d; O=$W/vb/$V; R=$W/res/$V
[ -f "$O/libnebenan.a" ] || { echo "no library of $V"; exit 1; }
gcc -O2 -DNDEBUG -std=gnu17 -o "$R/stance202" "$M/stance202.c" -I"$T/include" -I"$T/demo" -isystem "$T/extern/box3d/include" \
  -isystem "$B/extern/box3d/src" "$O/libnebenan.a" "$B/extern/box3d/src/libbox3d.a" -lm -lpthread || exit 1
for s in $STANCES; do for w in $WALKS; do echo "$s $w"; done; done |
  xargs -P 4 -L 1 sh -c '"$0" "$1" "$2" '"$G" "$R/stance202" | sort > "$R/stance202.$G.jsonl"
echo "$V $G: $(wc -l < "$R/stance202.$G.jsonl") runs"
