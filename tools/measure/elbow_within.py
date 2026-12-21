"""elbow_within.py repo out_dir jobs BANK...: a measuring copy, nothing of the repo changes. Of every bank the elbows
stretched past their limit, 5 degrees past straight, turned back to it, two ways, each written as a bank of its own:
  out_dir/clamp: the elbow alone turns, forearm and hand go with it;
  out_dir/aim:   and the upper arm turns about the shoulder by the shortest way that puts the wrist back on the line
                 from the shoulder to where it was, no farther past the limits of the shoulder than it lay, as the
                 library measures them (nbCheckPoseJoint through nbsim_joints_past).
The local rotation of the hand stays both times. Prints per set of banks how many arms and frames change, by how much
the elbow turns, how far the wrist and the end of the hand move, how far the hand turns in the world, how the lowest
point of the body moves, and the steps of the arm bones from frame to frame; the banks of one folder count together,
and of a bank alone in its folder every third arm turned back by more than 5 degrees is listed. Works on the banks as
they are, after the arms were turned out of the body; elbow_copy.py puts the same step into a copy of the conversion,
before that. Needs numpy and the simulator library in build-sim; python3 -I.

21 December 2026, the 36 styles of 8d: 33 339 arms in 31 012 frames (4.40 %) have the elbow past its limit, by 1.9
degrees in the median and 23.5 at most. clamp moves the wrist by 9.1 mm in the median and 111.9 at most, the end of the
hand by up to 175.5; aim by 0.5 and 17.1 mm, the end of the hand by up to 43.8, the upper arm turns by 0.9 degrees in
the median and 11.2 at most, never held back by the shoulder. The bank to get up of CMU: 118 arms, clamp moves the
wrist by up to 63.4 mm and puts the lowest point of the body up to 60.6 mm lower, aim by 6.7 and 18.4 mm. See
"Überstreckte Ellbogen" in docs/Roadmap.md."""
import json
import os
import struct
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

repo, out_dir, jobs = sys.argv[1], sys.argv[2], int(sys.argv[3])
sys.path.insert(0, os.path.join(repo, 'tools', 'mannequin'))
sys.path.insert(0, os.path.join(repo, 'tools', 'protomotions'))
import make_clip as mc  # noqa: E402
import export_motion as em  # noqa: E402

LIMIT = float(np.radians(-5.0))
ARMS = ((8, 7, 9), (11, 10, 12))
IDENTITY = np.array([0.0, 0.0, 0.0, 1.0])


def rx(angle):
    return np.array([np.sin(0.5 * angle), 0.0, 0.0, np.cos(0.5 * angle)])


def read_bank(path):
    b = open(path, 'rb').read()
    assert b[:8] == b'NBBANK01'
    version, bones, count, zero = struct.unpack('<4i', b[8:24])
    off = 28
    motions = []
    for _ in range(count):
        motions.append((b[off + 4:off + 36].rstrip(b'\0').decode(), struct.unpack('<i', b[off:off + 4])[0]))
        off += 36
    data = np.frombuffer(b[off:], dtype='<f4').reshape(-1, 7 + 4 * (bones - 1) + 2).copy()
    assert sum(n for _, n in motions) == len(data) and bones == 19
    return b[:off], motions, data


def col(i):
    return slice(7 + 4 * (i - 1), 7 + 4 * i)


def angle_of(q):
    return 2.0 * np.arctan2(np.linalg.norm(q[:3]), abs(q[3]))


