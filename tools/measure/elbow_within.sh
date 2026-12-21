#!/bin/bash
# elbow_within.sh: the elbows stretched past their limit turned back in a measuring copy of the conversion, and what
# that changes: the copy checked against the data on disk, CMU and the styles converted with the step, the banks
# against those of now, the bank to get up without a network, the network of training 6 under strong pushes. Nothing of
# the repo and none of the data change; everything goes to $O. About an hour with 10 jobs. 21 December 2026, see
# "Überstreckte Ellbogen" in docs/Roadmap.md.
#
#   NEBENAN=~/nb-t8 O=~/t8/elbow bash tools/measure/elbow_within.sh
#
# A short run to try it, two styles and one seed, about 10 minutes (BANKS a folder with only those two banks):
#   BANKS=~/t8/elbow/two NET_STYLES=LeanBack REC_STYLES=LeanBack SEEDS=12007 O=~/t8/elbow/try bash …/elbow_within.sh
set -uo pipefail
NEBENAN=${NEBENAN:-$HOME/nb-t8}
O=${O:-$HOME/t8/elbow}
P=${PYTHON:-$HOME/ProtoMotions/.venv/bin/python}
STYLE100=${STYLE100:-$HOME/100STYLE/100STYLE}
CMU=${CMU:-$HOME/data/cmu}
BANKS=${BANKS:-$HOME/v8d/banks}
WALK=${WALK:-$HOME/v8d/banks/Neutral.nbbank}
NET=${NET:-$HOME/r4/t6_8000/t6_avg.bin}
JOBS=${JOBS:-10}
# the 12 styles with the most elbows past their limit, and the four the recording before arms_out is written for
MOST="LeanBack CrowdAvoidance ArmsBySide Depressed Stiff Angry Rushed Followed BigSteps Elated Zombie Strutting"
NET_STYLES=${NET_STYLES:-$MOST}
REC_STYLES=${REC_STYLES:-CrowdAvoidance LeanBack ArmsBySide Depressed}
SEEDS=${SEEDS:-12007 12037 12041 12043 12049 12071 12073 12097 12101 12107 12109 12113 12119 12143}
M=$NEBENAN/tools/measure
C=$O/copy
export NEBENAN_SIM_LIBRARY=$NEBENAN/build-sim/bin/libnebenan_sim.so
mkdir -p $O
NAMES=$(ls $BANKS/*.nbbank | xargs -n 1 basename | sed 's/.nbbank//')
STYLES=$(echo $NAMES | tr ' ' ',')

echo "== the elbows of the data of now"
gcc -O2 -DNDEBUG -std=c17 -I $NEBENAN/include -I $NEBENAN/extern/box3d/include $M/joint_dump.c \
	$NEBENAN/build-sim/src/libnebenan.a $NEBENAN/build-sim/extern/box3d/src/libbox3d.a -lm -lpthread \
	-o $O/joint_dump || exit 1
rm -rf $O/dump; mkdir -p $O/dump
dump() {
	n=$(basename "$2" .nbbank)
	nice -n 12 $O/joint_dump "$2" | awk -F'\t' -v b="$n" 'NR > 1 && $5 >= 7 && $5 <= 12 { print b "\t" $0 }' \
		> $O/dump/"$1"_"$n".tsv
}
dump getup $CMU/getup.nbbank
# banks of the 15 motions of CMU and of CrowdDNA, where there are any
[ -n "${CMU_BANK:-}" ] && dump cmu $CMU_BANK
[ -n "${CROWD_BANK:-}" ] && dump crowd $CROWD_BANK
for b in $BANKS/*.nbbank; do dump style $b; done
$P -I $M/elbow_past.py $O/dump
$P -I $M/elbow_file.py $NEBENAN $O/dump $STYLE100 $JOBS $NAMES

echo "== turned back on the banks as they are, two ways"
$P -I $M/elbow_within.py $NEBENAN $O/v1 $JOBS $CMU/getup.nbbank $BANKS/*.nbbank
$P -I $M/arms_in.py $NEBENAN $BANKS $O/v1/aim 8 LeanBack

echo "== the copy of the conversion; without the switch it writes the data on disk"
rm -rf $C; mkdir -p $C/tools/protomotions $C/tools/mannequin
cp $NEBENAN/tools/protomotions/*.py $NEBENAN/tools/protomotions/*.xml $C/tools/protomotions/
cp $NEBENAN/tools/mannequin/*.py $NEBENAN/tools/mannequin/*.json $C/tools/mannequin/
$P -I $M/elbow_copy.py $C || exit 1
cd $C
MODEL=tools/protomotions/nebenan_humanoid.xml
rm -rf $O/off $O/now $O/aim $O/clamp $O/rec
mkdir -p $O/off/banks $O/now
nice -n 12 $P -I tools/protomotions/export_bank.py --jobs=2 --styles=LeanBack,Angry $STYLE100 $O/off/banks \
	> $O/off/bank.log 2>&1
nice -n 12 $P -I tools/protomotions/export_cmu.py --jobs=8 --bank=$O/off/getup.nbbank $CMU $MODEL $O/off/cmu \
	> $O/off/cmu.log 2>&1
for s in LeanBack Angry; do cmp $O/off/banks/$s.nbbank $BANKS/$s.nbbank && echo "$s: as the bank on disk"; done
d=0; for f in $CMU/motions/*.npz; do cmp -s $f $O/off/cmu/$(basename $f) || d=$((d + 1)); done
echo "cmu motions other than on disk: $d"
cmp $O/off/getup.nbbank $CMU/getup.nbbank && echo "getup bank as on disk"
cp -p $CMU/getup.nbbank $O/now/getup.nbbank

echo "== converted with the step"
for m in aim clamp; do
	mkdir -p $O/$m/banks $O/$m/g
	NB_ELBOWS=$m nice -n 12 $P -I tools/protomotions/export_cmu.py --jobs=8 --bank=$O/$m/getup.nbbank $CMU $MODEL \
		$O/$m/cmu > $O/$m/cmu.log 2>&1
	cp -p $O/$m/getup.nbbank $O/$m/g/getup.nbbank
	echo -n "$m, motions of CMU other than on disk: "
	for f in $CMU/motions/*.npz; do cmp -s $f $O/$m/cmu/$(basename $f) || echo -n "$(basename $f .npz) "; done; echo
done
NB_ELBOWS=aim nice -n 12 $P -I tools/protomotions/export_bank.py --jobs=$JOBS --styles=$STYLES $STYLE100 \
	$O/aim/banks > $O/aim/bank.log 2>&1
mkdir -p $O/rec/banks
NB_NO_ARMS_OUT=1 nice -n 12 $P -I tools/protomotions/export_bank.py --jobs=4 --styles=$(echo $REC_STYLES | tr ' ' ',') \
	$STYLE100 $O/rec/banks > $O/rec/bank.log 2>&1

echo "== the banks against those of now"
L=$NEBENAN/build-sim/bin/nebenan_limit_check
limits() {
	$L "$@" 2>&1 | grep -E '^all:|more than 5' | grep -v ' 0.00 % of the frames$'
}
limits $O/now/getup.nbbank
for m in aim clamp; do
	$P -I $M/bank_diff.py $NEBENAN 2 $O/now $O/$m/g getup
	limits $O/$m/getup.nbbank
done
$P -I $M/elbow_wrists.py $NEBENAN $CMU $O/aim/cmu.log $O/now/getup.nbbank $O/aim/getup.nbbank $O/clamp/getup.nbbank
$P -I $M/bank_diff.py $NEBENAN 8 $BANKS $O/aim/banks
limits $BANKS/*.nbbank
limits $O/aim/banks/*.nbbank
$P -I $M/arms_in.py $NEBENAN $BANKS $O/aim/banks 8 $NAMES
$P -I $M/bank_from.py $NEBENAN 4 $O/rec/banks $BANKS $O/aim/banks $REC_STYLES

echo "== getting up after the bank without a network"
cd $NEBENAN
rm -rf $O/gu; mkdir -p $O/gu
for seed in 9151 9152; do
	for v in now aim clamp; do
		mkdir -p $O/gu/${v}_$seed
		( nice -n 15 build-sim/bin/nebenan_match_check --bank $WALK --getup $O/$v/getup.nbbank getup \
			$O/gu/${v}_$seed 48 $seed > $O/gu/${v}_$seed.out 2>&1 ) &
	done
	wait
done
for v in aim clamp; do
	$P -I $M/getup_pairs.py $O/gu/now_9151.out $O/gu/${v}_9151.out $O/gu/now_9152.out $O/gu/${v}_9152.out
done

echo "== the network of training 6 under strong pushes"
rm -rf $O/net; mkdir -p $O/net/now $O/net/aim
export O BANKS NET NEBENAN
for v in now aim; do
	for s in $SEEDS; do
		for st in $NET_STYLES; do
			for k in pad random; do echo "$k $s $st $v"; done
		done
	done | xargs -P $JOBS -L 1 bash -c '
k=$0; s=$1; st=$2; v=$3; o=$O/net/$v/${k:0:1}${s}_$st
b=$BANKS/$st.nbbank; [ $v = aim ] && b=$O/aim/banks/$st.nbbank
nice -n 15 $NEBENAN/build-sim/bin/nebenan_match_check --track $NET --bank $b --push 1.2 0.2 1.0 1.5 4 $k 6 30 $s \
	> $o.out 2> $o.err'
done
$P -I $M/foot_deep.py $O/net/now $O/net/aim
