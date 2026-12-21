#!/bin/bash
# joints_hold.sh out: the motions the library plays after the banks of Training 8d, as tools/protomotions/training8.sh
# plays them in step 3: 30 styles, steered at random, hard and as by a gamepad, 4 figures for 60 s each. With the
# measuring copy of joints_hold.patch (git apply on the commit named in the README of this folder, nebenan_match_check
# built in build-sim) every run writes a log of the ball joints past their limits to out/log, see joints_log.py; the
# recordings go to out/bin, see rest_bins.py and joints_ankle.py.
#
# CHECK   the binary, default build-sim/bin/nebenan_match_check of the folder this is called in
# BANKS   the banks, default ~/v8d/banks
# MODE    NB_JOINTS_MODE of the measuring copy: 0 as the library (default), 1 every ball joint keeps the largest shares
#         of its twist and its swing with which it lies no farther past its limits than it may, 2 a thigh turns with its
#         leg about the line from hip to ankle instead, 3 as 2 and the shares for what that leaves, 4 as 1 without the
#         thighs, 5 as 1 with the turn of the leg for the twist of the thigh
# RULE    NB_JOINTS_RULE: 1 a joint may lie as far past a limit as its frame or as the fading rest of what it had in
#         the pose the offsets started from (default), 0 as far as its frame only
# NB_JOINTS_EDGE from the environment: 1 holds mode 1 at the edge, as nbMatchHoldJoints in the library does; the
#         library plays as NB_JOINTS_EDGE=1 MODE=1 to the byte
# JOBS    runs at a time, default 10
O=$1
ALL=Neutral,Angry,Proud,Strutting,Depressed,Elated,Old,Rushed,Heavyset,Followed,CrowdAvoidance,BigSteps,ArmsBySide
ALL=$ALL,HandsInPockets,ArmsBehindBack,ArmsFolded,Akimbo,BentForward,Crouched,Stiff,Tiptoe,StartStop,LeanBack,Drunk
ALL=$ALL,LimpLeft,LimpRight,Swat,ShieldedLeft,ShieldedRight,Punch
mkdir -p "$O/bin" "$O/tmp" "$O/log"
export O MODE=${MODE:-0} RULE=${RULE:-1} BANKS=${BANKS:-$HOME/v8d/banks}
export CHECK=${CHECK:-$PWD/build-sim/bin/nebenan_match_check}
i=0
for s in ${ALL//,/ }; do
	echo "$s $((301 + i)) random"
	echo "$s $((401 + i)) hard"
	echo "$s $((501 + i)) pad"
	i=$((i + 1))
done | xargs -P "${JOBS:-10}" -L 1 bash -c '
	tag=$0_$2
	mkdir -p "$O/tmp/$tag"
	mode=$2
	[ "$mode" = random ] && mode=
	NB_JOINTS_MODE=$MODE NB_JOINTS_RULE=$RULE NB_JOINTS_LOG="$O/log/$tag.txt" nice -n 15 "$CHECK" \
		--bank "$BANKS/$0.nbbank" corpus "$O/tmp/$tag" 4 60 "$1" $mode > "$O/tmp/$tag.log" 2>&1
	for f in "$O/tmp/$tag"/library_bank_*.bin; do
		mv "$f" "$O/bin/${0}_${2}_$(basename "$f" | sed s/library_bank_//)"
	done'
echo "$O: $(ls "$O/bin" | wc -l) recordings, $(ls "$O/log" | wc -l) logs"
