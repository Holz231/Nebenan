"""check_pushes.py library push_dir cut_dir pushes.json [count]: checks the pushes of recordings in the simulator
nebenan, E16 in the roadmap, before they go into a training. Run in the environment of ProtoMotions from its folder, with
tools/protomotions/sim on the path (it puts it there).

1. Impulse: RecordedPushes, stepped over every piece at 30 decisions a second, gives each push the impulse of its
   recording times scale times the mass of the figure over that of the person, in its direction.
2. Place: a figure put into the pose of the frame of the peak has the point of its bone where the end of the pole was,
   for the motion and its mirror image.
3. Strength and direction: count pieces and their mirror images, followed from 0.5 s before the push to 1.2 s after its
   start by the springs alone (every joint pulled toward the motion one decision ahead, the springs of the training,
   no network), once without the push and with it at 0.5, 1 and 2 times its strength. How far the pelvis goes along the
   push, against how far it went in the recording; and how many fall (pelvis below 0.5 m).
4. The recordings themselves: how much faster the center of mass of the figure, posed frame by frame as the motion has
   it, gets along the push from its start to its end, against the impulse of the push over the mass. Below 1 where the
   person braced against it with the feet. Printed before 3.
Reads the files only, runs nothing of them."""
import csv
import json
import math
import os
import sys

import numpy as np
import torch

HERE = os.path.dirname(os.path.abspath(__file__))
SIM = os.path.join(HERE, 'sim')
sys.path.insert(0, SIM)
from nebenan.env import Sim  # noqa: E402
from nebenan.pushes import RecordedPushes  # noqa: E402

FPS, PHYSICS, SUBSTEPS = 30, 60, 4


def load(path):
    with np.load(path, allow_pickle=False) as z:
        return {k: z[k] for k in z.files}


def springs(sim):
    """The springs of the training, as simulator.py sets them from the robot of ProtoMotions"""
    from protomotions.robot_configs.factory import robot_config

    rc = robot_config('nebenan')
    info = rc.kinematic_info
    control = rc.control.control_info
    hertz, ratio, torque, armature = (np.zeros(sim.bodies, np.float32) for _ in range(4))
    start = 0
    for bone, count in enumerate([len(a) for a in info.hinge_axes_map.values()], start=1):
        values = [[control[n].require(k) for n in info.dof_names[start:start + count]]
                  for k in ('stiffness', 'damping', 'armature', 'effort_limit')]
        start += count
        stiffness, damping, armature[bone], torque[bone] = (v[0] for v in values)
        hertz[bone] = sim.hertz(bone, stiffness, armature[bone])
        ratio[bone] = damping * 2.0 * math.pi * hertz[bone] / (2.0 * stiffness) if stiffness > 0.0 else 0.0
    sim.set_springs(hertz, ratio, torque, armature)
    return list(info.body_names)


def state(m, k):
    """root place, rotation x y z w, velocity, angular velocity, joint coordinates and their speeds at frame k"""
    q = m['qpos']
    a, b = max(k - 1, 0), min(k + 1, len(q) - 1)
    span = (b - a) / float(m['fps'])
    rot = q[k, [4, 5, 6, 3]]
    qa, qb = q[a, [4, 5, 6, 3]], q[b, [4, 5, 6, 3]]
    # angular velocity from the turn between the frames around k, in the world
    d = quat_mul(qb, quat_conj(qa))
    d = d if d[3] >= 0 else -d
    angle = 2.0 * math.atan2(np.linalg.norm(d[:3]), d[3])
    axis = d[:3] / max(np.linalg.norm(d[:3]), 1e-12)
    return (q[k, :3], rot, (q[b, :3] - q[a, :3]) / span, axis * angle / span, q[k, 7:], (q[b, 7:] - q[a, 7:]) / span)


def quat_mul(a, b):
    x1, y1, z1, w1 = a
    x2, y2, z2, w2 = b
    return np.array([w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2, w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2,
                     w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2, w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2])


def quat_conj(q):
    return np.array([-q[0], -q[1], -q[2], q[3]])


def rotate(q, v):
    """v rotated by the quaternions q, x y z w, both [n, ...]"""
    u, w = q[..., :3], q[..., 3:4]
    t = 2.0 * np.cross(u, v)
    return v + w * t + np.cross(u, t)