def work(path):
    bones = json.load(open(os.path.join(repo, 'tools', 'mannequin', 'bones.json')))['bones']
    head, motions, data = read_bank(path)
    name = os.path.basename(path)
    # which way an elbow bends, per side, asked of the library
    sign = {}
    for bone, _, _ in ARMS:
        pose = [IDENTITY] * 19
        pose[bone] = rx(0.5)
        sign[bone] = 1.0 if em.joints_past(pose)[bone].max() <= 0.0 else -1.0
        pose[bone] = rx(sign[bone] * LIMIT)
        at = float(em.joints_past(pose)[bone].max())
        pose[bone] = rx(sign[bone] * (LIMIT - 0.02))
        past = float(em.joints_past(pose)[bone].max())
        assert abs(at) < 2e-3 and 0.015 < past < 0.025, (bone, at, past)
    out = {'clamp': data.copy(), 'aim': data.copy()}
    rows = []
    impure = 0.0
    for bone, upper, hand in ARMS:
        r = data[:, col(bone)].astype(float)
        impure = max(impure, float(np.abs(r[:, 1:3]).max()))
        theta = 2.0 * np.arctan2(r[:, 0], r[:, 3])
        flex = sign[bone] * ((theta + np.pi) % (2.0 * np.pi) - np.pi)
        for k in np.nonzero(flex < LIMIT - 1e-5)[0]:
            rot = [IDENTITY] + [data[k, col(i)].astype(float) for i in range(1, 19)]
            root_p, root_q = data[k, 0:3].astype(float), data[k, 3:7].astype(float)
            p0, q0 = mc.pose(bones, rot, root_p, root_q)
            clamp = list(rot)
            clamp[bone] = mc.unit(mc.qmul(rot[bone], rx(sign[bone] * (LIMIT - flex[k]))))
            p1, q1 = mc.pose(bones, clamp, root_p, root_q)
            shoulder = p0[upper]
            a = mc.arc(p1[hand] - shoulder, p0[hand] - shoulder)
            half = np.arctan2(np.linalg.norm(a[:3]), a[3])
            axis = a[:3] / max(np.linalg.norm(a[:3]), 1e-12)
            parent = mc.qmul(q0[upper], mc.qconj(rot[upper]))

            def turned(share):
                about = np.append(axis * np.sin(share * half), np.cos(share * half))
                return mc.unit(mc.qmul(mc.qconj(parent), mc.qmul(about, q0[upper])))

            def past(rotation):
                pose = list(clamp)
                pose[upper] = rotation
                return float(em.joints_past(pose)[upper].max())
            before = past(rot[upper])
            most = max(0.0, before) + 1e-5
            share = 1.0
            if past(turned(1.0)) > most:
                low, high = 0.0, 1.0
                for _ in range(24):
                    share = 0.5 * (low + high)
                    low, high = (share, high) if past(turned(share)) <= most else (low, share)
                share = low
            aim = list(clamp)
            aim[upper] = turned(share)
            p2, q2 = mc.pose(bones, aim, root_p, root_q)
            end = np.array(bones[hand]['end'])
            ends = [p[hand] + mc.qrot(q[hand], end) for p, q in ((p0, q0), (p1, q1), (p2, q2))]
            lows = [mc.lowest_body(bones, p, q) for p, q in ((p0, q0), (p1, q1), (p2, q2))]
            rows.append([bone, k, np.degrees(LIMIT - flex[k]), np.linalg.norm(p1[hand] - p0[hand]),
                            np.linalg.norm(ends[1] - ends[0]), np.degrees(angle_of(mc.qmul(mc.qconj(q0[hand]),
                            q1[hand]))), np.linalg.norm(p2[hand] - p0[hand]), np.linalg.norm(ends[2] - ends[0]),
                            np.degrees(angle_of(mc.qmul(mc.qconj(q0[hand]), q2[hand]))), np.degrees(2.0 * share * half),
                            share, np.degrees(before), np.degrees(past(aim[upper])), lows[1] - lows[0],
                            lows[2] - lows[0], lows[0] - root_p[1] + root_p[1],
                            float(np.degrees(em.joints_past(clamp)[bone].max())),
                            float(np.degrees(em.joints_past(aim)[hand].max())),
                            float(np.degrees(em.joints_past(rot)[hand].max()))])
            out['clamp'][k, col(bone)] = clamp[bone]
            out['aim'][k, col(bone)] = aim[bone]
            out['aim'][k, col(upper)] = aim[upper]
    for kind, d in out.items():
        os.makedirs(os.path.join(out_dir, kind), exist_ok=True)
        with open(os.path.join(out_dir, kind, name), 'wb') as f:
            f.write(head + d.astype('<f4').tobytes())
    # steps of the upper arms and of the elbows from frame to frame, within a motion
    steps = {}
    inside = np.ones(len(data) - 1, dtype=bool)
    at = 0
    for _, n in motions:
        at += n
        if at - 1 < len(inside):
            inside[at - 1] = False
    for kind, d in (('now', data), ('clamp', out['clamp']), ('aim', out['aim'])):
        for bone in (7, 10, 8, 11):
            q = d[:, col(bone)].astype(float)
            dot = np.abs(np.sum(q[:-1] * q[1:], axis=1)).clip(0.0, 1.0)
            steps[(kind, bone)] = np.degrees(2.0 * np.arccos(dot))[inside]
    return name, np.array(rows, dtype=float).reshape(-1, 19), steps, len(data), impure


def pc(v, q):
    return float(np.percentile(v, q)) if len(v) else float('nan')


