#!/bin/bash
# The motions of training 9, E11 R3 in the roadmap: getting up after a fall. Those of training 8d, and to them falls of
# the figure in the library, 20 for each of the 30 styles of 100STYLE: it walks or runs in a direction at random, is
# knocked down, in three of four with a hit from a direction at random, and gets up after the bank to get up after
# (nbFigure_SetGetUp, the recordings of CMU) from the pose the ragdoll took, without a network, see nebenan_match_check
# getup. What it does then, from that pose into the recording and up to standing, is what a network follows in a game
# after a fall. Mirrored, cut into pieces of at most 10 s, packed and laid behind the motions of training 8d; the pushes of
# CrowdDNA are copied beside the new file, as their pieces keep their names, and the kinds of the motions with getup
# after them, which mimic_match8.py reads. The pieces that begin on the back go into a file of their own too, OUT with
# _back before .pt: to see whether a network keeps them, and for one that does not get up from there yet to learn them
# alone first, see getup_back.py. From Ubuntu (WSL2); paths from the environment:
#   NEBENAN    this repo, with nebenan_match_check built in build-sim (default the repo this script lies in)
#   PROTO      ProtoMotions with its .venv (default ~/ProtoMotions)
#   BANKS      the banks of the 30 styles, as training8.sh wrote them (default ~/v8d/banks; until 19 December 2026 those
#              of training 8, ~/v8/banks, written before the arms were turned out and the legs apart)
#   GETUP      the bank to get up after, export_cmu.py --bank (default ~/data/cmu/getup.nbbank)
#   BASE       the motion file of training 8d (default ~/nebenan_t8d.pt), with its .pushes.json and .sources beside it
#   WORK       where everything on the way goes, emptied first; required, so that no folder is emptied by mistake
#   OUT        the file for --motion-file; required, so that no motion file is overwritten by mistake
#   FALLS      falls per style (default 20)
set -euo pipefail
NEBENAN=${NEBENAN:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}
PROTO=${PROTO:-~/ProtoMotions}
BANKS=${BANKS:-~/v8d/banks}
GETUP=${GETUP:-~/data/cmu/getup.nbbank}
BASE=${BASE:-~/nebenan_t8d.pt}
V=${WORK:?set WORK, the folder for everything on the way, emptied first}
OUT=${OUT:?set OUT, the motion file to write}
FALLS=${FALLS:-20}
STYLES30="Neutral,Angry,Proud,Strutting,Depressed,Elated,Old,Rushed,Heavyset,Followed,CrowdAvoidance,BigSteps,ArmsBySide,HandsInPockets,ArmsBehindBack,ArmsFolded,Akimbo,BentForward,Crouched,Stiff,Tiptoe,StartStop,LeanBack,Drunk,LimpLeft,LimpRight,Swat,ShieldedLeft,ShieldedRight,Punch"
export BANKS GETUP FALLS CHECK=$NEBENAN/build-sim/bin/nebenan_match_check
# everything it needs, before it empties a folder and works for an hour
for file in "$CHECK" "$GETUP" "$BASE" "${BASE%.pt}.sources"; do
	[ -s "$file" ] || { echo "no $file"; exit 1; }
done
for s in ${STYLES30//,/ }; do
	[ -s "$BANKS/$s.nbbank" ] || { echo "no bank of $s in $BANKS"; exit 1; }
done
if grep -qw crowd "${BASE%.pt}.sources" && [ ! -s "${BASE%.pt}.pushes.json" ]; then
	echo "$BASE holds the motions of CrowdDNA, but their pushes ${BASE%.pt}.pushes.json are missing"
	exit 1
fi
[ "$(realpath -m "$OUT")" != "$(realpath -m "$BASE")" ] || { echo "OUT is BASE"; exit 1; }
rm -rf "$V"
mkdir -p "$V/bin" "$V/tmp"
export V
cd "$NEBENAN"

echo "== 1. falls and getting up, 30 styles x $FALLS $(date +%H:%M)"
i=0
for s in ${STYLES30//,/ }; do
	echo "$s $((601 + i))"
	i=$((i + 1))
done | xargs -P 14 -L 1 bash -c '
	set -euo pipefail
	mkdir -p "$V/tmp/$0"
	"$CHECK" --bank "$BANKS/$0.nbbank" --getup "$GETUP" getup "$V/tmp/$0" "$FALLS" "$1" > "$V/tmp/$0.log"
	for f in "$V/tmp/$0"/library_getup_*.bin; do
		[ -e "$f" ] || continue
		mv "$f" "$V/bin/${0}_$(basename "$f" | sed s/library_//)"
	done' ||
	{ echo "a run failed, see $V/tmp"; exit 1; }
# the last line of every log is "N of FALLS falls written"; a fall it did not get up from is left out
bins=$(ls "$V/bin" | wc -l)
written=$(tail -qn 1 "$V"/tmp/*.log | awk '/falls written$/ { n += $1 } END { print n + 0 }')
echo "bins: $bins of $((FALLS * $(echo ${STYLES30//,/ } | wc -w))) falls"
[ "$bins" -gt 0 ] && [ "$bins" -eq "$written" ] || { echo "the logs say $written"; exit 1; }

echo "== 2. on the model, mirrored and cut $(date +%H:%M)"
cd "$PROTO"
source .venv/bin/activate
MJCF=protomotions/data/assets/mjcf/nebenan_humanoid.xml
python -I "$NEBENAN/tools/protomotions/export_gait.py" --jobs=12 $MJCF "$V/bin" "$V/getup_npz" \
	> "$V/export_gait.log" 2>&1 || { tail -5 "$V/export_gait.log"; exit 1; }
tail -1 "$V/export_gait.log"
python -I "$NEBENAN/tools/protomotions/vary_npz.py" --mirror $MJCF "$V/getup_npz" "$V/getup_both"
python -I "$NEBENAN/tools/protomotions/cut_motions.py" "$V/getup_both" "$V/getup_cut"

echo "== 3. pack and lay behind training 8d $(date +%H:%M)"
python "$NEBENAN/tools/protomotions/to_proto.py" $MJCF "$V/getup_cut" "$V/getup_motions" \
	> "$V/to_proto.log" 2>&1 || { tail -3 "$V/to_proto.log"; exit 1; }
tail -1 "$V/to_proto.log"
pieces=$(ls "$V/getup_cut" | grep -c '\.npz$' || true)
made=$(ls "$V/getup_motions" | grep -c '\.motion$' || true)
[ "$pieces" -gt 0 ] && [ "$pieces" -eq "$made" ] || { echo "$made motion files of $pieces pieces"; exit 1; }
python protomotions/components/motion_lib.py --motion-path "$V/getup_motions" --output-file "$V/getup.pt" \
	--device cpu > "$V/motion_lib.log" 2>&1
python "$NEBENAN/tools/protomotions/merge_motions.py" "$OUT" "$BASE" "$V/getup.pt" > "$V/merge.log" 2>&1
tail -1 "$V/merge.log"
if [ -f "${BASE%.pt}.pushes.json" ]; then
	cp "${BASE%.pt}.pushes.json" "${OUT%.pt}.pushes.json"
fi
echo "$(cat "${BASE%.pt}.sources") getup" > "${OUT%.pt}.sources"
python -I "$NEBENAN/tools/protomotions/getup_back.py" "$V/getup.pt" "${OUT%.pt}_back.pt"
echo "== done $(date +%H:%M)"
