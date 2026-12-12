"""Reset regression for the CPU trainer. Run with python -B test_reset.py LIB TRACKER.
LIB is libnebenan_sim.so and TRACKER is an NBTRACK1 export (spring settings only).
For comparison use --baseline PATH with the previous build. The candidate must pass.
"""
import argparse
import json
from pathlib import Path
import struct
import sys

import numpy as np


FIELDS = 'body_pos body_vel body_spin body_force body_rot dof_pos dof_vel dof_force'.split()
TICKS = [1, 2, 60]


def springs(path):
    with open(path, 'rb') as f:
        magic, version, bodies, dofs, inputs, anchor, layers = struct.unpack('<8s6i', f.read(32))
        if (magic, version, bodies, dofs) != (b'NBTRACK1', 1, 19, 46):
            raise ValueError('expected an NBTRACK1 humanoid with 19 bones and 46 coordinates')
        f.seek(4 * (layers + 1 + 3 + 2 * inputs + 2 * dofs), 1)
        return np.frombuffer(f.read(16 * bodies), '<f4').reshape((4, bodies))


def run(library, settings, seed, height, gravity, count=1, worlds=1, reset=True, moving=False):
    from nebenan.env import Sim
    sim = Sim(library, count, worlds, gravity=gravity)
    try:
        assert sim.bodies == 19 and sim.dofs == 46
        sim.set_springs(*settings)
        zero = np.zeros((count, 3), np.float32)
        coords = np.zeros((count, sim.dofs), np.float32)
        root = np.array([[i * 1.5, 0, height] for i in range(count)], np.float32)
        rot = np.tile([0., 0., 0., 1.], (count, 1))
        sim.reset(np.arange(count), root, rot, zero, zero, coords, coords)
        # Half a second of neutral targets vs. alternating targets at 30 Hz.
        rng = np.random.default_rng(seed if seed is not None else 0)
        for _ in range(15):
            targets = rng.uniform(-0.25, 0.25, coords.shape)
            if seed is None:
                targets[0] = 0
            sim.set_targets(targets)
            sim.step(times=2)
        if reset:
            speed = np.array([[0.7, 0., 0.]]) if moving else zero[:1]
            spin = np.array([[0., 0., 0.2]]) if moving else zero[:1]
            sim.reset([0], root[:1], rot[:1], speed, spin, coords[:1], coords[:1])
        sim.set_targets(coords)
        states = []
        for tick in range(61):
            if tick:
                sim.step()
            states.append([getattr(sim, key).copy() for key in FIELDS])
        return [np.stack(series) for series in zip(*states)]
    finally:
        sim.close()


def identical(a, b, index):
    return all(x[index].tobytes() == y[index].tobytes() for x, y in zip(a, b))


def compare(library, settings, seeds, height, gravity, moving=False):
    args = (height, gravity)
    ref = run(library, settings, None, *args, moving=moving)
    differences = []
    matches = 0
    for seed in range(seeds):
        changed = run(library, settings, seed, *args, moving=moving)
        if seed == 0:
            control = run(library, settings, seed, *args, moving=moving)
            assert identical(changed, control, slice(None)), 'same-history control failed'
        assert identical(ref, changed, 0), 'different visible state immediately after reset'
        matches += int(identical(ref, changed, slice(None)))
        differences.append([np.linalg.norm(x[TICKS] - y[TICKS], axis=-1).max(axis=(1, 2))
                            for x, y in zip(ref[:3], changed[:3])])
    data = np.array(differences, dtype=np.float64)
    data[:, 0] *= 1000
    return dict(height=height, gravity=gravity, moving=moving, identical=matches,
                median_max_pos_mm=np.median(data[:, 0], axis=0).tolist(),
                max_pos_mm=data[:, 0].max(axis=0).tolist(),
                max_vel_m_s=data[:, 1].max(axis=0).tolist(),
                max_spin_rad_s=data[:, 2].max(axis=0).tolist())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library')
    parser.add_argument('tracker')
    parser.add_argument('--baseline')
    parser.add_argument('--sim-dir', default=Path(__file__).parent)
    parser.add_argument('--seeds', type=int, default=32)
    args = parser.parse_args()
    if args.seeds < 1:
        parser.error('specify at least one seed')
    sys.path.insert(0, str(args.sim_dir))
    settings = springs(args.tracker)
    tests = [(1., True), (0.98, True), (3., False), (1., True, True)]
    report = dict(ticks=TICKS, seeds=args.seeds, seconds_per_tick=1/60, substeps=4,
                  fields=FIELDS, tracker=Path(args.tracker).name)
    if args.baseline:
        report['baseline'] = [compare(args.baseline, settings, args.seeds, *case) for case in tests]
    report['candidate'] = [compare(args.library, settings, args.seeds, *case) for case in tests]
    # Two figures per world. Env 0 is reset. Other figures continue with the same targets.
    partial = 0
    for worlds in (1, 2):
        for seed in range(min(args.seeds, 8)):
            params = (args.library, settings, seed, 1., True, 2 * worlds, worlds)
            without = run(*params, reset=False)
            with_reset = run(*params)
            assert identical(without, with_reset, np.s_[:, 1:]), 'reset disturbed a sibling'
            if seed == 0:
                reference = with_reset
            assert identical(reference, with_reset, np.s_[:, 0]), 'history leaked in shared world'
            partial += 1
    report['partial_reset_pairs'] = partial
    print(json.dumps(report, indent=2))
    if any(row['identical'] != args.seeds for row in report['candidate']):
        raise SystemExit('state depends on previous episode')


if __name__ == '__main__':
    main()