def main():
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        results = list(pool.map(work, sys.argv[4:]))
    # the banks of one folder are one set
    folders = [os.path.dirname(os.path.abspath(p)) for p in sys.argv[4:]]
    sets = {}
    for path, folder, res in zip(sys.argv[4:], folders, results):
        sets.setdefault(folder if folders.count(folder) > 1 else os.path.basename(path), []).append(res)
    for label, rs in sets.items():
        rows = np.concatenate([r[1] for r in rs])
        frames = sum(r[3] for r in rs)
        print('\n===== %s: %d banks, %d frames; forearm rotations off their hinge by at most %.1e (quaternion parts)' %
              (label, len(rs), frames, max(r[4] for r in rs)))
        if not len(rows):
            print('no elbow past its limit')
            continue
        both = len({(r[0], int(row[1])) for r in rs for row in r[1]})
        print('arms with the elbow past its limit: %d, left %d, right %d; frames with one: %d (%.2f %%)' % (
            len(rows), (rows[:, 0] == 8).sum(), (rows[:, 0] == 11).sum(), both, 100.0 * both / frames))
        t = rows[:, 2]
        print('the elbow turns back by: median %.1f, 95 %% %.1f, most %.1f degrees; by more than 5 in %d arms, more '
              'than 10 in %d' % (np.median(t), pc(t, 95), t.max(), (t > 5).sum(), (t > 10).sum()))
        for kind, w, e, h in (('clamp', 3, 4, 5), ('aim', 6, 7, 8)):
            print('%s: the wrist moves by median %.1f, 95 %% %.1f, most %.1f mm; the end of the hand by median %.1f, '
                  '95 %% %.1f, most %.1f mm; the hand turns in the world by median %.1f, 95 %% %.1f, most %.1f degrees'
                  % (kind, 1e3 * np.median(rows[:, w]), 1e3 * pc(rows[:, w], 95), 1e3 * rows[:, w].max(),
                      1e3 * np.median(rows[:, e]), 1e3 * pc(rows[:, e], 95), 1e3 * rows[:, e].max(), np.median(rows[:,
                      h]), pc(rows[:, h], 95), rows[:, h].max()))
            big = t > 5
            if big.any():
                print('   where the elbow lay more than 5 past: wrist median %.1f, most %.1f mm; end of the hand '
                      'median %.1f, most %.1f mm' % (1e3 * np.median(rows[big, w]), 1e3 * rows[big, w].max(),
                          1e3 * np.median(rows[big, e]), 1e3 * rows[big, e].max()))
        print('aim: the upper arm turns by median %.1f, 95 %% %.1f, most %.1f degrees; held back by the limits of the '
              'shoulder in %d arms (share median %.2f); upper arm past its limits before in %d arms (more than 5 '
              'degrees in %d), after in %d (%d), farther past than before by at most %.3f degrees' % (np.median(rows[:,
                  9]), pc(rows[:, 9], 95), rows[:, 9].max(), (rows[:, 10] < 1.0).sum(), np.median(rows[rows[:,
                  10] < 1.0, 10]) if (rows[:, 10] < 1.0).any() else 1.0, (rows[:, 11] > 0).sum(), (rows[:,
                  11] > 5).sum(), (rows[:, 12] > 0).sum(), (rows[:, 12] > 5).sum(), (rows[:, 12] - np.maximum(rows[:,
                  11], 0.0)).max()))
        print('the elbow after: past its limit by at most %.3f degrees; the hand past its wrist before by at most '
              '%.1f, after aim %.1f (the local rotation of the hand stays)' % (rows[:, 16].max(), rows[:, 18].max(),
                  rows[:, 17].max()))
        for kind, c in (('clamp', 13), ('aim', 14)):
            v = 1e3 * rows[:, c]
            print('%s: the lowest point of the body moves by median %.1f, 5 %% %.1f, 95 %% %.1f, least %.1f, most %.1f '
                  'mm; lower by more than 1 mm in %d arms, higher in %d' % (kind, np.median(v), pc(v, 5), pc(v, 95),
                      v.min(), v.max(), (v < -1).sum(), (v > 1).sum()))
        for bone, what in ((7, 'upper arm left'), (10, 'upper arm right'), (8, 'forearm left'), (11, 'forearm right')):
            line = []
            for kind in ('now', 'clamp', 'aim'):
                s = np.concatenate([r[2][(kind, bone)] for r in rs])
                line.append('%s most %.1f, over 10: %d, over 20: %d' % (kind, s.max(), (s > 10).sum(), (s > 20).sum()))
            print('steps of the %s from frame to frame, degrees: %s' % (what, '; '.join(line)))
        if len(rs) == 1:
            for r in rs:
                for row in r[1]:
                    if row[2] > 5.0 and int(row[1]) % 3 == 0:
                        print('   %s frame %d bone %d: elbow back by %.1f; clamp wrist %.0f mm, end %.0f mm, lowest '
                              '%+.0f mm; aim wrist %.0f mm, end %.0f mm, lowest %+.0f mm, upper arm %.1f degrees' % (r[0
                                  ], int(row[1]), int(row[0]), row[2], 1e3 * row[3], 1e3 * row[4], 1e3 * row[13],
                                  1e3 * row[6], 1e3 * row[7], 1e3 * row[14], row[9]))


if __name__ == '__main__':
    main()