def main():
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    library, push_dir, cut_dir, table_path = sys.argv[1:5]
    count = int(sys.argv[5]) if len(sys.argv) > 5 else 60
    with open(table_path) as f:
        table = json.load(f)
    with open(os.path.join(cut_dir, 'pieces.csv')) as f:
        pieces = {p['piece']: p for p in csv.DictReader(f)}
    names = sorted(table)
    probe = Sim(library, 1, worlds=1)
    figure = float(probe.masses().sum())
    probe.close()

    # 1. impulse
    from protomotions.robot_configs.factory import robot_config
    bodies = list(robot_config('nebenan').kinematic_info.body_names)
    pushes = RecordedPushes(table_path, names, bodies, figure, 'cpu')
    worst, total = 0.0, 0.0
    longest = max(int(pieces[n]['frames']) for n in names)
    sums = np.zeros((len(names), 3))
    ids = torch.arange(len(names))
    for step in range(longest + int(FPS * 0.5)):
        envs, _, forces, _ = pushes.forces(ids, torch.full((len(names),), step / FPS), 1.0 / FPS)
        np.add.at(sums, envs, forces.astype(np.float64) / FPS)
    for k, n in enumerate(names):
        r = table[n]
        want = sum(max(v, 0.0) for v in r['curve']) / r['rate'] * r['scale'] * figure / r['mass'] * np.array(
            r['direction'])
        worst = max(worst, float(np.linalg.norm(sums[k] - want)))
        total += float(np.linalg.norm(want))
    print('1. impulse: %d pieces with a push, %.0f N s on a figure of %.1f kg in all; stepped at %d a second each gets '
          'that of its recording within %.2e N s' % (len(names), total, figure, FPS, worst))

    # 2. place, and 3. strength: the first count trials that have a piece and its mirror image
    trials = []
    for n in names:
        if not table[n]['mirrored'] and n.replace(table[n]['trial'], table[n]['trial'] + '_mirror', 1) in table:
            trials.append(n)
    step = max(1, len(trials) // count)
    chosen = trials[::step][:count]
    cases = chosen + [n.replace(table[n]['trial'], table[n]['trial'] + '_mirror', 1) for n in chosen]
    motions = [load(os.path.join(cut_dir, n + '.npz')) for n in cases]
    rows = [json.load(open(os.path.join(push_dir, table[n]['trial'] + '.push.json'))) for n in cases]

    envs = len(cases)
    sim = Sim(library, 2 * envs, worlds=min(8, os.cpu_count() or 1))
    body_names = springs(sim)
    places = []
    for i, (n, m, row) in enumerate(zip(cases, motions, rows)):
        k = int(row['frame']) - int(pieces[n]['start'])
        root, rot, _, _, dofs, _ = state(m, k)
        sim.reset([i], root[None], rot[None], np.zeros((1, 3)), np.zeros((1, 3)), dofs[None], np.zeros((1, len(dofs))))
        bone = body_names.index(table[n]['bone'])
        point = sim.body_pos[i, bone] + rotate(sim.body_rot[i, bone][None], np.array(table[n]['local'])[None])[0]
        tip = np.array(row['tip'], np.float64)
        if table[n]['mirrored']:
            tip[1] = -tip[1]
        places.append(float(np.linalg.norm(point - tip)))
    places = np.array(places)
    print('2. place: in the pose of the peak the point of the bone lies from the end of the pole %.4f m in the mean, '
          '%.4f m at most (%d trials, %d mirror images)' % (places.mean(), places.max(), len(chosen), len(chosen)))

    before, after = 0.5, 1.2
    starts = [table[n]['start'] for n in cases]
    first = [max(int(round((s - before) * FPS)), 1) for s in starts]
    steps = int(round((before + after) * FPS))
    results = {}
    for factor in (0.0, 0.5, 1.0, 2.0):
        rows0 = [state(m, k) for m, k in zip(motions, first)]
        arrays = [np.stack([r[j] for r in rows0]).astype(np.float32) for j in range(6)]
        sim.reset(np.arange(envs), *arrays)
        start_pelvis = sim.body_pos[:envs, 0].copy()
        fell = np.zeros(envs, bool)
        for s in range(steps):
            # the puppets, 50 m aside, in the pose of the motion one decision ahead
            ahead = [state(m, min(k + s + 1, len(m['qpos']) - 1)) for m, k in zip(motions, first)]
            arrays = [np.stack([r[j] for r in ahead]).astype(np.float32) for j in range(6)]
            arrays[0] = arrays[0] + np.array([50.0, 0.0, 0.0], np.float32)
            sim.reset(np.arange(envs, 2 * envs), *arrays)
            rotations = np.concatenate([sim.body_rot[envs:], sim.body_rot[envs:]]).astype(np.float32)
            sim.set_targets_on(rotations, np.zeros((2 * envs, sim.dofs), np.float32))
            times = torch.tensor([(k + s) / FPS for k in first], dtype=torch.float)
            if factor > 0.0:
                e, b, fo, lo = pushes_of_cases(pushes, names, cases, times)
                sim.force(e, b, fo * factor, lo)
            else:
                sim.force([], [], np.zeros((0, 3)), np.zeros((0, 3)))
            sim.step(1.0 / PHYSICS, SUBSTEPS, PHYSICS // FPS)
            fell |= sim.body_pos[:envs, 0, 2] < 0.5
        moved = sim.body_pos[:envs, 0] - start_pelvis
        results[factor] = (moved, fell.copy())
    # 4. the recording itself: the velocity of the center of mass of the figure in the pose of the motion, frame by
    # frame, along the push; its rise from the start of the push to its end against the impulse over the mass
    masses = sim.masses().astype(np.float64)
    rise, expected, rise_early = [], [], []
    for n, m in zip(cases, motions):
        r = table[n]
        a = max(int(math.floor(r['start'] * FPS)) - 1, 1)
        b = min(int(math.ceil((r['start'] + len(r['curve']) / r['rate']) * FPS)) + 1, len(m['qpos']) - 2)
        centers = []
        for k in range(a - 1, b + 2):
            root, rot, _, _, dofs, _ = state(m, k)
            sim.reset([0], root[None].astype(np.float32), rot[None].astype(np.float32), np.zeros((1, 3), np.float32),
                      np.zeros((1, 3), np.float32), dofs[None].astype(np.float32),
                      np.zeros((1, len(dofs)), np.float32))
            centers.append((sim.body_pos[0].astype(np.float64) * masses[:, None]).sum(0) / masses.sum())
        centers = np.array(centers)
        velocity = (centers[2:] - centers[:-2]) * FPS / 2.0
        d = np.array(r['direction'][:2]) / max(np.linalg.norm(r['direction'][:2]), 1e-9)
        along_v = velocity[:, :2] @ d
        horizontal = float(np.linalg.norm(r['direction'][:2]))
        impulse = sum(max(v, 0.0) for v in r['curve']) / r['rate'] * r['scale'] / r['mass'] * horizontal
        rise.append(float(along_v[-1] - along_v[0]))
        rise_early.append(float(along_v.max() - along_v[0]))
        expected.append(impulse)
    rise, expected, rise_early = map(np.array, (rise, expected, rise_early))
    print('4. the recordings: from the start of the push to its end the center of mass of the posed figure gains %.2f '
          'm/s along the push in the median, %.2f at the most in between; the push alone would give %.2f (median of '
          'the ratios %.2f and %.2f)' % (float(np.median(rise)), float(np.median(rise_early)),
                                          float(np.median(expected)), float(np.median(rise / expected)),
                                          float(np.median(rise_early / expected))))
    sim.force([], [], np.zeros((0, 3)), np.zeros((0, 3)))
    sim.close()
    along = np.array([np.array(table[n]['direction'][:2]) / max(np.linalg.norm(table[n]['direction'][:2]), 1e-9)
                      for n in cases])
    recorded = np.array([m['qpos'][min(k + steps, len(m['qpos']) - 1), :2] - m['qpos'][k, :2]
                         for m, k in zip(motions, first)])
    want = np.sum(recorded * along, axis=1)
    print('3. strength and direction: %d pieces, the pelvis along the push from %.1f s before it to %.1f s after its '
          'start; in the recordings %.2f m in the median' % (envs, before, after, float(np.median(want))))
    for factor, (moved, fell) in results.items():
        got = np.sum(moved[:, :2] * along, axis=1)
        side = np.abs(moved[:, 0] * along[:, 1] - moved[:, 1] * along[:, 0])
        print('   push %.1f times: %.2f m along it in the median, off the recording by %.2f m in the median, %.2f m '
              'across it; %d of %d fell' % (factor, float(np.median(got)), float(np.median(np.abs(got - want))),
                                            float(np.median(side)), int(fell.sum()), envs))


def pushes_of_cases(pushes, names, cases, times):
    ids = torch.tensor([names.index(n) for n in cases])
    return pushes.forces(ids, times, 1.0 / FPS)


if __name__ == '__main__':
    main()
