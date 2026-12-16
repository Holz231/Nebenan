#!/bin/bash
# The ankle at several limits, toes in and out, with a network under strong pushes, see foot_limit.patch and the README
# of this folder. foot_limit.sh WORKTREE TRACKER BANKS OUT
#   WORKTREE  a second worktree with foot_limit.patch applied and nebenan_match_check built in build-sim
#   TRACKER   the network, as export_tracker.py writes it
#   BANKS     the folder with the banks of the styles (.nbbank)
#   OUT       where the runs go, one folder a limit
# LIMITS (degrees) and SEEDS from the environment; by default those of 16 December 2026. Each run once (NB_ONCE), every
# push recorded (NB_PUSHREC). foot_limit.py OUT evaluates them.
W=$1; T=$2; B=$3; OUT=$4
[ -x "$W/build-sim/bin/nebenan_match_check" ] && [ -f "$T" ] && [ -d "$B" ] && [ -n "$OUT" ] || {
	echo "foot_limit.sh WORKTREE TRACKER BANKS OUT"; exit 1; }
LIMITS=${LIMITS:-"25 40 30 35"}
SEEDS=${SEEDS:-"31 67 97 131 173 211 251 293 337 379 419 461 503 547 601 643 683 727 769 811 853 907 947 991 1031 1069 1109 1151"}
STYLES=${STYLES:-"Neutral Angry Old Proud Drunk Crouched March Zombie OnPhoneLeft BentKnees LeanLeft WideLegs"}
JOBS=${JOBS:-$(( $(nproc) - 1 ))}
for v in $LIMITS; do mkdir -p "$OUT/$v"; for s in $SEEDS; do for st in $STYLES; do for k in pad random; do
	echo "$v $k $s $st"
done; done; done; done | xargs -P "$JOBS" -L 1 bash -c '
v=$0; k=$1; s=$2; st=$3; o="'"$OUT"'/$v/${k:0:1}${s}_$st"
[ -s "$o.out" ] && grep -q "^bones at the end" "$o.out" && exit 0
NB_FOOT_SWINGY=$v NB_ONCE=1 NB_PUSHREC=1 nice "'"$W"'/build-sim/bin/nebenan_match_check" --track "'"$T"'" \
	--bank "'"$B"'/$st.nbbank" --push 1.2 0.2 1.0 1.5 4 $k 6 30 $s > "$o.out" 2> "$o.err"'
echo "done $(date +%H:%M)"
