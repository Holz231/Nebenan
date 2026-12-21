#!/bin/bash
# rest_offsets.sh out: the motions the library plays after the banks of Training 8d, as tools/protomotions/training8.sh
# plays them in step 3: 30 styles, steered at random, hard and as by a gamepad, 4 figures for 60 s each. With the
# measuring copy of rest_offsets.patch (git apply on the commit named in the README of this folder, nebenan_match_check
# built in build-sim) every run writes a log of the joints past their limits to out/log, see rest_log.py; the recordings
# go to out/bin, see rest_bins.py.
#
# CHECK   the binary, default build-sim/bin/nebenan_match_check of the folder this is called in
# BANKS   the banks, default ~/v8d/banks
# HOLD    0: the hinges are not held, as the library of 69bcbe8 (NB_REST_HOLD, measuring copy only)
# MODE    1: every joint takes the largest share of its offset with which it lies no farther past its limits than its
#         frame, 2: the hinges only (NB_REST_MODE, measuring copy only)
O=$1
ALL=Neutral,Angry,Proud,Strutting,Depressed,Elated,Old,Rushed,Heavyset,Followed,CrowdAvoidance,BigSteps,ArmsBySide
ALL=$ALL,HandsInPockets,ArmsBehindBack,ArmsFolded,Akimbo,BentForward,Crouched,Stiff,Tiptoe,StartStop,LeanBack,Drunk
ALL=$ALL,LimpLeft,LimpRight,Swat,ShieldedLeft,ShieldedRight,Punch
mkdir -p "$O/bin" "$O/tmp" "$O/log"
export O MODE=${MODE:-0} HOLD=${HOLD:-1} BANKS=${BANKS:-$HOME/v8d/banks}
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
	NB_REST_MODE=$MODE NB_REST_HOLD=$HOLD NB_REST_LOG="$O/log/$tag.txt" nice -n 15 "$CHECK" \
		--bank "$BANKS/$0.nbbank" corpus "$O/tmp/$tag" 4 60 "$1" $mode > "$O/tmp/$tag.log" 2>&1
	for f in "$O/tmp/$tag"/library_bank_*.bin; do
		mv "$f" "$O/bin/${0}_${2}_$(basename "$f" | sed s/library_bank_//)"
	done'
echo "$O: $(ls "$O/bin" | wc -l) recordings, $(ls "$O/log" | wc -l) logs"
