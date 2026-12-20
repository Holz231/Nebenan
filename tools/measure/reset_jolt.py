"""reset_jolt.py LIB TRACKER BANK_BEFORE BANK_AFTER: what the limits of the ankles do to a figure that the trainer puts
into a frame of a motion, as ProtoMotions starts an episode, before and after the feet of the bank were turned back to
their limits (export_motion.feet_within). Every frame of the bank that is no mirror image: the figure of the training
simulator (LIB, libnebenan_sim.so) put into it one meter above the ground, without gravity and at rest, its springs
(of TRACKER, as export_tracker.py writes it) pulling to the same pose, so that nothing moves it but a joint past its
limits; then two steps of 1/60 s. Per group of frames, by how far the second bank has a foot turned back: how fast the
feet turn after the first step and how far their coordinates have gone after the second, a thirtieth of a second, the
step of the network. Run with the Python of ProtoMotions and -I, from the repo. See the README of this folder."""
import os
import struct
import sys
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
if not os.path.isdir(os.path.join(ROOT, 'protomotions')):
    ROOT = os.path.expanduser('~/nb-t8/tools')
for folder in ('mannequin', 'protomotions', os.path.join('protomotions', 'sim')):
    sys.path.insert(0, os.path.join(ROOT, folder))
import export_motion as em  # noqa: E402
from nebenan.env import Sim  # noqa: E402

FEET = (15, 18)


def springs(path):
    with open(path, 'rb') as f:
        magic, version, bodies, dofs, inputs, anchor, layers = struct.unpack('<8s6i', f.read(32))
        if (magic, bodies, dofs) != (b'NBTRACK1', 19, 46):
            raise ValueError('%s is no NBTRACK1 of the humanoid' % path)
        f.seek(4 * (layers + 1 + 3 + 2 * inputs + 2 * dofs), 1)
        return np.frombuffer(f.read(16 * bodies), '<f4').reshape((4, bodies))


def read(path):
    data = open(path, 'rb').read()
    _, bones, motions, _ = struct.unpack('<4i', data[8:24])
    table, at = [], 28
    for _ in range(motions):
        table.append((data[at + 4:at + 36].rstrip(b'\0').decode(), struct.unpack('<i', data[at:at + 4])[0]))
        at += 36
    return table, np.frombuffer(data[at:], dtype='<f4').reshape(-1, 7 + 4 * (bones - 1) + 2).astype(float)


def main():
    lib, tracker, before, after = sys.argv[1:5]
    bodies = em.model_joints(os.path.join(ROOT, 'protomotions', 'nebenan_humanoid.xml'))
    start, at = {}, 0
    for i, (_, hinges) in enumerate(bodies[1:], 1):
        start[i] = slice(at, at + len(hinges))
        at += len(hinges)
    table, a = read(before)
    _, b = read(after)
    sim = Sim(lib, 1, 1, gravity=False)
    sim.set_springs(*springs(tracker))
    zero = np.zeros((1, 3), np.float32)

    def trial(row):
        coords = []
        for i, (_, hinges) in enumerate(bodies[1:], 1):
            r = row[7 + 4 * (i - 1):11 + 4 * (i - 1)]
            coords += em.angles(em.matrix(np.append(em.turn(r[:3]), r[3])), hinges) if hinges else []
        c = np.array(coords, np.float32)[None, :]
        p = em.turn(row[0:3]).astype(np.float32)[None, :] + np.array([[0.0, 0.0, 1.0]], np.float32)
        q = np.append(em.turn(row[3:6]), row[6]).astype(np.float32)[None, :]
        sim.reset(np.arange(1), p, q, zero, zero, c, np.zeros_like(c))
        sim.set_targets(c)
        sim.step()
        spin = np.linalg.norm(sim.body_spin[0], axis=1)
        fast = max(spin[i] for i in FEET)
        sim.step()
        gone = np.abs(sim.dof_pos[0] - c[0])
        return fast, float(np.degrees(max(gone[start[i]].max() for i in FEET)))

    groups = {'no foot turned back': [], 'a foot turned back by up to 5 degrees': [], 'a foot turned back by over 5 degrees': []}
    k = 0
    for name, frames in table:
        if not name.endswith('_mirror'):
            for row_a, row_b in zip(a[k:k + frames], b[k:k + frames]):
                turn = 0.0
                for i in FEET:
                    qa, qb = row_a[7 + 4 * (i - 1):11 + 4 * (i - 1)], row_b[7 + 4 * (i - 1):11 + 4 * (i - 1)]
                    if not np.array_equal(qa, qb):
                        turn = max(turn, float(np.degrees(2.0 * np.arccos(min(abs(float(qa @ qb)), 1.0)))), 1.0e-6)
                key = 'no foot turned back' if turn == 0.0 else 'a foot turned back by up to 5 degrees' if turn <= 5.0 else \
                    'a foot turned back by over 5 degrees'
                groups[key].append(trial(row_a) + (trial(row_b) if turn > 0.0 else ()))
        k += frames
    sim.close()
    for key, rows in groups.items():
        if rows:
            r = np.array(rows)
            print('%-38s %4d frames: after 1/60 s the feet turn at %.2f rad/s in the mean, %.1f at most; after 1/30 s they '
                  'have gone %.1f degrees in the mean, %.1f at most' % (
                      key, len(r), r[:, 0].mean(), r[:, 0].max(), r[:, 1].mean(), r[:, 1].max()))
            if r.shape[1] > 2:
                print('%-38s      with the feet turned back: %.2f rad/s in the mean, %.1f at most; gone %.1f degrees in the '
                      'mean, %.1f at most' % ('', r[:, 2].mean(), r[:, 2].max(), r[:, 3].mean(), r[:, 3].max()))


if __name__ == '__main__':
    main()
