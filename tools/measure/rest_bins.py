"""rest_bins.py repo dir_a dir_b: two folders of the recordings nebenan_match_check corpus writes (NBMOTION, every bone
in the world at 60 frames a second), the same runs with two libraries, at the 30 frames a second of the training data:
in how many frames a bone lies elsewhere and how far, and per folder how fast the bones turn against their parents
from frame to frame, how suddenly that changes, and how fast the hands go against the pelvis. Needs numpy; python -I.

21 December 2026, the 360 motions Training 8d plays after its banks, 648 360 frames. The library that holds its hinges
(8832818) against the one before (69bcbe8): a bone elsewhere in 8546 frames (1.32 %), the wrists by 4.0 mm in the
median, 138.8 at 95 % and 343.4 at the most, over 20 mm in 2383; an ankle in one frame by 5.7 mm; the pelvis and all
else the same. Forearms turn more than 15 degrees in a frame 21 192 times where they did 21 412, and change that turn by
more than 20 degrees from one frame to the next 240 times where they did 184, at most by 28.9 as before. Against its
first version, which held a hinge at the half angles the library keeps (dd06b2b): the wrists by 0.4 mm in the median and
51.2 at the most. That first version against the one before: 7399 frames, the wrists by 5.9 mm in the median; against
the largest share of the offset for the hinges (NB_REST_MODE=2 without the hold) nothing 0.05 mm elsewhere. Every joint
by such a share (NB_REST_MODE=1): ankles elsewhere by up to 325 mm, over 50 mm in 360 frames, thighs turn up to 40.2
degrees in a frame where they did 24.7, hands 76.3 where 62.1; not built.
See "Scharniere nach einem Sprung der Bank" in docs/Roadmap.md."""
import json
import os
import sys

import numpy as np

REPO = sys.argv[1]
sys.path.insert(0, os.path.join(REPO, 'tools', 'protomotions'))
import export_gait as eg  # noqa: E402

BONES = json.load(open(os.path.join(REPO, 'tools', 'mannequin', 'bones.json')))['bones']
PARENTS = [b['parent'] for b in BONES]
NAMES = [b['name'] for b in BONES]
GROUPS = {'trunk and head': (1, 2, 3, 4, 5, 6), 'upper arms': (7, 10), 'forearms': (8, 11), 'hands': (9, 12),
          'thighs': (13, 16), 'shins': (14, 17), 'feet': (15, 18)}


def qmul(a, b):
    ax, ay, az, aw = a[..., 0], a[..., 1], a[..., 2], a[..., 3]
    bx, by, bz, bw = b[..., 0], b[..., 1], b[..., 2], b[..., 3]
    return np.stack((aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz), axis=-1)


def conj(q):
    return q * np.array([-1.0, -1.0, -1.0, 1.0])


def angle(q):
    return 2.0 * np.degrees(np.arctan2(np.linalg.norm(q[..., :3], axis=-1), np.abs(q[..., 3])))


def load(path):
    raw, rate, _ = eg.read(path)
    raw = raw[::int(round(rate / 30.0))]
    places = raw[:, :, 0:3]
    world = raw[:, :, 3:7]
    world = world / np.linalg.norm(world, axis=-1, keepdims=True)
    local = np.stack([world[:, i] if p < 0 else qmul(conj(world[:, p]), world[:, i]) for i, p in enumerate(PARENTS)],
                     axis=1)
    return places, local


def steps(places, local):
    """Per frame and bone how far it turns against its parent, how much that differs from the frame before, and how
    far the hands go against the pelvis"""
    turn = angle(qmul(conj(local[:-1]), local[1:]))
    kink = np.abs(turn[1:] - turn[:-1])
    rel = places - places[:, :1]
    hands = np.linalg.norm(rel[1:, (9, 12)] - rel[:-1, (9, 12)], axis=-1)
    return turn, kink, hands


def main():
    a_dir, b_dir = sys.argv[2], sys.argv[3]
    names = sorted(n for n in os.listdir(a_dir) if n.endswith('.bin'))
    frames = differ = 0
    moved = {g: [] for g in GROUPS}
    stats = [{g: np.zeros(8) for g in GROUPS} for _ in range(2)]
    hands = [np.zeros(3) for _ in range(2)]
    root_moved = 0.0
    for name in names:
        pa, la = load(os.path.join(a_dir, name))
        pb, lb = load(os.path.join(b_dir, name))
        frames += len(pa)
        gap = np.linalg.norm(pa - pb, axis=-1)
        differ += int((gap.max(axis=1) > 1.0e-6).sum())
        root_moved = max(root_moved, float(gap[:, 0].max()))
        for g, ids in GROUPS.items():
            d = gap[:, ids].max(axis=1)
            moved[g].append(d[d > 1.0e-6])
        for k, (p, l) in enumerate(((pa, la), (pb, lb))):
            turn, kink, hand = steps(p, l)
            for g, ids in GROUPS.items():
                t, c = turn[:, ids], kink[:, ids]
                s = stats[k][g]
                s[0] += (t > 15).sum()
                s[1] += (t > 30).sum()
                s[2] += (t > 60).sum()
                s[3] = max(s[3], t.max())
                s[4] += (c > 10).sum()
                s[5] += (c > 20).sum()
                s[6] += (c > 40).sum()
                s[7] = max(s[7], c.max())
            hands[k] += np.array([(hand > 0.2).sum(), (hand > 0.3).sum(), 0])
            hands[k][2] = max(hands[k][2], hand.max())
    print('%d recordings, %d frames at 30 a second, %d with a bone elsewhere (%.2f %%); the pelvis elsewhere by %.1e m '
          'at most' % (len(names), frames, differ, 100.0 * differ / frames, root_moved))
    for g in GROUPS:
        d = np.concatenate(moved[g]) if moved[g] else np.zeros(0)
        if len(d):
            print('  %-14s elsewhere in %6d frames: by median %.1f mm, 95 %% %.1f, most %.1f; more than 20 mm in %d, '
                  '50 mm in %d' % (g, len(d), 1000 * np.median(d), 1000 * np.percentile(d, 95), 1000 * d.max(),
                                   int((d > 0.02).sum()), int((d > 0.05).sum())))
    for k, folder in enumerate((a_dir, b_dir)):
        print(folder)
        for g in GROUPS:
            s = stats[k][g]
            print('  %-14s turns in a frame over 15 degrees: %6d, 30: %5d, 60: %4d, most %5.1f; that turn other than '
                  'the frame before by over 10 degrees: %6d, 20: %5d, 40: %4d, most %5.1f' % (
                      g, s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7]))
        print('  hands against the pelvis over 0.2 m in a frame: %d, 0.3 m: %d, most %.3f m' % (
            hands[k][0], hands[k][1], hands[k][2]))


if __name__ == '__main__':
    main()
