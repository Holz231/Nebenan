"""limit_move.py repo A B Style...: the banks of two folders frame by frame: in how many frames a bone lies or is turned
elsewhere in the world, how far, and its turns over 10 degrees and steps over 100 mm from one frame to the next before
and after. Needs numpy; python -I. For limit_share.py, 22 December 2026, see "Übrige Gelenke über den Grenzen" in
docs/Roadmap.md."""
import json
import os
import sys

import numpy as np

REPO, A, B = sys.argv[1:4]
STYLES = sys.argv[4:]
sys.argv = ['bank_diff.py', REPO, '1', A, B]  # as bank_diff reads them on import
sys.path.insert(0, os.path.join(REPO, 'tools', 'measure'))
import bank_diff as bd  # noqa: E402

BONES = json.load(open(os.path.join(REPO, 'tools', 'mannequin', 'bones.json')))['bones']


def mul(a, b):
    ax, ay, az, aw = np.moveaxis(a, -1, 0)
    bx, by, bz, bw = np.moveaxis(b, -1, 0)
    return np.stack([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz], axis=-1)


def turn(q, v):
    return mul(mul(q, np.broadcast_to(np.append(v, 0.0), q.shape)), q * np.array([-1.0, -1.0, -1.0, 1.0]))[..., :3]


def world(data):
    p, q = [data[:, :3].astype(float)], [data[:, 3:7].astype(float)]
    for i in range(1, len(BONES)):
        up = BONES[i]['parent']
        r = data[:, 4 * i + 3:4 * i + 7].astype(float)
        q.append(mul(q[up], mul(np.broadcast_to(np.array(BONES[i]['q'], dtype=float), r.shape), r)))
        p.append(p[up] + turn(q[up], np.array(BONES[i]['p'], dtype=float)))
    return np.stack(p, axis=1), np.stack(q, axis=1)


def angle(a, b):
    dot = np.abs((a * b).sum(axis=-1)) / np.linalg.norm(a, axis=-1) / np.linalg.norm(b, axis=-1)
    return np.degrees(2.0 * np.arccos(np.clip(dot, 0.0, 1.0)))


def compare(style):
    motions, a = bd.read_bank(os.path.join(A, style + '.nbbank'))
    others, b = bd.read_bank(os.path.join(B, style + '.nbbank'))
    if [tuple(m) for m in motions] != [tuple(m) for m in others]:
        raise ValueError('%s: the banks do not hold the same motions' % style)
    pa, qa = world(a)
    pb, qb = world(b)
    follows = np.ones(len(a), dtype=bool)
    follows[np.cumsum([0] + [int(n) for _, n in motions])[:-1]] = False
    k = np.flatnonzero(follows)
    steps = [1000.0 * np.linalg.norm(p[k] - p[k - 1], axis=2) for p in (pa, pb)]
    turns = [angle(q[k], q[k - 1]) for q in (qa, qb)]
    return [1000.0 * np.linalg.norm(pa - pb, axis=2), angle(qa, qb), *steps, *turns]


def show(title, parts):
    moved, turned, steps_a, steps_b, turns_a, turns_b = (np.concatenate([part[i] for part in parts]) for i in range(6))
    other = (moved > 0.05) | (turned > 0.05)
    print('== %s: %d frames, %d other (%.1f %%)' % (title, len(moved), other.any(axis=1).sum(),
                                                    100.0 * other.any(axis=1).mean()))
    for i, bone in enumerate(BONES):
        c = other[:, i]
        if c.any():
            print('  %-16s %6d frames; mm median %5.1f 95 %% %6.1f most %6.1f; degrees %4.1f %5.1f %5.1f; '
                  'turns over 10 degrees %d, %d; steps over 100 mm %d, %d' % (
                      bone['name'], c.sum(), *np.percentile(moved[c, i], (50, 95, 100)),
                      *np.percentile(turned[c, i], (50, 95, 100)), (turns_a[:, i] > 10.0).sum(),
                      (turns_b[:, i] > 10.0).sum(), (steps_a[:, i] > 100.0).sum(), (steps_b[:, i] > 100.0).sum()))


def main():
    every = []
    for style in STYLES:
        every.append(compare(style))
        show(style, every[-1:])
    if len(every) > 1:
        show('all', every)


if __name__ == '__main__':
    main()
