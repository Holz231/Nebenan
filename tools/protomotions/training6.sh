#!/bin/bash
# The motions of training 6 (F103 B1 and B3): those of training 5, the 30 styles of 100STYLE as recordings and the 240
# motions after their banks, each also mirrored left for right and all cut into pieces of 10 s that overlap by 1 s,
# packed for ProtoMotions and laid behind each other in one file. Starts from the .npz files training5.sh leaves in its
# work folder, so it runs nothing of the library. From Ubuntu (WSL2), paths and choices from the environment:
#   NEBENAN    this repo (default ~/Nebenan)
#   PROTO      ProtoMotions with its .venv (default ~/ProtoMotions)
#   FROM       the work folder of training5.sh, with style_npz and bank_npz in it (default ~/v2)
#   WORK       where everything on the way goes, emptied first (default ~/v6)
#   OUT        the file for --motion-file (default ~/nebenan_t6.pt)
#   MIRROR     1 to mirror, 0 not (default 1)
#   PIECE      seconds of a piece, 0 to leave the motions whole (default 10)
#   OVERLAP    seconds two pieces share (default 1)
# Mirrored and with the overlap the file holds about 2.2 times the frames of training 5, and ProtoMotions keeps them on
# the graphics card; see README.md, "Training 6".
set -euo pipefail
NEBENAN=${NEBENAN:-~/Nebenan}
PROTO=${PROTO:-~/ProtoMotions}
FROM=${FROM:-~/v2}
W=${WORK:-~/v6}
OUT=${OUT:-~/nebenan_t6.pt}
MIRROR=${MIRROR:-1}
PIECE=${PIECE:-10}
OVERLAP=${OVERLAP:-1}
PY=$PROTO/.venv/bin/python
for d in style_npz bank_npz; do
	if [ ! -d "$FROM/$d" ]; then
		echo "no $FROM/$d: run training5.sh first, or set FROM to its work folder"
		exit 1
	fi
done
FLAGS="--piece=$PIECE --overlap=$OVERLAP"
if [ "$MIRROR" = 1 ]; then
	FLAGS="--mirror $FLAGS"
fi
rm -rf "$W"
mkdir -p "$W"
MODEL=$NEBENAN/tools/protomotions/nebenan_humanoid.xml

echo "== 1. mirror and cut ($FLAGS)"
for d in style bank; do
	$PY -I "$NEBENAN/tools/protomotions/vary_npz.py" $FLAGS "$MODEL" "$FROM/${d}_npz" "$W/${d}_npz" \
		| tee "$W/vary_$d.log"
done

echo "== 2. pack"
cd "$PROTO"
source .venv/bin/activate
MJCF=protomotions/data/assets/mjcf/nebenan_humanoid.xml
for d in style bank; do
	python "$NEBENAN/tools/protomotions/to_proto.py" $MJCF "$W/${d}_npz" "$W/${d}_motions" > "$W/to_proto_$d.log" 2>&1
	tail -1 "$W/to_proto_$d.log"
	python protomotions/components/motion_lib.py --motion-path "$W/${d}_motions" --output-file "$W/$d.pt" \
		--device cpu > "$W/motion_lib_$d.log" 2>&1
done
python "$NEBENAN/tools/protomotions/merge_motions.py" "$OUT" "$W/style.pt" "$W/bank.pt" > "$W/merge.log" 2>&1
tail -1 "$W/merge.log"
ls -la "$OUT"
echo DONE
