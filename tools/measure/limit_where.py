"""limit_where.py dir: which joints lie past their limits in the banks limit_rows.c wrote rows of, <Style>.rows and
<Style>.names in dir: per joint the frames past by more than 0, 2, 5, 10 and 20 degrees, and every style and joint with
60 frames or more past by more than 5 degrees, with the limit, the runs of frames and the motions that carry them. Needs
numpy; python -I.

22 December 2026, the 36 banks of eebf568, 704 335 frames: some joint more than 5 degrees past in 2.02 %. See "Übrige
Gelenke über den Grenzen" in docs/Roadmap.md."""
import glob
import os
import sys

import numpy as np

NAMES = ['pelvis', 'belly', 'ribs', 'lower chest', 'chest', 'neck', 'head', 'upper arm L', 'forearm L', 'hand L',
         'upper arm R', 'forearm R', 'hand R', 'thigh L', 'shin L', 'foot L', 'thigh R', 'shin R', 'foot R']
LIMITS = ['none', '+x', '-x', '+y', '-y', '+angle', '-angle', 'axis', 'cone']
# columns of a row
MOTION, FRAME, BONE, LIMIT, FAR = range(5)


def runs(rows):
    """The runs of frames of the rows of one joint, gaps up to three frames closed: how many, and the longest"""
    count, longest = 0, 0
    for m in np.unique(rows[:, MOTION]):
        f = np.sort(rows[rows[:, MOTION] == m, FRAME])
        ends = np.concatenate([[-1], np.flatnonzero(np.diff(f) > 3), [len(f) - 1]])
        count += len(ends) - 1
        longest = max(longest, int(max(f[ends[1:]] - f[ends[:-1] + 1] + 1)))
    return count, longest


def main():
    styles = []
    for path in sorted(glob.glob(os.path.join(sys.argv[1], '*.rows'))):
        motions = [line.split() for line in open(path[:-5] + '.names')]
        rows = np.fromfile(path, dtype=np.float32).reshape(-1, 8)
        styles.append((os.path.basename(path)[:-5], motions, rows))
    total = sum(int(n) for _, motions, _ in styles for _, n in motions)
    every = np.concatenate([rows for _, _, rows in styles])
    style = np.concatenate([np.full(len(rows), i) for i, (_, _, rows) in enumerate(styles)]).astype(np.int64)
    frame = style * 10 ** 9 + every[:, MOTION].astype(np.int64) * 10 ** 6 + every[:, FRAME].astype(np.int64)
    print('%d frames of %d styles, those past by more than 0, 2, 5, 10, 20 degrees, the most' % (
        total, len(styles)))
    for b in range(1, 19):
        far = every[every[:, BONE] == b, FAR]
        if len(far):
            counts = ' '.join('%7d' % (far > t).sum() for t in (0, 2, 5, 10, 20))
            print('%-12s %s %6.1f' % (NAMES[b], counts, far.max()))
    for t in (0, 2, 5, 10, 20):
        n = len(np.unique(frame[every[:, FAR] > t]))
        print('any joint past by more than %2d: %d frames, %.2f %%' % (t, n, 100.0 * n / total))
    lines = []
    for name, motions, rows in styles:
        frames = sum(int(n) for _, n in motions)
        for b in range(1, 19):
            r = rows[(rows[:, BONE] == b) & (rows[:, FAR] > 5.0)]
            if len(r) < 60:
                continue
            limits = {LIMITS[int(v)]: int((r[:, LIMIT] == v).sum()) for v in np.unique(r[:, LIMIT])}
            carry = sorted(((int((r[:, MOTION] == m).sum()), motions[int(m)][0]) for m in np.unique(r[:, MOTION])),
                           reverse=True)[:4]
            lines.append((len(r), '%5.1f %% %-15s %-11s median %5.1f most %5.1f  %s  runs %d longest %d  %s' % (
                100.0 * len(r) / frames, name, NAMES[b], np.median(r[:, FAR]), r[:, FAR].max(), limits, *runs(r),
                ' '.join('%s:%d' % (m, n) for n, m in carry))))
    for n, line in sorted(lines, reverse=True):
        print('%6d %s' % (n, line))


if __name__ == '__main__':
    main()
