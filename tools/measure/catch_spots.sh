#!/bin/bash
# Two sets of banks under one network, the same seeds and steering, with catch_spots.patch, see the README of this
# folder. catch_spots.sh WORKTREE TRACKER BANKS_A BANKS_B OUT
#   WORKTREE  a second worktree with catch_spots.patch applied and nebenan_match_check built in build-sim
#   TRACKER   the network, as export_tracker.py writes it
#   BANKS_A   a folder with the banks of the styles (.nbbank), as before a change
#   BANKS_B   the same styles after it
#   OUT       where the runs go: OUT/a and OUT/b, a folder a style, per run the summary of match_check (.out), of its
#             first pass every jump of the bank and every catch (.j), and how often the error the catch looks at rose
#             over 0.3 and over 0.4 m and the number of catches (.ep)
# STYLES, SEEDS and JOBS from the environment; by default those of 19 December 2026. catch_spots.py OUT evaluates them.
W=$1; T=$2; A=$3; B=$4; OUT=$5
X="$W/build-sim/bin/nebenan_match_check"
[ -x "$X" ] && [ -f "$T" ] && [ -d "$A" ] && [ -d "$B" ] && [ -n "$OUT" ] || {
	echo "catch_spots.sh WORKTREE TRACKER BANKS_A BANKS_B OUT"; exit 1; }
STYLES=${STYLES:-"Old LimpLeft LimpRight StartStop ArmsBySide Neutral"}
SEEDS=${SEEDS:-"6007 6047 6089 6131 6173 6217 6257 6299 6343 6389 6449 6491 6547 6599 6653 6701 6761 6803 6857 6899 6947
6991 7039 7079 7121 7177 7219 7283 7331 7393 7433 7477 7517 7559 7603 7643 7687 7727 7789 7829 7873 7919 7963 8009 8053 8093
8147 8191 8231 8273 8317 8363 8419 8461 8501 8543 8597 8641 8681 8731 8779 8819 8861 8923 8963 9007 9049 9091 9133 9173 9221
9277 9319 9371 9413 9461 9511 9551 9601 9643 9689 9733 9781 9829"}
JOBS=${JOBS:-$(( $(nproc) - 1 ))}
for s in $SEEDS; do for st in $STYLES; do for v in a b; do for k in pad random; do
	echo "$v $k $s $st"
done; done; done; done | xargs -P "$JOBS" -L 1 bash -c '
v=$0; k=$1; s=$2; st=$3; d="'"$OUT"'/$v/$st"; o="$d/${k:0:1}$s"
mkdir -p "$d"; [ -s "$o.ep" ] && exit 0
[ $v = a ] && b="'"$A"'/$st.nbbank" || b="'"$B"'/$st.nbbank"
NB_DIAG_PLAY=2 nice "'"$X"'" --track "'"$T"'" --bank "$b" $k 6 30 $s 2>&1 > "$o.out" | awk -v j="$o.j" "
BEGIN { last = -1; first = 1 }
\$1 == \"P\" { u = \$2 + 0; if (u < last) first = 0; if (!first) next; last = u; l = \$3 + 0
	if (l >= 0.4 && !in4) { e4++; in4 = 1 } else if (l < 0.4) in4 = 0
	if (l >= 0.3 && !in3) { e3++; in3 = 1 } else if (l < 0.3) in3 = 0
	next }
\$1 == \"JUMP\" && first { print > j; next }
\$1 == \"CATCH\" && first { c++; print > j; next }
END { print e3 + 0, e4 + 0, c + 0 }" > "$o.ep.part" && mv "$o.ep.part" "$o.ep"'
echo "done $(date +%H:%M)"
