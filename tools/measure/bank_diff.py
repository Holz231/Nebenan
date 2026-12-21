"""bank_diff.py repo jobs DIR_NOW DIR_NEW [NAME...]: the banks of two folders against each other, frame by frame: how
many frames differ, in which bones and by how much, how far the elbows, the wrists and the ends of the hands move, how
far a hand turns in the world, how the root moves, and the steps of the arm bones from frame to frame. Needs numpy;
python3 -I. 21 December 2026, the banks of 8d against those of elbow_copy.py with NB_ELBOWS=aim, see "Überstreckte
Ellbogen" in docs/Roadmap.md."""
import json
import os
import struct
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

repo, jobs, dir_now, dir_new = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
sys.path.insert(0, os.path.join(repo, 'tools', 'mannequin'))
import make_clip as mc  # noqa: E402

NAMES = ['pelvis', 'belly', 'ribs', 'lower chest', 'chest', 'neck', 'head', 'upper arm L', 'forearm L', 'hand L',
         'upper arm R', 'forearm R', 'hand R', 'thigh L', 'shin L', 'foot L', 'thigh R', 'shin R', 'foot R']
IDENTITY = np.array([0.0, 0.0, 0.0, 1.0])


def read_bank(path):
    b = open(path, 'rb').read()
    version, bones, count, zero = struct.unpack('<4i', b[8:24])
    off = 28
    motions = []
    for _ in range(count):
        motions.append((b[off + 4:off + 36].rstrip(b'\0').decode(), struct.unpack('<i', b[off:off + 4])[0]))
        off += 36
    return motions, np.frombuffer(b[off:], dtype='<f4').reshape(-1, 7 + 4 * (bones - 1) + 2).astype(float)


def col(i):
    return slice(7 + 4 * (i - 1), 7 + 4 * i)


def turn_between(a, b):
    return np.degrees(2.0 * np.arccos(np.abs(np.sum(a * b, axis=-1)).clip(0.0, 1.0)))


def work(name):
    bones = json.load(open(os.path.join(repo, 'tools', 'mannequin', 'bones.json')))['bones']
    motions, a = read_bank(os.path.join(dir_now, name))
    motions_b, b = read_bank(os.path.join(dir_new, name))
    assert motions == motions_b, name
    differ = np.abs(a - b).max(axis=1) > 0.0
    per_bone = {i: np.where(np.abs(a[:, col(i)] - b[:, col(i)]).max(axis=1) > 0.0,
                            turn_between(a[:, col(i)], b[:, col(i)]), 0.0) for i in range(1, 19)}
    root = np.linalg.norm(a[:, 0:3] - b[:, 0:3], axis=1)
    root_turn = np.where(np.abs(a[:, 3:7] - b[:, 3:7]).max(axis=1) > 0.0, turn_between(a[:, 3:7], b[:, 3:7]), 0.0)
    stands = int((a[:, -2:] != b[:, -2:]).sum())
    rows = []
    arms = np.zeros(len(a), dtype=bool)
    for i in (7, 8, 9, 10, 11, 12):
        arms |= np.abs(a[:, col(i)] - b[:, col(i)]).max(axis=1) > 0.0
    for k in np.nonzero(arms)[0]:
        ps = []
        for d in (a, b):
            rot = [IDENTITY] + [d[k, col(i)] for i in range(1, 19)]
            ps.append(mc.pose(bones, rot, d[k, 0:3], d[k, 3:7]))
        for upper, fore, hand in ((7, 8, 9), (10, 11, 12)):
            if not any(np.abs(a[k, col(i)] - b[k, col(i)]).max() > 0.0 for i in (upper, fore, hand)):
                continue
            end = np.array(bones[hand]['end'])
            e = [p[hand] + mc.qrot(q[hand], end) for p, q in ps]
            rows.append([hand, k, np.linalg.norm(ps[1][0][hand] - ps[0][0][hand]), np.linalg.norm(e[1] - e[0]),
                         float(turn_between(ps[0][1][hand], ps[1][1][hand])), per_bone[upper][k], per_bone[fore][k],
                         per_bone[hand][k], np.linalg.norm(ps[1][0][fore] - ps[0][0][fore])])
    inside = np.ones(len(a) - 1, dtype=bool)
    at = 0
    for _, n in motions:
        at += n
        if at - 1 < len(inside):
            inside[at - 1] = False
    steps = {}
    for kind, d in (('now', a), ('new', b)):
        for bone in (7, 8, 9, 10, 11, 12):
            steps[(kind, bone)] = turn_between(d[:-1, col(bone)], d[1:, col(bone)])[inside]
    per_motion = []
    at = 0
    for motion, n in motions:
        per_motion.append((motion, n, int(differ[at:at + n].sum())))
        at += n
    return dict(name=name, frames=len(a), differ=int(differ.sum()), per_bone=per_bone, root=root, root_turn=root_turn,
                stands=stands, rows=np.array(rows, dtype=float).reshape(-1, 9), steps=steps, per_motion=per_motion)


