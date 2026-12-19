#!/bin/bash
# The motions of training 9, E11 R3 in the roadmap: getting up after a fall. Those of training 8d, and to them falls of
# the figure in the library, 20 for each of the 30 styles of 100STYLE: it walks or runs in a direction at random, is
# knocked down, in three of four with a hit from a direction at random, and gets up after the bank to get up after
# (nbFigure_SetGetUp, the recordings of CMU) from the pose the ragdoll took, without a network, see nebenan_match_check
# getup. What it does then, from that pose into the recording and up to standing, is what a network follows in a game
# after a fall. Mirrored, cut into pieces of at most 10 s, packed and laid behind the motions of training 8d; the pushes of
# CrowdDNA are copied beside the new file, as their pieces keep their names. From Ubuntu (WSL2); paths from the
# environment:
#   NEBENAN    this repo, with nebenan_match_check built in build-sim (default the repo this script lies in)
#   PROTO      ProtoMotions with its .venv (default ~/ProtoMotions)
#   BANKS      the banks of the 30 styles, as training8.sh wrote them (default ~/v8d/banks; until 19 December 2026 those
#              of training 8, ~/v8/banks, written before the arms were turned out and the legs apart)
#   GETUP      the bank to get up after, export_cmu.py --bank (default ~/data/cmu/getup.nbbank)
#   BASE       the motion file of training 8d (default ~/nebenan_t8d.pt), with its .pushes.json beside it
#   WORK       where everything on the way goes, emptied first (default ~/v9)
#   OUT        the file for --motion-file (default ~/nebenan_t9.pt)
#   FALLS      falls per style (default 20)
set -euo pipefail
NEBENAN=${NEBENAN:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}
PROTO=${PROTO:-~/ProtoMotions}
BANKS=${BANKS:-~/v8d/banks}
GETUP=${GETUP:-~/data/cmu/getup.nbbank}
BASE=${BASE:-~/nebenan_t8d.pt}
V=${WORK:-~/v9}
OUT=${OUT:-~/nebenan_t9.pt}
FALLS=${FALLS:-20}
STYLES30="Neutral,Angry,Proud,Strutting,Depressed,Elated,Old,Rushed,Heavyset,Followed,CrowdAvoidance,BigSteps,ArmsBySide,HandsInPockets,ArmsBehindBack,ArmsFolded,Akimbo,BentForward,Crouched,Stiff,Tiptoe,StartStop,LeanBack,Drunk,LimpLeft,LimpRight,Swat,ShieldedLeft,ShieldedRight,Punch"
rm -rf "$V"
mkdir -p "$V/bin" "$V/tmp"
cd "$NEBENAN"

echo "== 1. falls and getting up, 30 styles x $FALLS $(date +%H:%M)"
export V BANKS GETUP FALLS CHECK=$NEBENAN/build-sim/bin/nebenan_match_check
i=0
for s in ${STYLES30//,/ }; do
	echo "$s $((601 + i))"
	i=$((i + 1))
done | xargs -P 14 -L 1 bash -c '
	mkdir -p "$V/tmp/$0"
	"$CHECK" --bank "$BANKS/$0.nbbank" --getup "$GETUP" getup "$V/tmp/$0" "$FALLS" "$1" > "$V/tmp/$0.log"
	for f in "$V/tmp/$0"/library_getup_*.bin; do mv "$f" "$V/bin/${0}_$(basename "$f" | sed s/library_//)"; done'
echo "bins: $(ls "$V/bin" | wc -l)"
cat "$V"/tmp/*.log | { grep -c 'stood up' || true; } | sed 's/^/stood up: /'

echo "== 2. on the model, mirrored and cut $(date +%H:%M)"
cd "$PROTO"
source .venv/bin/activate
MJCF=protomotions/data/assets/mjcf/nebenan_humanoid.xml
python -I "$NEBENAN/tools/protomotions/export_gait.py" $MJCF "$V/bin" "$V/getup_npz" > "$V/export_gait.log" 2>&1
tail -1 "$V/export_gait.log"
python -I "$NEBENAN/tools/protomotions/vary_npz.py" --mirror $MJCF "$V/getup_npz" "$V/getup_both"
python -I "$NEBENAN/tools/protomotions/cut_motions.py" "$V/getup_both" "$V/getup_cut"

echo "== 3. pack and lay behind training 8d $(date +%H:%M)"
python "$NEBENAN/tools/protomotions/to_proto.py" $MJCF "$V/getup_cut" "$V/getup_motions" > "$V/to_proto.log" 2>&1
tail -1 "$V/to_proto.log"
python protomotions/components/motion_lib.py --motion-path "$V/getup_motions" --output-file "$V/getup.pt" \
	--device cpu > "$V/motion_lib.log" 2>&1
python "$NEBENAN/tools/protomotions/merge_motions.py" "$OUT" "$BASE" "$V/getup.pt" > "$V/merge.log" 2>&1
tail -1 "$V/merge.log"
if [ -f "${BASE%.pt}.pushes.json" ]; then
	cp "${BASE%.pt}.pushes.json" "${OUT%.pt}.pushes.json"
fi
echo "== done $(date +%H:%M)"
