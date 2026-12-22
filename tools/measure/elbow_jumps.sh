#!/bin/bash
# elbow_jumps.sh out: the motions the library plays after the banks of Training 8d, as rest_offsets.sh plays them, with
# the measuring copy of elbow_jumps.patch (git apply on 589e1a6 in a second worktree, nebenan_match_check built in
# build-sim): every run logs each jump of the bank and both elbows in every update to out/log, see elbow_jumps.py; the
# recordings go to out/bin.
#
# CHECK   the binary, default build-sim/bin/nebenan_match_check of the folder this is called in
# BANKS   the banks, default ~/v8d/banks
# HOLD    1: hinges held at their limits, as the library; 0: not held; 2: held, and the offset fades on from there
O=$1
ALL=Neutral,Angry,Proud,Strutting,Depressed,Elated,Old,Rushed,Heavyset,Followed,CrowdAvoidance,BigSteps,ArmsBySide
ALL=$ALL,HandsInPockets,ArmsBehindBack,ArmsFolded,Akimbo,BentForward,Crouched,Stiff,Tiptoe,StartStop,LeanBack,Drunk
ALL=$ALL,LimpLeft,LimpRight,Swat,ShieldedLeft,ShieldedRight,Punch
mkdir -p "$O/bin" "$O/tmp" "$O/log"
export O HOLD=${HOLD:-1} BANKS=${BANKS:-$HOME/v8d/banks}
export CHECK=${CHECK:-$PWD/build-sim/bin/nebenan_match_check}
i=0
for s in ${ALL//,/ }; do
	echo "$s $((301 + i)) random"
	echo "$s $((401 + i)) hard"
	echo "$s $((501 + i)) pad"
	i=$((i + 1))
done | xargs -P 10 -L 1 bash -c '
	tag=$0_$2
	mkdir -p "$O/tmp/$tag"
	mode=$2
	[ "$mode" = random ] && mode=
	NB_ELBOW_ALL=1 NB_ELBOW_HOLD=$HOLD NB_ELBOW_LOG="$O/log/$tag.txt" nice -n 15 "$CHECK" \
		--bank "$BANKS/$0.nbbank" corpus "$O/tmp/$tag" 4 60 "$1" $mode > "$O/tmp/$tag.log" 2>&1
	for f in "$O/tmp/$tag"/library_bank_*.bin; do
		mv "$f" "$O/bin/${0}_${2}_$(basename "$f" | sed s/library_bank_//)"
	done'
echo "$O: $(ls "$O/bin" | wc -l) recordings, $(ls "$O/log" | wc -l) logs"
