"""jerk_source.py: where the jerk of a figure comes from that a network drives, see "Ruckeln verglichen" in
docs/Roadmap.md. The network plays pieces of recordings on the ground, the recordings go after their figures as in
the game. Told, walking and running: how much the output changes from one decision to the next, in radians over all
joints, and how much the noise of the training alone makes it change; the jerk, the third difference of the places of
the bodies a decision apart, mean over the bodies, median over the time, beside that of the recordings; the same
around the decisions in which a foot comes down or lifts. Then the output is held for four decisions of every twelve,
of all joints or of those of a part of the body, and the jerk is told of the two windows that lie wholly within,
beside the same two without holding: what holding a part takes away comes from the changing output for it. A figure
counts while the network keeps it for half a second more.

In ~/ProtoMotions, a minute: .venv/bin/python -I ~/nb-t8/tools/measure/jerk_source.py \\
    ~/nebenan_train8/libnebenan_sim.so ~/v8d/style.pt --tracker NETWORK.bin --learned MOTIONS_IT_LEARNED.pt"""
import argparse
import importlib.util
import math
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
LOG_STD = -2.9  # of the noise of the training on the output, actor_logstd of the recipe
CYCLE, HELD = 12, 5  # of CYCLE decisions the output of the first stays for the HELD - 1 after it
PARTS = {'nothing': None, 'all joints': '', 'the legs': 'thigh|shin|foot', 'the arms': 'upper_arm|forearm|hand',
         'the trunk': 'belly|ribs|lower_chest|chest|neck|head'}


def play(args, part):
    """Lines about one play with the output for a part held"""
    spec = importlib.util.spec_from_file_location('spring_lag', os.path.join(HERE, 'spring_lag.py'))
    lag = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(lag)
    figures = lag.Figures(args.library, args.motions, args.pieces, args.seed, args.learned)
    joints = [] if PARTS[part] is None else np.concatenate(
        [np.arange(figures.starts[b], figures.starts[b + 1]) for b in figures.of(PARTS[part])])
    forces, held, set_targets, step = [], [None], lag.Sim.set_targets_on, lag.Sim.step

    def held_targets(self, rotations, turn):
        phase = len(forces) % CYCLE
        held[0] = turn.copy() if phase == 0 else held[0]
        turn = turn.copy()
        if phase < HELD and len(joints):
            turn[:, joints] = held[0][:, joints]
        return set_targets(self, rotations, turn)

    def told_step(self, *how):
        step(self, *how)
        forces.append(self.body_force.copy())

    lag.Sim.set_targets_on, lag.Sim.step = held_targets, told_step
    with open(args.tracker, 'rb') as file:
        played = figures.play(True, tracker=file.read(), follow=True)

    def jerk(places):
        third = places[3:] - 3 * places[2:-1] + 3 * places[1:-2] - places[:-3]
        return np.linalg.norm(third, axis=-1).mean(-1) * 27000.0

    rows = len(played['place'])
    # a window of four places begins with one and has the outputs of the three decisions after it
    phase = (len(forces) - rows + np.arange(rows - 3)) % CYCLE
    ground = np.linalg.norm(np.array(forces)[-rows:, :, figures.of('foot')], axis=-1) > 20.0
    out = []
    for name, gait in figures.gaits:
        kept = played['kept'][lag.SETTLE - 1:, gait]
        late = kept[np.minimum(np.arange(rows) + 15, rows - 1)][3:]
        own = jerk(played['place'][:, gait])
        within = np.isin(phase, (0, 1))
        out.append('%.0f %s' % (np.median(own[within][late[within]]), name))
        if part != 'nothing':
            continue
        recorded = jerk(figures.place[lag.SETTLE + 1:lag.SETTLE + 1 + rows, gait])
        change = np.linalg.norm(np.diff(played['given'][:, gait], axis=0), axis=-1)[kept[1:]].mean()
        turns = ground[1:, gait] != ground[:-1, gait]
        near = (turns[:-2] | turns[1:-1] | turns[2:]).any(-1)
        print('%s: the output changes by %.2f rad a decision, by the noise of the training alone by %.2f' % (
            name, change, noise(figures)))
        print('   jerk %.0f m/s^3, of the recordings %.0f; where a foot comes down or lifts, %.0f %% of the time, %.0f '
              'and %.0f, else %.0f and %.0f' % ((np.median(own[late]), np.median(recorded[late]),
                                               100.0 * near[late].mean()) + tuple(
                  np.median(x[late & m]) for m in (near, ~near) for x in (own, recorded))))
    return '   %-11s %s' % (part, ', '.join(out))


def noise(figures):
    from protomotions.envs.action.config import make_pd_action_config
    scale = np.array([float(x) for x in make_pd_action_config(figures.config).params['pd_action_scale']])
    return math.exp(LOG_STD) * math.sqrt(2.0 * (scale ** 2).sum())


def main():
    parser = argparse.ArgumentParser(description='where the jerk of a figure comes from that a network drives')
    parser.add_argument('library')
    parser.add_argument('motions')
    parser.add_argument('--tracker', required=True, help='a network of export_tracker.py')
    parser.add_argument('--learned', default=None, help='the motions it was trained on, to leave them out')
    parser.add_argument('--pieces', type=int, default=320)
    parser.add_argument('--seed', type=int, default=11)
    args = parser.parse_args()
    with ProcessPoolExecutor(len(PARTS)) as pool:
        lines = [pool.submit(play, args, part) for part in PARTS]
        told = [line.result() for line in lines]
    print('jerk within four decisions in which the output is held for')
    print('\n'.join(told))


if __name__ == '__main__':
    sys.path.insert(0, os.getcwd())
    main()
