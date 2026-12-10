#!/bin/bash
# corpus8.sh: the clip layer with the turn bound in all 30 styles, 8 motions of 60 s each on the base of its own style
# (seed 100 and on), and 192 more of the neutral style (seeds 25, 26, 27, 64 each), as one file with the 30 styles as
# recorded: ~/nebenan_100style_match4.pt, the 240 recordings first
set -e
C=${CORPUS:-$HOME/corpus8}
NPZ=${NPZ:-$HOME/corpus4/npz}
NEUTRAL=${NEUTRAL:-$HOME/mm/neutral.bin}
T=$(dirname $(dirname $(readlink -f $0)))
G=${GAIT_CHECK:-$(dirname $(dirname $T))/build-x/bin/nebenan_gait_check}
PY=~/ProtoMotions/.venv/bin/python
mkdir -p $C/bases $C/rec $C/bin
styles=$(ls $NPZ | sed "s/_[A-Z0-9]*\.npz$//" | sort -u)
for s in $styles; do
  $PY -I $T/export_motionbase.py $C/bases/$s.bin $NPZ/${s}_*.npz | tail -1
done
seed=100
for s in $styles; do
  echo "$s $seed"
  seed=$((seed + 1))
done > $C/seeds.txt
cat $C/seeds.txt | xargs -P 12 -n 2 sh -c 'mkdir -p '$C'/rec/$0 && '$G' '$C'/rec/$0 --match '$C'/bases/$0.bin --corpus 8 60 $1 > '$C'/rec/$0.log 2>&1'
for n in 25 26 27; do
  mkdir -p $C/rec/Neutral$n
  $G $C/rec/Neutral$n --match $NEUTRAL --corpus 64 60 $n > $C/rec/Neutral$n.log 2>&1 &
done
wait
for d in $C/rec/*/; do
  s=$(basename $d)
  for f in $d/library_gait_*.bin; do
    mv $f $C/bin/${s}_$(basename $f)
  done
done
ls $C/bin | wc -l
for f in $C/rec/*.log; do
  echo "$(basename $f .log): $(grep "^all " $f | grep -oE "[0-9]+ of [0-9]+ steps more than a degree past")"
done
cd ~/ProtoMotions && source .venv/bin/activate
X=protomotions/data/assets/mjcf/nebenan_humanoid.xml
python -I $T/export_gait.py $X $C/bin $C/npz 2>&1 | tail -1
python $T/to_proto.py $X $C/npz $C/motions 2>&1 | tail -1
python protomotions/components/motion_lib.py --motion-path $C/motions --output-file $C/library_match.pt --device cpu 2>&1 | tail -1
python $T/merge_motions.py ~/nebenan_100style_match4.pt ~/nebenan_100style_30.pt $C/library_match.pt 2>&1 | tail -1
ls -la ~/nebenan_100style_match4.pt
