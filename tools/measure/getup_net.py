"""getup_net.py: does a network get up, in the simulator of the training, from the pieces of getting up it did not learn
(E11 R3 in docs/Roadmap.md): what training9.sh packs, without the game around it. Run from the root of a checkout of
ProtoMotions, in its environment:

  .venv/bin/python -I ~/nb-t8/tools/measure/getup_net.py LIBRARY GETUP.pt --tracker tracker.bin [...]
      [--learned LEARNED.pt] [--from 0 1 2] [--count 320] [--seed 11]

For every network and every moment of --from, in seconds, at which the figure is set into the motion, a row for all
pieces and one for each way the figure lies half a second in, when the pose the ragdoll took has faded into the
recording: on its back, its belly or a side. How many of them the network keeps for a second, until the pelvis of the
recording is half a meter high, and to 3.5 s; and when half are lost. The motion goes after the figure, as in the game
and in the training. The game itself measures nebenan_match_check --track TRACKER --bank BANK --getup FILE getup COUNT.
Half a minute on one core for 320 pieces and one network."""
import argparse
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import spring_lag as lag  # noqa: E402

FRAMES, FADED, HIGH = 105, 15, 0.5


def belly_up(turned):
    """How far the front of the pelvis points up, from 1 on the back to -1 on the belly, of rotations x y z w: the x
    axis of a body of the model points ahead"""
    x, y, z, w = (turned[..., i] for i in range(4))
    return 2.0 * (x * z - w * y)


def main():
    parser = argparse.ArgumentParser(description='whether a network gets up in the simulator of the training')
    parser.add_argument('library')
    parser.add_argument('motions')
    parser.add_argument('--tracker', nargs='+', required=True)
    parser.add_argument('--learned')
    parser.add_argument('--from', dest='starts', type=float, nargs='+', default=[0.0])
    parser.add_argument('--count', type=int, default=320)
    parser.add_argument('--seed', type=int, default=11)
    args = parser.parse_args()
    # The first pieces of the falls alone, a later one begins on the way up
    lag.KINDS = {False: (('getting up', '_p00'), ('getting up', '_p00'))}
    for start in args.starts:
        lag.FRAMES, at = FRAMES, int(round(start * lag.RATE))
        figures = lag.Figures(args.library, args.motions, args.count, args.seed, args.learned)
        up = belly_up(figures.turned[1 + FADED][:, 0])
        ways = (('all', up < 2.0), ('on the back', up > 0.5), ('on the belly', up < -0.5),
                ('on a side', np.abs(up) <= 0.5))
        for key in ('place', 'turned', 'speed', 'spin', 'joints', 'joint_speeds'):
            setattr(figures, key, getattr(figures, key)[at:])
        figures.local, lag.FRAMES = figures.against_parent(figures.turned), FRAMES - at
        # The decision before the pelvis of the recording is high, the last one where it does not get there
        high = figures.place[1:lag.FRAMES, :, 0, 2] > HIGH
        rises = np.where(high.any(0), np.maximum(high.argmax(0) - 1, 0), len(high) - 1)
        for path in args.tracker:
            with open(path, 'rb') as file:
                kept = figures.play(True, tracker=file.read(), follow=True)['kept']
            until = kept[rises, np.arange(args.count)]
            for name, which in ways:
                if which.any():
                    k = kept[:, which]
                    print('%-12s from %.1f s, %-12s %3d pieces: kept 1 s %3.0f %%, until it rises %3.0f %%, to 3.5 s '
                          '%3.0f %%, half lost after %.1f s' % (
                              os.path.splitext(os.path.basename(path))[0], start, name, which.sum(),
                              100.0 * k[min(29, len(k) - 1)].mean(), 100.0 * until[which].mean(),
                              100.0 * k[-1].mean(), np.median(k.sum(0)) / lag.RATE), flush=True)


if __name__ == '__main__':
    main()
