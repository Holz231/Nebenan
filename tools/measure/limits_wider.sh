#!/bin/bash
# Wider limits of shoulder, hip and trunk, see limits_wider.patch and the README of this folder.
# limits_wider.sh WORKTREE TRACKER BANKS GETUP OUT
#   WORKTREE  a second worktree with limits_wider.patch applied, build-sim built in it with nebenan_match_check and
#             nebenan_limit_check, and build-unit with nebenan_test
#   TRACKER   the network, as export_tracker.py writes it
#   BANKS     the folder with the banks of the styles (.nbbank)
#   GETUP     the bank to get up
#   OUT       where the runs go
# VARIANTS, GETUP_SEEDS, SEEDS and STYLES from the environment; by default those of 20 December 2026, but for the
# shoulder: measured as arm90 NB_LIM_ARM_OUT=90 against the library at 60, it turns 90 degrees out in the library since
# that day, and arm60 is the shoulder of before. The wrist bent back was measured the same day with
# VARIANTS="hand90 NB_LIM_HAND_BACK=90" against the library at 70; it bends 90 back in the library since that evening,
# and VARIANTS="hand70 NB_LIM_HAND_BACK=70" is the wrist of before, see "Handgelenk 90° nach hinten" in
# docs/Roadmap.md. A variant is a
# name and its switches, variants are separated by semicolons. "now" is the copy without a switch, which runs bit for
# bit as the library. Per variant: the frames more than 5 degrees past in OUT/count, the unit tests in OUT/unit (they go
# on past failures, and a changed hash only prints), getting up after the bank without a network, 48 falls a seed, in
# OUT/getup, then the network under strong pushes in OUT/net. foot_deep.py OUT/net/now OUT/net/VARIANT evaluates the
# pushes.
W=$1; T=$2; B=$3; G=$4; OUT=$5
[ -x "$W/build-sim/bin/nebenan_match_check" ] && [ -f "$T" ] && [ -d "$B" ] && [ -f "$G" ] && [ -n "$OUT" ] || {
	echo "limits_wider.sh WORKTREE TRACKER BANKS GETUP OUT"; exit 1; }
VARIANTS=${VARIANTS:-"arm60 NB_LIM_ARM_OUT=60; hip90 NB_LIM_HIP_OUT=90;
	trunk92 NB_LIM_BELLY_FWD=31 NB_LIM_RIBS_FWD=31 NB_LIM_LOWER_CHEST_FWD=18 NB_LIM_CHEST_FWD=12"}
GETUP_SEEDS=${GETUP_SEEDS:-"9151 9152"}
SEEDS=${SEEDS:-"12007 12037 12041 12043 12049 12071 12073 12097 12101 12107 12109 12113 12119 12143"}
STYLES=${STYLES:-"Neutral Angry Old Proud Drunk Crouched March Zombie OnPhoneLeft BentKnees LeanLeft WideLegs"}
JOBS=${JOBS:-$(( $(nproc) - 1 ))}
X="$W/build-sim/bin/nebenan_match_check"
mkdir -p "$OUT/count" "$OUT/unit" "$OUT/getup" "$OUT/net"
names="now"
: > "$OUT/variants.txt"
echo "now" >> "$OUT/variants.txt"
while IFS= read -r -d ';' v || [ -n "$v" ]; do
	v=$(echo $v); [ -n "$v" ] || continue
	echo "$v" >> "$OUT/variants.txt"; names="$names ${v%% *}"
done <<< "$VARIANTS"
# switches NAME: the switches of a variant into the environment
switches() { for a in $(grep "^$1\( \|$\)" "$OUT/variants.txt" | cut -s -d' ' -f2-); do export "$a"; done; }
for v in $names; do
	( switches $v
	  "$W/build-sim/bin/nebenan_limit_check" "$G" > "$OUT/count/${v}_getup.txt" 2>&1
	  "$W/build-sim/bin/nebenan_limit_check" "$B"/*.nbbank > "$OUT/count/${v}_styles.txt" 2>&1
	  [ -x "$W/build-unit/bin/nebenan_test" ] && ( cd "$W" && nice ./build-unit/bin/nebenan_test > "$OUT/unit/$v.txt" 2>&1 )
	  for seed in $GETUP_SEEDS; do
		mkdir -p "$OUT/getup/${v}_$seed"
		nice "$X" --bank "$B/Neutral.nbbank" --getup "$G" getup "$OUT/getup/${v}_$seed" 48 $seed \
			> "$OUT/getup/${v}_$seed.out" 2>&1
	  done ) &
done
wait
for v in $names; do
	echo "$v: getup bank $(grep '^all:' "$OUT/count/${v}_getup.txt" | sed 's/.*frames, //'), styles" \
		"$(grep '^all:' "$OUT/count/${v}_styles.txt" | sed 's/.*frames, //')"
	[ -f "$OUT/unit/$v.txt" ] && echo "   unit tests: $(grep -c 'test failed' "$OUT/unit/$v.txt") failed" \
		"$(grep 'test failed' "$OUT/unit/$v.txt" | sed 's/.*failed: //' | tr '\n' ' ')," \
		"$(grep -c 'condition false.*[Hh][Aa][Ss][Hh]' "$OUT/unit/$v.txt") hashes changed"
	for seed in $GETUP_SEEDS; do echo "   getup $seed: $(tail -1 "$OUT/getup/${v}_$seed.out")"; done
done
for v in $names; do mkdir -p "$OUT/net/$v"; for s in $SEEDS; do for st in $STYLES; do for k in pad random; do
	echo "$v $k $s $st"
done; done; done; done | xargs -P "$JOBS" -L 1 bash -c '
v=$0; k=$1; s=$2; st=$3; o="'"$OUT"'/net/$v/${k:0:1}${s}_$st"
[ -s "$o.out" ] && grep -q "^bones at the end" "$o.out" && exit 0
for a in $(grep "^$v\( \|$\)" "'"$OUT"'/variants.txt" | cut -s -d" " -f2-); do export "$a"; done
nice "'"$X"'" --track "'"$T"'" --bank "'"$B"'/$st.nbbank" --push 1.2 0.2 1.0 1.5 4 $k 6 30 $s > "$o.out" 2> "$o.err"'
echo "done $(date +%H:%M)"
