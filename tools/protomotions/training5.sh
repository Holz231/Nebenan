#!/bin/bash
# The motions of training 5 (F101 R6, shortened: flat ground, no IK): the 30 styles of 100STYLE as recordings, their
# banks and those of the 6 unseen styles of R4, and 8 motions of 60 s for each of the 30 styles steered at random after
# its bank (nebenan_match_check corpus, seeds 101 to 130), packed for ProtoMotions and laid behind the recordings in one
# file. Takes the arms of tools/mannequin/make_clip.py since they no longer flip. From Ubuntu (WSL2), about half an hour
# with 12 jobs on 16 cores; paths from the environment:
#   NEBENAN    this repo, with nebenan_match_check built in build-sim (default ~/Nebenan)
#   PROTO      ProtoMotions with its .venv (default ~/ProtoMotions)
#   STYLE100   the styles of 100STYLE (default ~/100STYLE/100STYLE)
#   WORK       where everything on the way goes, emptied first (default ~/v2)
#   OUT        the file for --motion-file (default ~/nebenan_100style_bank_v2.pt)
set -euo pipefail
NEBENAN=${NEBENAN:-~/Nebenan}
PROTO=${PROTO:-~/ProtoMotions}
STYLE100=${STYLE100:-~/100STYLE/100STYLE}
V=${WORK:-~/v2}
OUT=${OUT:-~/nebenan_100style_bank_v2.pt}
PY=$PROTO/.venv/bin/python
STYLES30="Neutral,Angry,Proud,Strutting,Depressed,Elated,Old,Rushed,Heavyset,Followed,CrowdAvoidance,BigSteps,ArmsBySide,HandsInPockets,ArmsBehindBack,ArmsFolded,Akimbo,BentForward,Crouched,Stiff,Tiptoe,StartStop,LeanBack,Drunk,LimpLeft,LimpRight,Swat,ShieldedLeft,ShieldedRight,Punch"
UNSEEN="March,Zombie,OnPhoneLeft,BentKnees,LeanLeft,WideLegs"
rm -rf "$V"
mkdir -p "$V"
cd "$NEBENAN"

echo "== 1. 100STYLE, 30 styles"
$PY -I tools/protomotions/export_100style.py --jobs=12 --styles=$STYLES30 "$STYLE100" \
	tools/protomotions/nebenan_humanoid.xml "$V/style_npz" > "$V/export_100style.log" 2>&1
tail -2 "$V/export_100style.log"
echo "npz: $(ls "$V/style_npz" | wc -l)"

echo "== 2. banks, 36 styles"
$PY -I tools/protomotions/export_bank.py --jobs=12 --styles=$STYLES30,$UNSEEN "$STYLE100" "$V/banks" \
	> "$V/export_bank.log" 2>&1
echo "banks: $(ls "$V/banks" | wc -l)"

echo "== 3. motions after the banks, 30 styles x 8 x 60 s"
mkdir -p "$V/bin" "$V/tmp"
export V CHECK=$NEBENAN/build-sim/bin/nebenan_match_check
i=0
for s in ${STYLES30//,/ }; do
	echo "$s $((101 + i))"
	i=$((i + 1))
done | xargs -P 8 -n 2 bash -c '
	mkdir -p "$V/tmp/$0"
	"$CHECK" --bank "$V/banks/$0.nbbank" corpus "$V/tmp/$0" 8 60 "$1" > "$V/tmp/$0.log"
	for f in "$V/tmp/$0"/library_bank_*.bin; do mv "$f" "$V/bin/$0_$(basename "$f" | sed s/library_bank_//)"; done'
echo "bins: $(ls "$V/bin" | wc -l)"

echo "== 4. pack"
cd "$PROTO"
source .venv/bin/activate
MJCF=protomotions/data/assets/mjcf/nebenan_humanoid.xml
python -I "$NEBENAN/tools/protomotions/export_gait.py" $MJCF "$V/bin" "$V/bank_npz" > "$V/export_gait.log" 2>&1
tail -1 "$V/export_gait.log"
python "$NEBENAN/tools/protomotions/to_proto.py" $MJCF "$V/style_npz" "$V/style_motions" > "$V/to_proto_style.log" 2>&1
tail -1 "$V/to_proto_style.log"
python "$NEBENAN/tools/protomotions/to_proto.py" $MJCF "$V/bank_npz" "$V/bank_motions" > "$V/to_proto_bank.log" 2>&1
tail -1 "$V/to_proto_bank.log"
python protomotions/components/motion_lib.py --motion-path "$V/style_motions" --output-file "$V/style30.pt" \
	--device cpu > "$V/motion_lib_style.log" 2>&1
python protomotions/components/motion_lib.py --motion-path "$V/bank_motions" --output-file "$V/bank240.pt" \
	--device cpu > "$V/motion_lib_bank.log" 2>&1
python "$NEBENAN/tools/protomotions/merge_motions.py" "$OUT" "$V/style30.pt" "$V/bank240.pt" > "$V/merge.log" 2>&1
tail -1 "$V/merge.log"
echo DONE
