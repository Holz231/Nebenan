#!/bin/bash
# getup_way.sh OUT FALLS SEED [NB_...=value ...]: falls and getting up for the 30 styles of the training with the
# measuring copy of getup_way.patch, FALLS a style from SEED on, into OUT/<Style>; then getup_fade.py measures them.
# In a second worktree on 2f613cb: git apply tools/measure/getup_way.patch, build nebenan_match_check in build-sim, and
# run this there. BANKS and GETUP as for training9.sh, JOBS at once (default 4). Without NB_ words it is the library.
#   NB_PATH=30  a meter the body would sink on its way costs this much against the pose, see nbBankFindLying
#   NB_TURN=1   and a radian the farthest turned bone has to go
#   NB_LIFT=2   the root rises by what is left, evened out over NB_REACH 32nds of the fade; 1: at once
#   NB_FADE=0.5 the seconds of the fade; NB_SAY=1 prints the frame chosen before and now and how many it looked at
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
OUT=${1:?} FALLS=${2:?} SEED=${3:?}
shift 3
export "$@" OUT FALLS BANKS=${BANKS:-~/v8d/banks} GETUP=${GETUP:-~/data/cmu/getup.nbbank}
eval "$(grep '^STYLES30=' tools/protomotions/training9.sh)"
i=0
for s in ${STYLES30//,/ }; do
	echo "$s $((SEED + i))"
	i=$((i + 1))
done | xargs -P "${JOBS:-4}" -L 1 bash -c 'mkdir -p "$OUT/$0"
	build-sim/bin/nebenan_match_check --bank "$BANKS/$0.nbbank" --getup "$GETUP" \
		getup "$OUT/$0" "$FALLS" "$1" > "$OUT/$0.log"'
~/ProtoMotions/.venv/bin/python -I tools/measure/getup_fade.py "$OUT"
