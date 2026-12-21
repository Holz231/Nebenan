"""bank_from.py repo jobs DIR_REC DIR_NOW DIR_NEW NAME...: how far the arms of two banks lie from the recording as it
comes onto the figure before the arms are turned out of the body and before any elbow is turned back (DIR_REC, written
by the copy of elbow_copy.py with NB_NO_ARMS_OUT=1): of every arm and frame in which the two banks differ, the wrist,
the end of the hand and the elbow of each against those of DIR_REC. Needs numpy; python3 -I.

21 December 2026, CrowdAvoidance, LeanBack, ArmsBySide and Depressed, the banks of 8d against those with NB_ELBOWS=aim:
23 698 arms and frames differ; the wrist lies 4.3 mm from that of the recording in the median now and 4.8 mm then (95
%: 46.7 and 43.5). Of the 618 in which the wrist moves by more than 20 mm it lies nearer to the recording in 593, 55.0
instead of 69.6 mm in the median. See "Überstreckte Ellbogen" in docs/Roadmap.md."""
import json
import os
import struct
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

repo, jobs, dir_rec, dir_now, dir_new = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4], sys.argv[5]
sys.path.insert(0, os.path.join(repo, 'tools', 'mannequin'))
import make_clip as mc  # noqa: E402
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


def work(name):
    bones = json.load(open(os.path.join(repo, 'tools', 'mannequin', 'bones.json')))['bones']
    motions, rec = read_bank(os.path.join(dir_rec, name + '.nbbank'))
    _, now = read_bank(os.path.join(dir_now, name + '.nbbank'))
    _, new = read_bank(os.path.join(dir_new, name + '.nbbank'))
    assert len(rec) == len(now) == len(new)
    rows = []
    arms = np.zeros(len(now), dtype=bool)
    for i in (7, 8, 10, 11):
        arms |= np.abs(now[:, col(i)] - new[:, col(i)]).max(axis=1) > 0.0
    for k in np.nonzero(arms)[0]:
        ps = []
        for d in (rec, now, new):
            rot = [IDENTITY] + [d[k, col(i)] for i in range(1, 19)]
            ps.append(mc.pose(bones, rot, d[k, 0:3], d[k, 3:7]))
        for upper, fore, hand in ((7, 8, 9), (10, 11, 12)):
            if not any(np.abs(now[k, col(i)] - new[k, col(i)]).max() > 0.0 for i in (upper, fore)):
                continue
            end = np.array(bones[hand]['end'])
            e = [p[hand] + mc.qrot(q[hand], end) for p, q in ps]
            r = rec[k, col(fore)]
            flex = (np.degrees(2.0 * np.arctan2(r[0], r[3])) + 180.0) % 360.0 - 180.0
            rows.append([np.linalg.norm(ps[1][0][hand] - ps[0][0][hand]),
                            np.linalg.norm(ps[2][0][hand] - ps[0][0][hand]), np.linalg.norm(e[1] - e[0]),
                            np.linalg.norm(e[2] - e[0]), np.linalg.norm(ps[2][0][hand] - ps[1][0][hand]), flex,
                            np.linalg.norm(ps[1][0][fore] - ps[0][0][fore]),
                            np.linalg.norm(ps[2][0][fore] - ps[0][0][fore])])
    return name, np.array(rows).reshape(-1, 8)


def line(label, rows):
    if not len(rows):
        print('%s: none' % label)
        return
    d = rows[:, 1] - rows[:, 0]
    print('%s: %d arms and frames. The wrist from that of the recording: now median %.1f, 95 %% %.1f, most %.1f mm; '
          'new median %.1f, 95 %% %.1f, most %.1f mm; new nearer in %d, farther in %d, by median %+.1f, 5 %% %+.1f, 95 '
          '%% %+.1f mm. The end of the hand: now median %.1f, most %.1f; new median %.1f, most %.1f mm. The elbow: now '
          'median %.1f, most %.1f; new median %.1f, most %.1f mm' % (label, len(rows), 1e3 * np.median(rows[:, 0]),
              1e3 * np.percentile(rows[:, 0], 95), 1e3 * rows[:, 0].max(), 1e3 * np.median(rows[:, 1]),
              1e3 * np.percentile(rows[:, 1], 95), 1e3 * rows[:, 1].max(), (d < -1e-4).sum(), (d > 1e-4).sum(),
              1e3 * np.median(d), 1e3 * np.percentile(d, 5), 1e3 * np.percentile(d, 95), 1e3 * np.median(rows[:, 2]),
              1e3 * rows[:, 2].max(), 1e3 * np.median(rows[:, 3]), 1e3 * rows[:, 3].max(), 1e3 * np.median(rows[:, 6]),
              1e3 * rows[:, 6].max(), 1e3 * np.median(rows[:, 7]), 1e3 * rows[:, 7].max()))


def main():
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        rs = list(pool.map(work, sys.argv[6:]))
    rows = np.concatenate([r[1] for r in rs])
    line('all that differ', rows)
    line('the elbow of the recording past its limit', rows[rows[:, 5] < -5.001])
    line('   by more than 5 degrees', rows[rows[:, 5] < -10.0])
    line('the elbow of the recording within its limit', rows[rows[:, 5] >= -5.001])
    line('the wrist of new more than 20 mm from that of now', rows[rows[:, 4] > 0.02])
    for name, r in rs:
        line(name, r)


if __name__ == '__main__':
    main()
