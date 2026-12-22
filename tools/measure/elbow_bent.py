"""elbow_bent.py repo jobs DIR_NOW DIR_NEW [NAME...]: the banks before and after nbHumanoidElbowsWithin turned back the
elbows bent past their limit too, frame by frame: how many elbows lay past a limit before and after, how long the runs
are and in which banks, how far the wrist of an arm that turned back comes out, how far it leaves its line from the
shoulder and how near it comes to the head, and the arms that differ though their elbow lay within in the bank before,
how many frames from one that did not. Needs numpy; python -I.

22 December 2026, the 36 banks of acb3477 against those after it: an elbow bent past 145 degrees in 2046 arms and frames
of 704 335 frames before, 2044 of them right and 2037 in Swat, by up to 5.8 degrees, in none after. Of those arms the
wrist moves by 10.5 mm in the median and 37 at most. Five banks change (Swat, OnPhoneLeft, March, Punch, Drunk). 5331
arms more differ whose elbow lay within before, because nbHumanoidArmsOut, which comes after and opened many of them,
now starts from another pose, see elbow_rec.py: in OnPhoneLeft by up to 82 mm. See "Zu weit gebeugte Ellbogen" in
docs/Roadmap.md."""
import json
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

repo, jobs, dir_now, dir_new = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
sys.path.insert(0, os.path.join(repo, 'tools', 'mannequin'))
sys.path.insert(0, os.path.join(repo, 'tools', 'measure'))
import make_clip as mc  # noqa: E402
from bank_diff import IDENTITY, col, read_bank  # noqa: E402

LOW, HIGH = -4.985, 144.96
ARMS = ((7, 8, 9), (10, 11, 12))


def bend(q):
    """The angle of the elbow of every frame, bent above zero, from the rotation of the forearm against its rest pose,
    which turns about its hinge alone: the axis is that of the frames bent over 40 degrees, no elbow stretches as far;
    of a bank without such frames that of its farthest"""
    q = np.where(q[:, 3:] < 0.0, -q, q)
    far = q[q[:, 3] <= max(np.cos(np.radians(20.0)), q[:, 3].min()), :3]
    axis = (far / np.linalg.norm(far, axis=1)[:, None]).mean(axis=0)
    assert np.linalg.norm(axis) > 0.9999, axis
    return 2.0 * np.degrees(np.arctan2(q[:, :3] @ (axis / np.linalg.norm(axis)), q[:, 3]))


def work(name):
    bones = json.load(open(os.path.join(repo, 'tools', 'mannequin', 'bones.json')))['bones']
    motions, a = read_bank(os.path.join(dir_now, name))
    _, b = read_bank(os.path.join(dir_new, name))
    out = dict(name=name, frames=len(a), before=[], after=[], rows=[], other=[], runs=[])
    for upper, fore, hand in ARMS:
        was, now = bend(a[:, col(fore)]), bend(b[:, col(fore)])
        out['before'].append(was)
        out['after'].append(now)
        past = was > HIGH + 0.02
        edge = np.flatnonzero(np.diff(np.concatenate(([0], past.astype(int), [0]))))
        out['runs'] += (edge[1::2] - edge[::2]).tolist()
        differ = np.abs(a[:, upper * 4 + 3:hand * 4 + 7] - b[:, upper * 4 + 3:hand * 4 + 7]).max(axis=1) > 0.0
        at = np.flatnonzero(past)
        for k in np.flatnonzero(differ):
            ps = []
            for d in (a, b):
                rot = [IDENTITY] + [d[k, col(i)] for i in range(1, 19)]
                ps.append(mc.pose(bones, rot, d[k, 0:3], d[k, 3:7])[0])
            w = [np.asarray(p[hand]) - np.asarray(p[upper]) for p in ps]
            head = [np.linalg.norm(np.asarray(p[hand]) - np.asarray(p[6])) for p in ps]
            c = np.dot(w[0], w[1]) / (np.linalg.norm(w[0]) * np.linalg.norm(w[1]))
            away = 0 if past[k] else (int(np.abs(at - k).min()) if len(at) else -1)
            out['rows'].append([was[k], now[k], np.linalg.norm(w[1]) - np.linalg.norm(w[0]),
                                np.degrees(np.arccos(min(1.0, c))), head[0], head[1], away,
                                np.linalg.norm(w[1] - w[0])])
    return out


def main():
    names = [n + '.nbbank' for n in sys.argv[5:]] or sorted(n for n in os.listdir(dir_new) if n.endswith('.nbbank'))
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        rs = list(pool.map(work, names))
    for kind in ('before', 'after'):
        v = [np.concatenate([r[kind][s] for r in rs]) for s in (0, 1)]
        for side, x in zip(('left', 'right'), v):
            print('%-6s %-5s elbow: most %.2f, least %.2f; bent past its limit in %d of %d frames (%.3f %%), over 1 '
                  'degree %d, 3: %d, 5: %d; stretched past it in %d' % (
                      kind, side, x.max(), x.min(), (x > HIGH + 0.02).sum(), len(x), 100.0 * (x > HIGH + 0.02).mean(),
                      (x > HIGH + 1).sum(), (x > HIGH + 3).sum(), (x > HIGH + 5).sum(), (x < LOW - 0.02).sum()))
    runs = np.array(sum((r['runs'] for r in rs), []))
    if len(runs):
        print('runs bent past the limit: %d, median %d frames, most %d' % (len(runs), np.median(runs), runs.max()))
    print('by bank: ' + ', '.join('%s %d' % (r['name'][:-7], len(r['rows'])) for r in
                                  sorted(rs, key=lambda r: -len(r['rows'])) if r['rows']))
    rows = np.array(sum((r['rows'] for r in rs), []))
    if not len(rows):
        print('no arm differs')
        return
    for text, sel in (('elbow was past', rows[rows[:, 6] == 0]), ('elbow was within', rows[rows[:, 6] != 0])):
        if len(sel):
            print('arms that differ, their %s: %d; the wrist farther from the shoulder by median %.1f, most %.1f mm; '
                  'off its line by median %.2f, 95 %% %.2f, most %.1f degrees; moves by median %.1f, 95 %% %.1f, most '
                  '%.1f mm; from the head nearest %.0f mm before and %.0f after; frames from one past: most %d, none '
                  'in the bank %d' % (
                      text, len(sel), 1e3 * np.median(sel[:, 2]), 1e3 * sel[:, 2].max(), np.median(sel[:, 3]),
                      np.percentile(sel[:, 3], 95), sel[:, 3].max(), 1e3 * np.median(sel[:, 7]),
                      1e3 * np.percentile(sel[:, 7], 95), 1e3 * sel[:, 7].max(), 1e3 * sel[:, 4].min(),
                      1e3 * sel[:, 5].min(), sel[:, 6].max(), (sel[:, 6] < 0).sum()))


if __name__ == '__main__':
    main()
