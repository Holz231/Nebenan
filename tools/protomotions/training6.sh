#!/bin/bash
# The motions of training 6 (F103: B3 and B7): the 30 styles of 100STYLE as recordings and, after their banks, steered
# at random with the library as it is now, 8 motions of 60 s per style as in training 5 (nebenan_match_check corpus,
# seeds 101 to 130) and 4 of 60 s with the hard changes (corpus ... hard, seeds 201 to 230); all of them cut into pieces
# of 10 s that overlap by 1 s (cut_motions.py), packed for ProtoMotions and laid in one file. The recordings and banks
# are those of training 5 (training5.sh steps 1 and 2): make_clip.py and export_bank.py have not changed since. From
# Ubuntu (WSL2), about an hour on 16 cores; paths from the environment:
#   NEBENAN    this repo, with nebenan_match_check built in build-sim (default ~/Nebenan)
#   PROTO      ProtoMotions with its .venv (default ~/ProtoMotions)
#   FROM       the WORK of training5.sh, with style_npz and banks (default ~/v2)
#   WORK       where everything on the way goes, emptied first (default ~/v6)
#   OUT        the file for --motion-file (default ~/nebenan_t6.pt)
set -euo pipefail
NEBENAN=${NEBENAN:-~/Nebenan}
PROTO=${PROTO:-~/ProtoMotions}
FROM=${FROM:-~/v2}
V=${WORK:-~/v6}
OUT=${OUT:-~/nebenan_t6.pt}
PY=$PROTO/.venv/bin/python
STYLES30="Neutral,Angry,Proud,Strutting,Depressed,Elated,Old,Rushed,Heavyset,Followed,CrowdAvoidance,BigSteps,ArmsBySide,HandsInPockets,ArmsBehindBack,ArmsFolded,Akimbo,BentForward,Crouched,Stiff,Tiptoe,StartStop,LeanBack,Drunk,LimpLeft,LimpRight,Swat,ShieldedLeft,ShieldedRight,Punch"
rm -rf "$V"
mkdir -p "$V/bin" "$V/tmp"
cd "$NEBENAN"

echo "== 1. motions after the banks, 30 styles x (8 x 60 s + 4 x 60 s hard) $(date +%H:%M)"
export V BANKS="$FROM/banks" CHECK=$NEBENAN/build-sim/bin/nebenan_match_check
i=0
for s in ${STYLES30//,/ }; do
	echo "$s $((101 + i)) 8"
	echo "$s $((201 + i)) 4 hard"
	i=$((i + 1))
done | xargs -P 14 -L 1 bash -c '
	tag=$0_$1
	mkdir -p "$V/tmp/$tag"
	"$CHECK" --bank "$BANKS/$0.nbbank" corpus "$V/tmp/$tag" "$2" 60 "$1" ${3:-} > "$V/tmp/$tag.log"
	for f in "$V/tmp/$tag"/library_bank_*.bin; do mv "$f" "$V/bin/${0}_${3:-easy}_$(basename "$f" | sed s/library_bank_//)"; done'
echo "bins: $(ls "$V/bin" | wc -l)"
cat "$V"/tmp/*.log | awk '/left its animation/ { n += 1 } END { print "motions that left their animation: " n + 0 }'

echo "== 2. pack $(date +%H:%M)"
cd "$PROTO"
source .venv/bin/activate
MJCF=protomotions/data/assets/mjcf/nebenan_humanoid.xml
python -I "$NEBENAN/tools/protomotions/export_gait.py" $MJCF "$V/bin" "$V/bank_npz" > "$V/export_gait.log" 2>&1
tail -1 "$V/export_gait.log"
python -I "$NEBENAN/tools/protomotions/cut_motions.py" "$FROM/style_npz" "$V/style_cut"
python -I "$NEBENAN/tools/protomotions/cut_motions.py" "$V/bank_npz" "$V/bank_cut"
python "$NEBENAN/tools/protomotions/to_proto.py" $MJCF "$V/style_cut" "$V/style_motions" > "$V/to_proto_style.log" 2>&1
tail -1 "$V/to_proto_style.log"
python "$NEBENAN/tools/protomotions/to_proto.py" $MJCF "$V/bank_cut" "$V/bank_motions" > "$V/to_proto_bank.log" 2>&1
tail -1 "$V/to_proto_bank.log"
python protomotions/components/motion_lib.py --motion-path "$V/style_motions" --output-file "$V/style.pt" \
	--device cpu > "$V/motion_lib_style.log" 2>&1
python protomotions/components/motion_lib.py --motion-path "$V/bank_motions" --output-file "$V/bank.pt" \
	--device cpu > "$V/motion_lib_bank.log" 2>&1
python "$NEBENAN/tools/protomotions/merge_motions.py" "$OUT" "$V/style.pt" "$V/bank.pt" > "$V/merge.log" 2>&1
tail -1 "$V/merge.log"
echo "== done $(date +%H:%M)"
