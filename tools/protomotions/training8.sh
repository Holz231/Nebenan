#!/bin/bash
# The motions of training 8: those of training 7 written anew and mirrored. The 30 styles of 100STYLE as recordings and
# their banks, without the frames where a recording is broken (skip_frames.py: LimpLeft_BR); after the banks, steered
# with the library as it is, per style 4 motions of 60 s at random (nebenan_match_check corpus, seeds 301 to 330), 4
# with hard changes (corpus ... hard, seeds 401 to 430) and 4 as a player with a gamepad steers (corpus ... pad, seeds
# 501 to 530), as for training 7; every motion also mirrored left for right (vary_npz.py --mirror), all of them cut
# into pieces of at most 10 s that overlap by at least 1 s (cut_motions.py), packed for ProtoMotions with the contacts
# of the feet by their soles (to_proto.py) and laid in one file. From Ubuntu (WSL2); paths from the environment:
#   NEBENAN    this repo, with nebenan_match_check built in build-sim (default the repo this script lies in)
#   PROTO      ProtoMotions with its .venv (default ~/ProtoMotions)
#   STYLE100   the styles of 100STYLE (default ~/100STYLE/100STYLE)
#   WORK       where everything on the way goes, emptied first; required, so that no folder is emptied by mistake
#   OUT        the file for --motion-file; required, so that no motion file is overwritten by mistake. Beside it goes
#              OUT without .pt plus .sources, the kinds of motions in it, which mimic_match8.py reads
#   CROWD      the motions of CrowdDNA as export_crowddna.py wrote them, each with its .push.json (E16 in the roadmap):
#              mirrored and cut as the others, packed after them, and the pushes of their pieces written beside OUT as
#              OUT without .pt plus .pushes.json (pushes_of.py), which mimic_match8.py finds there and lays on in the
#              simulator. Empty for none (default)
#   CMU        the motions of stumbling, slipping, falling and getting up of CMU as export_cmu.py wrote them (E16 in the
#              roadmap): mirrored, cut and packed as the others, after them, without pushes. Empty for none (default)
set -euo pipefail
NEBENAN=${NEBENAN:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}
PROTO=${PROTO:-~/ProtoMotions}
STYLE100=${STYLE100:-~/100STYLE/100STYLE}
V=${WORK:?set WORK, the folder for everything on the way, emptied first}
OUT=${OUT:?set OUT, the motion file to write}
CROWD=${CROWD:-}
CMU=${CMU:-}
KINDS="style bank"
[ -n "$CROWD" ] && KINDS="$KINDS crowd"
[ -n "$CMU" ] && KINDS="$KINDS cmu"
PY=$PROTO/.venv/bin/python
STYLES30="Neutral,Angry,Proud,Strutting,Depressed,Elated,Old,Rushed,Heavyset,Followed,CrowdAvoidance,BigSteps,ArmsBySide,HandsInPockets,ArmsBehindBack,ArmsFolded,Akimbo,BentForward,Crouched,Stiff,Tiptoe,StartStop,LeanBack,Drunk,LimpLeft,LimpRight,Swat,ShieldedLeft,ShieldedRight,Punch"
UNSEEN="March,Zombie,OnPhoneLeft,BentKnees,LeanLeft,WideLegs"
rm -rf "$V"
mkdir -p "$V/bin" "$V/tmp"
cd "$NEBENAN"

echo "== 1. 100STYLE, 30 styles $(date +%H:%M)"
$PY -I tools/protomotions/export_100style.py --jobs=12 --styles=$STYLES30 "$STYLE100" \
	tools/protomotions/nebenan_humanoid.xml "$V/style_npz" > "$V/export_100style.log" 2>&1 ||
	{ grep failed "$V/export_100style.log" | head -20 || true; tail -2 "$V/export_100style.log"; exit 1; }
