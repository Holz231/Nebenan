#!/bin/bash
# eval8.sh N: wait for epoch N of nebenan_mimic_match4, export it, and run the vortest with the ghost that follows and the
# turn bound: neutral on seeds 2 to 7 and 8 to 19, eight styles on their own bases on seeds 2 to 4, and the four unseen
# styles as recordings
N=$1
EXP=${EXP:-nebenan_mimic_match4}
TAG=${TAG:-t8}
R=~/ProtoMotions/results/$EXP
V=${VORTEST:-$HOME/vortest4}
STYLES=${STYLES:-$HOME/mm/styles}
NB=$(dirname $(dirname $(dirname $(dirname $(readlink -f $0)))))
until [ -f $R/epoch_$N.ckpt ]; do sleep 60; done
sleep 60
for f in $(ls -v $R/failed_motions/*.txt); do
  awk -v f=$(basename $f) 'NF { if ($1 >= 240) m++; else s++ } END { print f, "layer", m+0, "styles", s+0 }' $f
done | tail -3
cd ~/ProtoMotions && source .venv/bin/activate
python $NB/tools/protomotions/sim/run.py $NB/tools/protomotions/export_tracker.py --checkpoint $R/epoch_$N.ckpt --out $V/${TAG}_$N.bin --check 0 2>&1 | tail -1
cd $(dirname $(readlink -f $0))
SEEDS="2 3 4 5 6 7" TRACKER=$V/${TAG}_$N.bin ./try2.sh ${TAG}-$N-neutral &
SEEDS="8 9 10 11 12 13 14 15 16 17 18 19" TRACKER=$V/${TAG}_$N.bin ./try2.sh ${TAG}-$N-neutral-held &
for s in Old Crouched Strutting Angry BentKnees March OnPhoneLeft Zombie; do
  BASE=$STYLES/$s.bin TRACKER=$V/${TAG}_$N.bin ./try2.sh ${TAG}-$N-$s &
done
wait
cd $V
for i in $(seq 0 31); do
  n=$(sed -n "$((i+1))p" unseen_list.txt | cut -d" " -f2)
  l=$($NB/build-x/bin/nebenan_track_check ${TAG}_$N.bin unseen/m$i.bin 30 2>&1 | grep "tracks the motion")
  t=$(echo "$l" | grep -oE "for (all of )?[0-9.]+ s" | grep -oE "[0-9.]+")
  e=$(echo "$l" | grep -oE "at most [0-9.]+" | grep -oE "[0-9.]+")
  printf "%-16s %6s s %s m\n" $n $t $e
done > unseen_${TAG}_$N.txt
awk '{ if ($2=="30.00") h++; if ($4>w) w=$4; s+=$4 } END { print "unseen:", h, "of 32 held, mean", s/NR, "worst", w }' unseen_${TAG}_$N.txt
