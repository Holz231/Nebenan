"""joints_ankle.py repo dir_a dir_b: two folders of the recordings nebenan_match_check corpus writes (NBMOTION, every
bone in the world at 60 frames a second), the same runs with two libraries, as joints_hold.sh writes them. The origin
of a bone lies at its joint: that of a shin at the knee, that of a foot at the ankle (0.45 and 0.44 m apart in every
frame). In the frames where a thigh is turned otherwise in dir_b: how far knee and ankle lie apart and how far the foot
is turned in the world. Per folder how far an ankle goes against the pelvis from one frame to the next and how much
that step changes, the measure of a jolt of a foot. And whether feet slide: of the steps in which an ankle goes less
than 1 mm in the world in one folder (a foot that stands), how far the same ankle goes in the other. Needs numpy;
python -I.

21 December 2026, the 360 motions Training 8d plays after its banks, 1 296 000 updates, the library (6c2e708) against
the ways of joints_hold.patch with NB_JOINTS_RULE=1. With every ball joint held (MODE=1) an ankle lies 3.4 mm apart in
the median where a thigh is turned otherwise, 29 mm at 95 %, 87 mm at the most; of the 352 919 steps in which an ankle
stands in the library it goes more than 1 mm in 149 and more than 5 mm in 32, at most 14 mm. Without the thighs
(MODE=4) and with the turn of the leg (MODE=2) in none. See "Kugelgelenke nach einem Sprung der Bank" in
docs/Roadmap.md."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(sys.argv[1], 'tools', 'protomotions'))
import export_gait as eg  # noqa: E402

THIGHS = (13, 16)
STANDS = 0.001  # an ankle that goes less in the world from one frame to the next, at 60 a second, stands


def qmul(a, b):
    ax, ay, az, aw = a[..., 0], a[..., 1], a[..., 2], a[..., 3]
    bx, by, bz, bw = b[..., 0], b[..., 1], b[..., 2], b[..., 3]
    return np.stack((aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz), axis=-1)


def angle(a, b):
    q = qmul(a * np.array([-1.0, -1.0, -1.0, 1.0]), b)
    return 2.0 * np.degrees(np.arctan2(np.linalg.norm(q[..., :3], axis=-1), np.abs(q[..., 3])))


def line(label, v, scale, marks):
    v = np.concatenate(v) * scale if v else np.zeros(1)
    print('%-36s n %7d median %7.2f, 95 %% %7.2f, most %7.2f, %s' % (
        label, len(v), np.median(v), np.percentile(v, 95), v.max(),
        ', '.join('over %g: %d' % (m, (v > m).sum()) for m in marks)))


def main():
    a_dir, b_dir = sys.argv[2], sys.argv[3]
    names = sorted(n for n in os.listdir(a_dir) if n.endswith('.bin'))
    knee, ankle, foot, thigh = [], [], [], []
    step = [[], []]
    jolt = [[], []]
    slide = [[], []]
    lengths = [np.inf, 0.0, np.inf, 0.0]
    for name in names:
        ra, _, _ = eg.read(os.path.join(a_dir, name))
        rb, _, _ = eg.read(os.path.join(b_dir, name))
        for k, r in enumerate((ra, rb)):
            rel = r[:, (15, 18), 0:3] - r[:, :1, 0:3]
            d = np.linalg.norm(rel[1:] - rel[:-1], axis=-1)
            step[k].append(d.ravel())
            jolt[k].append(np.linalg.norm(rel[2:] - 2.0 * rel[1:-1] + rel[:-2], axis=-1).ravel())
        wa = np.linalg.norm(ra[1:, (15, 18), 0:3] - ra[:-1, (15, 18), 0:3], axis=-1)
        wb = np.linalg.norm(rb[1:, (15, 18), 0:3] - rb[:-1, (15, 18), 0:3], axis=-1)
        slide[0].append(wb[wa < STANDS])
        slide[1].append(wa[wb < STANDS])
        p = ra[:, :, 0:3]
        upper = np.linalg.norm(p[:, 14] - p[:, 13], axis=-1)
        lower = np.linalg.norm(p[:, 15] - p[:, 14], axis=-1)
        lengths = [min(lengths[0], upper.min()), max(lengths[1], upper.max()), min(lengths[2], lower.min()),
                   max(lengths[3], lower.max())]
        qa, qb = ra[:, :, 3:7], rb[:, :, 3:7]
        for t in THIGHS:
            turned = angle(qa[:, t], qb[:, t])
            sel = turned > 0.01
            if sel.any():
                thigh.append(turned[sel])
                knee.append(np.linalg.norm(ra[sel, t + 1, 0:3] - rb[sel, t + 1, 0:3], axis=-1))
                ankle.append(np.linalg.norm(ra[sel, t + 2, 0:3] - rb[sel, t + 2, 0:3], axis=-1))
                foot.append(angle(qa[sel, t + 2], qb[sel, t + 2]))
    print('%d recordings; hip to knee %.4f to %.4f m, knee to ankle %.4f to %.4f m' % ((len(names),) + tuple(lengths)))
    print('where a thigh is turned otherwise in %s:' % b_dir)
    line('  thigh turned, degrees', thigh, 1.0, (1, 5, 20))
    line('  knee apart, mm', knee, 1000.0, (5, 20, 50))
    line('  ankle apart, mm', ankle, 1000.0, (5, 20, 50))
    line('  foot turned in the world, degrees', foot, 1.0, (1, 5, 20))
    for k, folder in enumerate((a_dir, b_dir)):
        print(folder)
        line('  ankle against the pelvis, mm a frame', step[k], 1000.0, (30, 50, 80))
        line('  that step other than before, mm', jolt[k], 1000.0, (10, 20, 40))
    print('ankles that stand in %s go in %s:' % (a_dir, b_dir))
    line('  mm a frame in the world', slide[0], 1000.0, (1, 2, 5, 10))
    print('ankles that stand in %s go in %s:' % (b_dir, a_dir))
    line('  mm a frame in the world', slide[1], 1000.0, (1, 2, 5, 10))


if __name__ == '__main__':
    main()