tail -2 "$V/export_100style.log"
echo "npz: $(ls "$V/style_npz" | wc -l)"
# every style there with at least one motion; export_100style.py stops for one without its file already
for s in ${STYLES30//,/ }; do
	ls "$V/style_npz/${s}_"*.npz > /dev/null 2>&1 || { echo "no motion of $s"; exit 1; }
done

echo "== 2. banks, 36 styles $(date +%H:%M)"
$PY -I tools/protomotions/export_bank.py --jobs=12 --styles=$STYLES30,$UNSEEN "$STYLE100" "$V/banks" \
	> "$V/export_bank.log" 2>&1 || { tail -5 "$V/export_bank.log"; exit 1; }
echo "banks: $(ls "$V/banks" | wc -l)"
for s in ${STYLES30//,/ } ${UNSEEN//,/ }; do
	[ -s "$V/banks/$s.nbbank" ] || { echo "no bank of $s"; exit 1; }
done

echo "== 3. motions after the banks, 30 styles x 4 x 60 s at random, hard and with a gamepad $(date +%H:%M)"
export V BANKS="$V/banks" CHECK=$NEBENAN/build-sim/bin/nebenan_match_check
i=0
for s in ${STYLES30//,/ }; do
	echo "$s $((301 + i)) random"
	echo "$s $((401 + i)) hard"
	echo "$s $((501 + i)) pad"
	i=$((i + 1))
done | xargs -P 14 -L 1 bash -c '
	set -euo pipefail
	tag=$0_$2
	mkdir -p "$V/tmp/$tag"
	mode=$2
	[ "$mode" = random ] && mode=
	"$CHECK" --bank "$BANKS/$0.nbbank" corpus "$V/tmp/$tag" 4 60 "$1" $mode > "$V/tmp/$tag.log"
	for f in "$V/tmp/$tag"/library_bank_*.bin; do mv "$f" "$V/bin/${0}_${2}_$(basename "$f" | sed s/library_bank_//)"; done'
bins=$(ls "$V/bin" | wc -l)
echo "bins: $bins"
[ "$bins" -eq $((12 * $(echo ${STYLES30//,/ } | wc -w))) ] || { echo "expected 4 motions per style and mode"; exit 1; }
cat "$V"/tmp/*.log | awk '/left its animation/ { n += 1 } END { print "motions that left their animation: " n + 0 }'

echo "== 4. mirror and cut $(date +%H:%M)"
cd "$PROTO"
source .venv/bin/activate
MJCF=protomotions/data/assets/mjcf/nebenan_humanoid.xml
python -I "$NEBENAN/tools/protomotions/export_gait.py" --jobs=12 $MJCF "$V/bin" "$V/bank_npz" \
	> "$V/export_gait.log" 2>&1 || { tail -5 "$V/export_gait.log"; exit 1; }
tail -1 "$V/export_gait.log"
[ -n "$CROWD" ] && ln -s "$CROWD" "$V/crowd_npz"
[ -n "$CMU" ] && ln -s "$CMU" "$V/cmu_npz"
# The kinds at once, each in its own log; one that fails stops the script
pids=""
for kind in $KINDS; do
	( python -I "$NEBENAN/tools/protomotions/vary_npz.py" --mirror $MJCF "$V/${kind}_npz" "$V/${kind}_both" &&
		python -I "$NEBENAN/tools/protomotions/cut_motions.py" "$V/${kind}_both" "$V/${kind}_cut" ) \
		> "$V/cut_$kind.log" 2>&1 &
	pids="$pids $!"
done
for pid in $pids; do wait $pid || { tail -3 "$V"/cut_*.log; exit 1; }; done
for kind in $KINDS; do tail -1 "$V/cut_$kind.log"; done
if [ -n "$CROWD" ]; then
	python -I "$NEBENAN/tools/protomotions/pushes_of.py" "$CROWD" "$V/crowd_cut" "$V/crowd.pushes.json"
fi

echo "== 5. pack $(date +%H:%M)"
pids=""
for kind in $KINDS; do
	python "$NEBENAN/tools/protomotions/to_proto.py" $MJCF "$V/${kind}_cut" "$V/${kind}_motions" \
		> "$V/to_proto_$kind.log" 2>&1 &
	pids="$pids $!"
done
for pid in $pids; do wait $pid || { tail -3 "$V"/to_proto_*.log; exit 1; }; done
packed=""
for kind in $KINDS; do
	tail -1 "$V/to_proto_$kind.log"
	pieces=$(ls "$V/${kind}_cut" | grep -c '\.npz$' || true)
	made=$(ls "$V/${kind}_motions" | grep -c '\.motion$' || true)
	[ "$pieces" -gt 0 ] && [ "$pieces" -eq "$made" ] || { echo "$kind: $made motion files of $pieces pieces"; exit 1; }
	python protomotions/components/motion_lib.py --motion-path "$V/${kind}_motions" --output-file "$V/$kind.pt" \
		--device cpu > "$V/motion_lib_$kind.log" 2>&1
	packed="$packed $V/$kind.pt"
done
python "$NEBENAN/tools/protomotions/merge_motions.py" "$OUT" $packed > "$V/merge.log" 2>&1
tail -1 "$V/merge.log"
if [ -n "$CROWD" ]; then
	cp "$V/crowd.pushes.json" "${OUT%.pt}.pushes.json"
fi
echo $KINDS > "${OUT%.pt}.sources"
echo "== done $(date +%H:%M)"
