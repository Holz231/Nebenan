#!/bin/bash
# The motions of training 8: those of training 7 written anew and mirrored. The 30 styles of 100STYLE as recordings and
# their banks, without the frames where a recording is broken (skip_frames.py: LimpLeft_BR); after the banks, steered
# with the library as it is, per style 4 motions of 60 s at random (nebenan_match_check corpus, seeds 301 to 330), 4
# with hard changes (corpus ... hard, seeds 401 to 430) and 4 as a player with a gamepad steers (corpus ... pad, seeds
# 501 to 530), as for training 7; every motion also mirrored left for right (vary_npz.py --mirror), all of them cut
# into pieces of 10 s that overlap by 1 s (cut_motions.py), packed for ProtoMotions with the contacts of the feet by
# their soles (to_proto.py) and laid in one file. From Ubuntu (WSL2); paths from the environment:
#   NEBENAN    this repo, with nebenan_match_check built in build-sim (default ~/Nebenan)
#   PROTO      ProtoMotions with its .venv (default ~/ProtoMotions)
#   STYLE100   the styles of 100STYLE (default ~/100STYLE/100STYLE)
#   WORK       where everything on the way goes, emptied first (default ~/v8)
#   OUT        the file for --motion-file (default ~/nebenan_t8.pt)
set -euo pipefail
NEBENAN=${NEBENAN:-~/Nebenan}
PROTO=${PROTO:-~/ProtoMotions}
STYLE100=${STYLE100:-~/100STYLE/100STYLE}
V=${WORK:-~/v8}
OUT=${OUT:-~/nebenan_t8.pt}
PY=$PROTO/.venv/bin/python
STYLES30="Neutral,Angry,Proud,Strutting,Depressed,Elated,Old,Rushed,Heavyset,Followed,CrowdAvoidance,BigSteps,ArmsBySide,HandsInPockets,ArmsBehindBack,ArmsFolded,Akimbo,BentForward,Crouched,Stiff,Tiptoe,StartStop,LeanBack,Drunk,LimpLeft,LimpRight,Swat,ShieldedLeft,ShieldedRight,Punch"
UNSEEN="March,Zombie,OnPhoneLeft,BentKnees,LeanLeft,WideLegs"
rm -rf "$V"
mkdir -p "$V/bin" "$V/tmp"
cd "$NEBENAN"

echo "== 1. 100STYLE, 30 styles $(date +%H:%M)"
$PY -I tools/protomotions/export_100style.py --jobs=12 --styles=$STYLES30 "$STYLE100" \
	tools/protomotions/nebenan_humanoid.xml "$V/style_npz" > "$V/export_100style.log" 2>&1
tail -2 "$V/export_100style.log"
echo "npz: $(ls "$V/style_npz" | wc -l)"

echo "== 2. banks, 36 styles $(date +%H:%M)"
$PY -I tools/protomotions/export_bank.py --jobs=12 --styles=$STYLES30,$UNSEEN "$STYLE100" "$V/banks" \
	> "$V/export_bank.log" 2>&1
echo "banks: $(ls "$V/banks" | wc -l)"

echo "== 3. motions after the banks, 30 styles x 4 x 60 s at random, hard and with a gamepad $(date +%H:%M)"
export V BANKS="$V/banks" CHECK=$NEBENAN/build-sim/bin/nebenan_match_check
i=0
for s in ${STYLES30//,/ }; do
	echo "$s $((301 + i)) random"
	echo "$s $((401 + i)) hard"
	echo "$s $((501 + i)) pad"
	i=$((i + 1))
done | xargs -P 14 -L 1 bash -c '
	tag=$0_$2
	mkdir -p "$V/tmp/$tag"
	mode=$2
	[ "$mode" = random ] && mode=
	"$CHECK" --bank "$BANKS/$0.nbbank" corpus "$V/tmp/$tag" 4 60 "$1" $mode > "$V/tmp/$tag.log"
	for f in "$V/tmp/$tag"/library_bank_*.bin; do mv "$f" "$V/bin/${0}_${2}_$(basename "$f" | sed s/library_bank_//)"; done'
echo "bins: $(ls "$V/bin" | wc -l)"
cat "$V"/tmp/*.log | awk '/left its animation/ { n += 1 } END { print "motions that left their animation: " n + 0 }'

echo "== 4. mirror and cut $(date +%H:%M)"
cd "$PROTO"
source .venv/bin/activate
MJCF=protomotions/data/assets/mjcf/nebenan_humanoid.xml
python -I "$NEBENAN/tools/protomotions/export_gait.py" $MJCF "$V/bin" "$V/bank_npz" > "$V/export_gait.log" 2>&1
tail -1 "$V/export_gait.log"
for kind in style bank; do
	python -I "$NEBENAN/tools/protomotions/vary_npz.py" --mirror $MJCF "$V/${kind}_npz" "$V/${kind}_both"
	python -I "$NEBENAN/tools/protomotions/cut_motions.py" "$V/${kind}_both" "$V/${kind}_cut"
done

echo "== 5. pack $(date +%H:%M)"
for kind in style bank; do
	python "$NEBENAN/tools/protomotions/to_proto.py" $MJCF "$V/${kind}_cut" "$V/${kind}_motions" \
		> "$V/to_proto_$kind.log" 2>&1 &
done
wait
tail -1 "$V/to_proto_style.log"
tail -1 "$V/to_proto_bank.log"
python protomotions/components/motion_lib.py --motion-path "$V/style_motions" --output-file "$V/style.pt" \
	--device cpu > "$V/motion_lib_style.log" 2>&1
python protomotions/components/motion_lib.py --motion-path "$V/bank_motions" --output-file "$V/bank.pt" \
	--device cpu > "$V/motion_lib_bank.log" 2>&1
python "$NEBENAN/tools/protomotions/merge_motions.py" "$OUT" "$V/style.pt" "$V/bank.pt" > "$V/merge.log" 2>&1
tail -1 "$V/merge.log"
echo "== done $(date +%H:%M)"
