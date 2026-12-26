"""jerk_substeps.py: how much of the jerk of a tracked figure comes from how finely Box3D computes a step (F103 C10 in
docs/Roadmap.md). A network plays pieces of recordings it did not learn, the motion going after the figure as in the
game, once for every number of substeps asked for, with the same pieces, the same network and no training:

  cd ~/ProtoMotions
  .venv/bin/python -I ~/nb-t8/tools/measure/jerk_substeps.py LIBRARY MOTIONS.pt --tracker tracker.bin \\
      [--learned LEARNED.pt] [--substeps 4 6 8] [--count 320] [--seed 11]

A row for walking and one for running: how many figures the network kept to the end, the jerk of the bodies beside that
of the recordings (how fast their acceleration changes, 30 samples a second, the mean over the bodies, the median over
the time the network goes on for another half second), the same for pelvis, hands and feet, and what a step of a
sixtieth of a second costs a figure on one core. Every number of substeps runs in a process and on a core of its own,
40 s for 320 figures.

Which part of the solver it is: with a library built with solver_sweeps.patch the environment repeats its sweeps, and
they pass on to every run: NB_SOLVE and NB_RELAX, how often a substep goes over its constraints before and after it
moves the bodies, one without; NB_ONLY=1 repeats the joints alone, NB_ONLY=2 the contacts alone; NB_JOINT_HERTZ and
NB_JOINT_DAMPING, the stiffness and damping a joint is held together with, NB_CONTACT_HERTZ and NB_CONTACT_DAMPING
those of the contacts."""
import argparse
import os
import subprocess
import sys
import time

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import spring_lag as lag  # noqa: E402

LATER = 15  # decisions the network has to go on for, for a moment to count


def third(x):
    """The jerk of places sampled 30 times a second, in meters a second cubed"""
    return np.linalg.norm(x[3:] - 3 * x[2:-1] + 3 * x[1:-2] - x[:-3], axis=-1) * lag.RATE ** 3


def play(args, substeps):
    os.sched_setaffinity(0, {min(os.sched_getaffinity(0)) if args.core is None else args.core})
    figures = lag.Figures(args.library, args.motions, args.count, args.seed, args.learned, 'around', args.steered)
    spent, real = [], lag.Sim.step

    def step(sim, seconds, _, times):
        begin = time.perf_counter()
        real(sim, seconds, substeps, times)
        spent.append((time.perf_counter() - begin) / times)

    lag.Sim.step = step
    with open(args.tracker, 'rb') as f:
        told = figures.play(True, tracker=f.read(), follow=True)
    own, kept = np.array(told['place']), told['kept'][lag.SETTLE - 1:]
    recorded = figures.place[lag.SETTLE + 1:lag.SETTLE + 1 + len(own)]
    counts = kept[np.minimum(np.arange(len(own)) + LATER, len(own) - 1)][3:]
    jerk, jerk_recorded = third(own), third(recorded)
    for gait, at in figures.gaits:
        now = counts[:, at]

        def middles(what):
            return tuple(np.median(x[:, at][now][:, figures.of(what)].mean(-1)) for x in (jerk, jerk_recorded))

        parts = ', '.join('%s %.0f (%.0f)' % ((name,) + middles(what))
                          for name, what in (('pelvis', 'pelvis'), ('hands', 'hand'), ('feet', 'foot')))
        print('%2d substeps, %-10s kept %3d of %3d; jerk %3.0f, recordings %3.0f; %s; %.3f ms a step' % (
            (substeps, gait, kept[-1][at].sum(), args.count // 2) + middles('.*') + (
                parts, 1000 * np.median(spent) / args.count)), flush=True)


def main():
    parser = argparse.ArgumentParser(description='the jerk of a tracked figure by the substeps of a step')
    parser.add_argument('library')
    parser.add_argument('motions')
    parser.add_argument('--tracker', required=True)
    parser.add_argument('--learned')
    parser.add_argument('--steered', action='store_true', help='MOTIONS holds steered motions, not recordings')
    parser.add_argument('--substeps', type=int, nargs='+', default=[4, 6, 8])
    parser.add_argument('--count', type=int, default=320)
    parser.add_argument('--seed', type=int, default=11)
    parser.add_argument('--core', type=int, help='the core to run on, the program chooses them itself')
    args = parser.parse_args()
    if len(args.substeps) == 1:
        play(args, args.substeps[0])
        return
    call, cores = sys.argv[1:], sorted(os.sched_getaffinity(0))
    if '--substeps' in call:
        at = call.index('--substeps')
        del call[at:at + 1 + len(args.substeps)]
    # every other core: two threads of one core would slow each other down
    runs = [subprocess.Popen([sys.executable, '-I', os.path.abspath(__file__)] + call + [
        '--substeps', str(n), '--core', str(cores[2 * i % len(cores)])], stdout=subprocess.PIPE, text=True)
        for i, n in enumerate(args.substeps)]
    for run in runs:
        print(run.communicate()[0], end='', flush=True)
        if run.returncode != 0:
            sys.exit(run.returncode)


if __name__ == '__main__':
    main()