def pc(v, q):
    return float(np.percentile(v, q)) if len(v) else float('nan')


def main():
    names = sys.argv[5:] or sorted(n for n in os.listdir(dir_new) if n.endswith('.nbbank'))
    names = [n if n.endswith('.nbbank') else n + '.nbbank' for n in names]
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        rs = list(pool.map(work, names))
    frames = sum(r['frames'] for r in rs)
    differ = sum(r['differ'] for r in rs)
    print('%d banks, %d frames, %d differ (%.2f %%); banks with a frame that differs: %d' % (
        len(rs), frames, differ, 100.0 * differ / frames, sum(1 for r in rs if r['differ'])))
    print('by bank: ' + ', '.join('%s %.2f %%' % (r['name'][:-7], 100.0 * r['differ'] / r['frames'])
                                  for r in sorted(rs, key=lambda r: -r['differ'] / r['frames'])[:16] if r['differ']))
    for i in range(1, 19):
        v = np.concatenate([r['per_bone'][i] for r in rs])
        if (v > 0).any():
            print('%-12s differs in %6d frames (%.2f %%): by median %.2f, 95 %% %.1f, most %.1f degrees; by more than '
                  '5 in %d, more than 10 in %d' % (NAMES[i], (v > 0).sum(), 100.0 * (v > 0).mean(), np.median(v[v > 0]),
                      pc(v[v > 0], 95), v.max(), (v > 5).sum(), (v > 10).sum()))
    root = np.concatenate([r['root'] for r in rs])
    turn = np.concatenate([r['root_turn'] for r in rs])
    print('root: moves in %d frames, by most %.1f mm, more than 1 mm in %d, more than 10 mm in %d; turns in %d; stand '
          'flags other: %d' % ((root > 0).sum(), 1e3 * root.max(), (root > 1e-3).sum(), (root > 1e-2).sum(),
                               (turn > 0).sum(), sum(r['stands'] for r in rs)))
    rows = np.concatenate([r['rows'] for r in rs])
    if len(rows):
        print('arms that differ: %d; the elbow moves by median %.1f, 95 %% %.1f, most %.1f mm; the wrist by median '
              '%.1f, 95 %% %.1f, most %.1f mm, more than 20 mm in %d; the end of the hand by median %.1f, 95 %% %.1f, '
              'most %.1f mm, more than 50 mm in %d; the hand turns in the world by median %.1f, 95 %% %.1f, most %.1f '
              'degrees' % (len(rows), 1e3 * np.median(rows[:, 8]), 1e3 * pc(rows[:, 8], 95), 1e3 * rows[:, 8].max(),
                  1e3 * np.median(rows[:, 2]), 1e3 * pc(rows[:, 2], 95), 1e3 * rows[:, 2].max(), (rows[:,
                  2] > 0.02).sum(), 1e3 * np.median(rows[:, 3]), 1e3 * pc(rows[:, 3], 95), 1e3 * rows[:, 3].max(),
                  (rows[:, 3] > 0.05).sum(), np.median(rows[:, 4]), pc(rows[:, 4], 95), rows[:, 4].max()))
        far = rows[rows[:, 2] > 0.02]
        if len(far):
            where = {}
            for r in rs:
                for row in r['rows']:
                    if row[2] > 0.02:
                        at, k = 0, int(row[1])
                        for motion, n, _ in r['per_motion']:
                            if k < at + n:
                                where.setdefault(motion, []).append((k - at, row[2]))
                                break
                            at += n
            print('   wrists moved by more than 20 mm: ' + '; '.join(
                '%s %d frames (%d to %d, most %.0f mm)' % (m, len(v), min(x[0] for x in v), max(x[0] for x in v),
                                                         1e3 * max(x[1] for x in v))
                for m, v in sorted(where.items(), key=lambda t: -len(t[1]))[:10]))
    for bone in (7, 10, 8, 11, 9, 12):
        line = []
        for kind in ('now', 'new'):
            s = np.concatenate([r['steps'][(kind, bone)] for r in rs])
            line.append('%s most %.1f, over 10: %d, over 20: %d, over 30: %d' % (kind, s.max(), (s > 10).sum(),
                                                                               (s > 20).sum(), (s > 30).sum()))
        print('steps of %-12s degrees a frame: %s' % (NAMES[bone] + ',', '; '.join(line)))
    if len(rs) <= 2:
        for r in rs:
            print('motions of %s that differ: %s' % (r['name'], ', '.join('%s %d of %d' % (m, d, n)
                                                                         for m, n, d in r['per_motion'] if d)))


if __name__ == '__main__':
    main()
