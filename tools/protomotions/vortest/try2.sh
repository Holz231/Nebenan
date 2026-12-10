#!/bin/bash
# try2.sh label [ENV=val ...]: falls of the network on the clip layer: program at three speed pairs, corpus 12x30 on seeds 2, 3, 4
label=$1; shift
NB=$(dirname $(dirname $(dirname $(dirname $(readlink -f $0)))))
G=${GAIT_CHECK:-$NB/build-x/bin/nebenan_gait_check}
T=${TRACKER:-$HOME/vortest4/t4.bin}
B=${BASE:-$HOME/mm/neutral.bin}
d=$(mktemp -d); keep=${KEEP:-}
p=0
for sp in "0.8 1.4" "0.8 1.8" "0.6 1.1"; do
  f=$(env "$@" $G $d --match $B --track $T $sp 2>&1 | grep "^all of it" | grep -oE "fell [0-9]+" | grep -oE "[0-9]+")
  p=$((p + ${f:-0}))
done
tot=0; clean=0; kinds=""
for seed in ${SEEDS:-2 3 4}; do
  o=$d; if [ -n "$keep" ]; then o=$keep/$seed; mkdir -p $o; fi
  out=$(env "$@" $G $o --match $B --track $T --corpus 12 30 $seed 2>&1)
  f=$(echo "$out" | grep "motions without a fall" | grep -oE "fell [0-9]+" | grep -oE "[0-9]+")
  c=$(echo "$out" | grep "motions without a fall" | grep -oE "^[0-9]+")
  tot=$((tot + ${f:-0})); clean=$((clean + ${c:-0}))
  kinds="$kinds $(echo "$out" | grep -E "^  (walking|running|aside|turning)" | grep -oE "fell [0-9]+" | grep -oE "[0-9]+" | tr "\n" "/")"
done
echo "$label: program $p | corpus $tot falls, $clean of $((12 * $(echo ${SEEDS:-2 3 4} | wc -w))) clean | turn/walk/run/aside:$kinds"
rm -rf $d
