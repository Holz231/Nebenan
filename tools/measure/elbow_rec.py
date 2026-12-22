"""elbow_rec.py repo dir100 DIR_NOW DIR_NEW Style_KIND L|R: one arm of one motion of a bank of two folders against the
recording, as it stands before the elbows and the arms turn: in how many frames the recording bends that elbow past its
limit, and how far the elbow, the wrist and the end of the hand of both banks lie from the recording where the two
differ, with the runs that differ most. Needs numpy; python -I.

22 December 2026, the banks of acb3477 against those with bent elbows turned back too: OnPhoneLeft_BW bends the left
elbow past 145 degrees in 2322 of its 3615 frames, the hand at the ear, and in none of its bank, because
nbHumanoidArmsOut opened it on the way out of the head. The elbow now lies 25 instead of 36 mm from the recording in the
median, the wrist 63 instead of 61, 95 % within 75 instead of 82. Swat_FW, right: the wrist 19 instead of 11 mm, 95 %
within 33 instead of 29. See "Zu weit gebeugte Ellbogen" in docs/Roadmap.md."""
import csv
import json
import os
import sys
import numpy as np
repo, src, A, B, name, side = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5], sys.argv[6]
sys.argv = ['elbow_bent.py', repo, '1', A, B]  # as bank_diff and elbow_bent read them on import
for d in ('protomotions', 'mannequin', 'measure'):
    sys.path.insert(0, os.path.join(repo, 'tools', d))
import bank_diff as bd  # noqa: E402
import elbow_bent  # noqa: E402
import export_bank as eb  # noqa: E402
import export_motion as em  # noqa: E402
import make_clip as mc  # noqa: E402

style, kind = name.rsplit('_', 1)
bones = json.load(open(os.path.join(repo, 'tools', 'mannequin', 'bones.json')))['bones']
row = [r for r in csv.DictReader(open(eb.find(src, 'Frame_Cuts.csv'), encoding='utf-8', errors='replace'))
       if r['STYLE_NAME'].strip() == style][0]
start, stop = int(row[kind + '_START']), int(row[kind + '_STOP'])
scene = mc.Window(mc.BvhScene(eb.find(src, name + '.bvh')), start / eb.SOURCE_FPS, stop / eb.SOURCE_FPS)
frames = mc.retarget(scene, bones)[0]
em.legs_untwist(frames)
em.legs_out(frames, em.stands(frames, bones))
rec = np.array([[list(r) for r in f['rotations']] for f in frames])
banks = []
for d in (A, B):
    motions, data = bd.read_bank(os.path.join(d, style + '.nbbank'))
    at = 0
    for m, n in motions:
        if m == name:
            banks.append(data[at:at + n])
        at += n
assert len(banks[0]) == len(rec), (len(banks[0]), len(rec))
u, f, h = (7, 8, 9) if side == 'L' else (10, 11, 12)
r = elbow_bent.bend(rec[:, f])
was, now = (elbow_bent.bend(b[:, bd.col(f)]) for b in banks)
past = r > 144.98
print('%s %s: recording bends past the limit in %d of %d frames, most %.1f; in the bank before %d, after %d' % (
    name, side, past.sum(), len(r), r.max(), (was > 144.98).sum(), (now > 144.98).sum()))
other = np.abs(banks[0][:, 7:] - banks[1][:, 7:]).max(axis=1) > 0
out = []
for k in np.flatnonzero(other):
    e = []
    for rot in [list(rec[k][1:])] + [[b[k, bd.col(i)] for i in range(1, 19)] for b in banks]:
        p, q = mc.pose(bones, [bd.IDENTITY] + rot, banks[0][k, :3], banks[0][k, 3:7])
        p, q = [np.asarray(x) for x in p], q
        e.append((p[f], p[h], p[h] + mc.qrot(q[h], np.array(bones[h]['end']))))
    out.append([k, r[k], was[k], now[k]] + [1e3 * np.linalg.norm(e[v][j] - e[0][j]) for j in range(3) for v in (1, 2)])
out = np.array(out)
if len(out):
    print('  %d frames differ, %d of them past in the recording' % (len(out), past[out[:, 0].astype(int)].sum()))
    for j, part in enumerate(('elbow', 'wrist', 'hand end')):
        a, b = out[:, 4 + 2 * j], out[:, 5 + 2 * j]
        print('  %-8s from the recording: before median %.1f, 95 %% %.1f, most %.1f mm; after %.1f, %.1f, %.1f; nearer '
              'in %d, farther in %d' % (part, np.median(a), np.percentile(a, 95), a.max(), np.median(b),
                                        np.percentile(b, 95), b.max(), (b < a - 0.5).sum(), (b > a + 0.5).sum()))
    runs = np.split(out, np.flatnonzero(np.diff(out[:, 0]) > 1) + 1)
    for g in sorted(runs, key=lambda g: -np.abs(g[:, 7] - g[:, 6]).max())[:5]:
        i = np.abs(g[:, 7] - g[:, 6]).argmax()
        print('    frames %d to %d: at %d recording bends %.1f, before %.1f, after %.1f; elbow %.0f to %.0f, wrist '
              '%.0f to %.0f mm from the recording' % (g[0, 0], g[-1, 0], *g[i, :6], *g[i, 6:8]))
