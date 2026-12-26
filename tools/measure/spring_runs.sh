#!/bin/bash
# spring_runs.sh out name epochs seed [VAR=x ...]: one short training of the comparison of the springs, C8 in
# docs/Roadmap.md, and then how many pieces of 100STYLE its network keeps on the ground that it has not learned. The
# training runs in a measuring copy, a second worktree on d784b74 with spring_lead.patch applied and nebenan_sim built
# in its build-sim. The same call again goes on from the last checkpoint, which has the name of the run in results of
# ProtoMotions. Two runs at a time take 20 minutes for 340 epochs and 9.1 GB of an RTX 4070 SUPER, three do not fit.
#
# For the recipe of today: a worktree of the commit that changed spring_stiffness.patch last, with that patch, which has
# the first and the last of these switches and NB_SPRING_STIFFNESS=2, twice the stiffness of nebenan.py.
#
# VAR      NB_SPRING_DAMPING=0.5  half the damping of nebenan.py
#          NB_SPRING_RATIO=2      this damping ratio for every joint
#          NB_SPRING_LEAD=1       the target of every joint goes on by damping / stiffness of its spring, which is how
#                                 late the joint comes, at the speed the motion file gives its bodies
#          NB_SPRING_SPEED=poses  at the speed it turns with from the pose the recording has now to the target instead
#          NB_EVAL_EVERY=200      epochs between two evaluations, and between two checkpoints that stay
# LEAD     seconds the targets go on when the network is measured, for one that learned with NB_SPRING_LEAD=1: 0.1 with
#          the damping of nebenan.py, 0.05 with half of it
# FOLLOW   1 for a network of the recipe since 25 December 2026: the pieces it is measured with go after its figure too
# SEEDS    the draws of 160 walking and 160 running pieces, default 11 12 13 14
# MOTIONS  what the network learns, default out/quarter.pt, drawn there from ~/nebenan_t8d.pt by motion_subset.py
# STYLES   what it is measured with, default ~/v8d/style.pt
# COPY     the measuring copy, default ~/nb-springs; PROTO the checkout of ProtoMotions, default ~/ProtoMotions
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$1"
OUT=$(realpath "$1") NAME=$2 EPOCHS=$3 SEED=$4 SPEED=around
shift 4
case " $* " in *" NB_SPRING_SPEED=poses "*) SPEED=poses ;; esac
COPY=${COPY:-$HOME/nb-springs}
MOTIONS=${MOTIONS:-$OUT/quarter.pt}
RUN=nebenan_springs_$NAME
export NEBENAN_SIM_LIBRARY=$COPY/build-sim/bin/libnebenan_sim.so PYTORCH_CUDA_ALLOC_CONF=expandable_segments:True
cd "${PROTO:-$HOME/ProtoMotions}" || exit 1
PYTHON=.venv/bin/python
if [ ! -s "$MOTIONS" ]; then
	"$PYTHON" -I "$HERE/motion_subset.py" ~/nebenan_t8d.pt "$MOTIONS" 0.25 8 || exit 1
fi
env "$@" nice -n 10 "$PYTHON" "$COPY/tools/protomotions/sim/run.py" protomotions/train_agent.py \
	--robot-name nebenan --simulator nebenan --experiment-path "$COPY/tools/protomotions/mimic_match8.py" \
	--experiment-name "$RUN" --motion-file "$MOTIONS" --num-envs 1024 --batch-size 4096 --headless true \
	--training-max-iterations "$EPOCHS" --seed "$SEED" >> "$OUT/$NAME.log" 2>&1 || exit 1
env "$@" CUDA_VISIBLE_DEVICES= nice -n 10 "$PYTHON" "$COPY/tools/protomotions/sim/run.py" \
	"$COPY/tools/protomotions/export_tracker.py" --checkpoint "results/$RUN/last.ckpt" --out "$OUT/$NAME.bin" \
	--motion-file "$MOTIONS" --check 0 > "$OUT/$NAME.export.log" 2>&1 || exit 1
export CUDA_VISIBLE_DEVICES= OMP_NUM_THREADS=1
for s in ${SEEDS:-11 12 13 14}; do
	nice -n 10 "$PYTHON" -I "$HERE/spring_lag.py" "$NEBENAN_SIM_LIBRARY" "${STYLES:-$HOME/v8d/style.pt}" \
		--tracker "$OUT/$NAME.bin" --learned "$MOTIONS" --lead "${LEAD:-0}" --speed "$SPEED" --seed "$s" \
		${FOLLOW:+--follow} \
		> "$OUT/$NAME.$s.txt" 2>&1 &
done
wait
grep -H 'kept\|fro' "$OUT/$NAME".*.txt | sed "s|^$OUT/||"
