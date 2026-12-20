#!/bin/bash
# The toes turned in farther with the knee bent deep, see foot_deep.patch and the README of this folder.
# foot_deep.sh WORKTREE TRACKER BANKS GETUP OUT
#   WORKTREE  a second worktree with foot_deep.patch applied and nebenan_match_check built in build-sim
#   TRACKER   the network, as export_tracker.py writes it
#   BANKS     the folder with the banks of the styles (.nbbank)
#   GETUP     the bank to get up
#   OUT       where the runs go
# DEEP (degrees), GETUP_SEEDS, SEEDS and STYLES from the environment; by default those of 20 December 2026. Twice each,
# "now" without the switch, which runs bit for bit as the library, and "deep" with it: getting up after the bank without
# a network, 48 falls a seed, in OUT/getup, then the network under strong pushes in OUT/net. foot_deep.py OUT/net/now
# OUT/net/deep evaluates the pushes.
W=$1; T=$2; B=$3; G=$4; OUT=$5
[ -x "$W/build-sim/bin/nebenan_match_check" ] && [ -f "$T" ] && [ -d "$B" ] && [ -f "$G" ] && [ -n "$OUT" ] || {
	echo "foot_deep.sh WORKTREE TRACKER BANKS GETUP OUT"; exit 1; }
DEEP=${DEEP:-55}
GETUP_SEEDS=${GETUP_SEEDS:-"9151 9152"}
SEEDS=${SEEDS:-"12007 12037 12041 12043 12049 12071 12073 12097 12101 12107 12109 12113 12119 12143"}
STYLES=${STYLES:-"Neutral Angry Old Proud Drunk Crouched March Zombie OnPhoneLeft BentKnees LeanLeft WideLegs"}
JOBS=${JOBS:-$(( $(nproc) - 1 ))}
X="$W/build-sim/bin/nebenan_match_check"
for seed in $GETUP_SEEDS; do for v in now deep; do
	mkdir -p "$OUT/getup/${v}_$seed"
	( [ $v = deep ] && export NB_FOOT_DEEP_IN=$DEEP
	  nice "$X" --bank "$B/Neutral.nbbank" --getup "$G" getup "$OUT/getup/${v}_$seed" 48 $seed \
		> "$OUT/getup/${v}_$seed.out" 2>&1 ) &
done; done
wait
for seed in $GETUP_SEEDS; do for v in now deep; do echo "getup $v $seed: $(tail -1 "$OUT/getup/${v}_$seed.out")"; done; done
for v in now deep; do mkdir -p "$OUT/net/$v"; for s in $SEEDS; do for st in $STYLES; do for k in pad random; do
	echo "$v $k $s $st"
done; done; done; done | xargs -P "$JOBS" -L 1 bash -c '
v=$0; k=$1; s=$2; st=$3; o="'"$OUT"'/net/$v/${k:0:1}${s}_$st"
[ -s "$o.out" ] && grep -q "^bones at the end" "$o.out" && exit 0
[ $v = deep ] && export NB_FOOT_DEEP_IN='"$DEEP"'
nice "'"$X"'" --track "'"$T"'" --bank "'"$B"'/$st.nbbank" --push 1.2 0.2 1.0 1.5 4 $k 6 30 $s > "$o.out" 2> "$o.err"'
echo "done $(date +%H:%M)"
