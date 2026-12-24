"""getup_file.py repo getup.pt [other.pt ...]: what the motions of getting up of training9.sh hold, as packed for
ProtoMotions, before a network learns them, and other packed files beside them. Per file: how long the motions are, how
high the pelvis lies at their start and their end, how far the lowest point of the body lies under the floor or over it,
and how fast the bones turn and move from frame to frame, which shows a jump. For the motions of getting up also how the
figure lies at the start, on its back, its front or a side, and every motion that does not end standing, sinks deeper
than 5 cm or holds the fastest turn. Reads the files only; needs the torch of ProtoMotions; python -I."""
import os
import sys

import numpy as np
import torch

BLOCK = 100000


def turned(q, v):
    """Vectors v [bones, points, 3] turned by q [frames, bones, 4], x y z w"""
    u, w = q[:, :, None, :3], q[:, :, None, 3:]
    t = 2.0 * np.cross(u, v[None])
    return v[None] + w * t + np.cross(u, t)


def body_points(bones):
    """Per bone the points its lowest one is among, in the axes of the model, and how far the body reaches beyond them:
    the ends of a capsule and its radius, or the corners of a box and how far it is rounded"""
    points, reach = np.zeros((len(bones), 8, 3)), np.zeros(len(bones))
    for i, b in enumerate(bones):
        if b['shape'] == 1 or b['shape'] == 2:
            half = np.array(b['half'])
            reach[i] = min(b['radius'], 0.95 * half.min()) if b['shape'] == 2 else 0.0
            for k in range(8):
                sign = np.array([1 if k & 1 else -1, 1 if k & 2 else -1, 1 if k & 4 else -1])
                points[i, k] = np.array(b['center']) + sign * (half - reach[i])
        else:
            points[i, ::2], points[i, 1::2] = b['start'], b['end']
            reach[i] = b['radius']
    return points[:, :, [2, 0, 1]], reach


def main():
    sys.path.insert(0, os.path.join(sys.argv[1], 'tools', 'protomotions'))
    import export_motion as em
    bones = em.bones_of()
    points, reach = body_points(bones)
    for path in sys.argv[2:]:
        d = torch.load(path, weights_only=False, map_location='cpu', mmap=True)
        n = d['motion_num_frames'].numpy().astype(int)
        first = d['length_starts'].numpy().astype(int)
        names = [os.path.basename(str(f))[:-len('.motion')] for f in d['motion_files']]
        which = np.repeat(np.arange(len(n)), n)
        low, turn, move = [], np.zeros((len(which), 19)), np.zeros((len(which), 19))
        for i in range(0, len(which), BLOCK):
            p, q = d['gts'][i:i + BLOCK + 1].numpy().astype(float), d['grs'][i:i + BLOCK + 1].numpy().astype(float)
            z = p[:, :, None, 2] + turned(q, points)[..., 2]
            low.append((z.min(axis=2) - reach).min(axis=1)[:BLOCK])
            m = len(p) - 1
            dot = np.abs((q[1:] * q[:-1]).sum(axis=2)).clip(0.0, 1.0)
            turn[i:i + m] = np.degrees(2.0 * np.arccos(dot))
            move[i:i + m] = np.linalg.norm(p[1:] - p[:-1], axis=2)
        low = np.concatenate(low)
        last = first + n - 1
        turn[last], move[last] = 0.0, 0.0
        fps = 1.0 / float(d['motion_dt'][0])
        seconds = n / fps
        pelvis = d['gts'][:, 0, 2].numpy()
        print('%s: %d motions, %.1f min, %.1f to %.1f s, median %.1f' % (
            path, len(n), seconds.sum() / 60.0, seconds.min(), seconds.max(), np.median(seconds)))
        print('  pelvis at the start %.2f to %.2f m, at the end %.2f to %.2f m' % (
            pelvis[first].min(), pelvis[first].max(), pelvis[last].min(), pelvis[last].max()))
        print('  lowest point: over the floor by more than 5 cm in %.2f %% of the frames, under it by more than %s, '
              'deepest %.1f cm' % (100.0 * (low > 0.05).mean(), ', '.join(
                  '%d cm in %.2f %%' % (k, 100.0 * (low < -0.01 * k).mean()) for k in (1, 2, 5)), -100.0 * low.min()))
        fast, far = turn.max(axis=1), move.max(axis=1)
        shares = (50, 99, 99.9, 100)
        print('  fastest bone from frame to frame, median, 99 and 99.9 % of the frames, most: turns '
              + ', '.join('%.1f' % np.percentile(fast, x) for x in shares) + ' degrees, moves '
              + ', '.join('%.1f' % (100.0 * np.percentile(far, x)) for x in shares) + ' cm')
        if 'getup' not in path:
            continue
        q = d['grs'][first, 4].numpy().astype(float)
        face = turned(q[:, None], np.array([[[1.0, 0.0, 0.0]]]))[:, 0, 0, 2]
        print('  at the start %d lie on the back, %d on the front, %d on a side' % (
            (face > 0.5).sum(), (face < -0.5).sum(), (np.abs(face) <= 0.5).sum()))
        deep = np.array([low[a:b + 1].min() for a, b in zip(first, last)])
        most = np.array([fast[a:b + 1].max() for a, b in zip(first, last)])
        when = np.array([fast[a:b + 1].argmax() for a, b in zip(first, last)]) / fps
        ending = np.array([not name.endswith('p00') for name in names])
        print('  %d motions are later pieces of a longer one' % ending.sum())
        for label, sel in (('ends lower than 0.8 m', pelvis[last] < 0.8), ('sinks deeper than 5 cm', deep < -0.05)):
            print('  %s: %d %s' % (label, sel.sum(), ' '.join(names[i] for i in np.flatnonzero(sel)[:8])))
        print('  the fastest turn comes at %.2f s in the median, in %d motions in the first half second' % (
            np.median(when), (when < 0.5).sum()))
        for i in np.argsort(-most)[:8]:
            k = first[i] + int(round(when[i] * fps))
            bone = bones[int(turn[k].argmax())]['name']
            print('    %-34s %.1f degrees at %.2f s, %s' % (names[i], most[i], when[i], bone))


if __name__ == '__main__':
    main()
