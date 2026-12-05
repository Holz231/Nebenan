#!/usr/bin/env python3
"""footwork235.py recording.npz: what a person does in a recording of footwork, round 235.

Reads the global joint positions of a recording (joints_global, joint_names, fps and foot_contact of an .npz file,
read without unpickling) and prints what the gait of the library is compared with: how fast and which way the body
goes against where the chest faces, how far the pelvis is turned against the chest, where knees and toes point against
the pelvis and against each other, how wide the feet stand, and how often a foot lands. The recordings are material of
the project's own and are not in the repository.
"""
import math
import sys
import numpy as np

z = np.load(sys.argv[1], allow_pickle=False)
names = [str(n) for n in z['joint_names']]
J = z['joints_global'].astype(np.float64)
fps = float(z['fps'])
contact = z['foot_contact']
ix = {n: i for i, n in enumerate(names)}
print('frames %d at %.0f a second, %.1f s; joints: %s' % (len(J), fps, len(J) / fps, ' '.join(names[:25])))
need = ['pelvis', 'left_hip', 'right_hip', 'left_knee', 'right_knee', 'left_ankle', 'right_ankle', 'left_foot', 'right_foot',
        'left_shoulder', 'right_shoulder', 'head', 'neck', 'spine3']
print('missing:', [n for n in need if n not in ix])


def P(n):
    return J[:, ix[n], :]


def yaw(v):
    # degrees from +z toward +x, of the part of v on the ground
    return np.degrees(np.arctan2(v[:, 0], v[:, 2]))


def wrap(a):
    return (a + 180.0) % 360.0 - 180.0


up = np.array([0.0, 1.0, 0.0])
print('heights at the start: pelvis %.2f, head %.2f, ankles %.2f %.2f; lowest point of all %.3f' % (
    P('pelvis')[0, 1], P('head')[0, 1], P('left_ankle')[0, 1], P('right_ankle')[0, 1], J[:, :, 1].min()))
# where chest and pelvis face: across from the right to the left joint, turned a quarter to the front
across_chest = P('left_shoulder') - P('right_shoulder')
across_pelvis = P('left_hip') - P('right_hip')
front_chest = np.cross(across_chest, up)
front_pelvis = np.cross(across_pelvis, up)
chest = yaw(front_chest)
pelvis = yaw(front_pelvis)
# is the front really the front: the toes lie ahead of the ankles
toes = (P('left_foot') - P('left_ankle')) + (P('right_foot') - P('right_ankle'))
agree = np.mean(np.sum(toes * front_pelvis, axis=1) > 0)
print('toes ahead of the ankles along the front of the pelvis in %.0f %% of the frames' % (100 * agree))

# how the pelvis goes over the ground, smoothed over 0.2 s
k = max(1, int(round(0.1 * fps)))
vel = np.zeros_like(P('pelvis'))
vel[k:-k] = (P('pelvis')[2 * k:] - P('pelvis')[:-2 * k]) * (fps / (2 * k))
vel[:, 1] = 0.0
speed = np.linalg.norm(vel, axis=1)
way = wrap(yaw(vel) - chest)


def cls(i):
    if speed[i] < 0.15:
        return 'still'
    a = abs(way[i])
    return 'ahead' if a <= 45 else ('side' if a <= 135 else 'back')


C = [cls(i) for i in range(len(J))]


def knee_yaw(side):
    hip, knee, ankle = P(side + '_hip'), P(side + '_knee'), P(side + '_ankle')
    leg = ankle - hip
    to_knee = knee - hip
    t = np.sum(to_knee * leg, axis=1) / np.sum(leg * leg, axis=1)
    out = to_knee - t[:, None] * leg
    return yaw(out), np.linalg.norm(out, axis=1)


def foot_yaw(side):
    return yaw(P(side + '_foot') - P(side + '_ankle'))


def stats(x):
    x = np.asarray(x)
    if len(x) == 0:
        return 'none'
    return 'median %6.1f, 5 to 95 %% %6.1f to %6.1f, most %6.1f' % (np.median(x), np.percentile(x, 5), np.percentile(x, 95),
                                                              x[np.argmax(np.abs(x))])


print()
for name in ('all', 'still', 'ahead', 'side', 'back'):
    sel = np.array([name == 'all' or c == name for c in C])
    n = int(sel.sum())
    if n == 0:
        continue
    print('%s: %d frames, %.1f s, speed median %.2f m/s, 95 %% %.2f' % (name, n, n / fps, np.median(speed[sel]),
                                                                     np.percentile(speed[sel], 95)))
    print('  pelvis against chest, degrees             %s' % stats(wrap(pelvis - chest)[sel]))
    for side in ('left', 'right'):
        ky, off = knee_yaw(side)
        fy = foot_yaw(side)
        bent = sel & (off > 0.03)
        print('  %-5s knee against pelvis (knee 3 cm out)  %s' % (side, stats(wrap(ky - pelvis)[bent])))
        print('  %-5s toes against pelvis                  %s' % (side, stats(wrap(fy - pelvis)[sel])))
        print('  %-5s knee against toes (knee 3 cm out)    %s' % (side, stats(wrap(ky - fy)[bent])))
    feet = P('left_ankle') - P('right_ankle')
    acrossn = across_pelvis / np.linalg.norm(across_pelvis, axis=1)[:, None]
    frontn = front_pelvis / np.linalg.norm(front_pelvis, axis=1)[:, None]
    print('  left ankle from the right one: across the pelvis %s' % stats(100 * np.sum(feet * acrossn, axis=1)[sel]))
    print('                                 ahead of it, cm   %s' % stats(100 * np.sum(feet * frontn, axis=1)[sel]))

# the runs of each kind of movement, in order
print()
runs = []
start = 0
for i in range(1, len(C) + 1):
    if i == len(C) or C[i] != C[start]:
        runs.append((C[start], start, i))
        start = i
print('in order, runs of half a second or more:')
for c, a, b in runs:
    if (b - a) / fps >= 0.5:
        d = P('pelvis')[b - 1] - P('pelvis')[a]
        print('  %5.1f to %5.1f s  %-6s %.2f m over the ground, way against the chest median %6.1f, chest turns %6.1f degrees' % (
            a / fps, b / fps, c, math.hypot(d[0], d[2]), np.median(way[a:b]), wrap(chest[b - 1] - chest[a])))

# steps: a foot lands where its contact begins
print()
for s, side in enumerate(('left', 'right')):
    c = contact[:, s]
    lands = [i for i in range(1, len(c)) if c[i] and not c[i - 1]]
    lifts = [i for i in range(1, len(c)) if not c[i] and c[i - 1]]
    gaps = np.diff(lands) / fps if len(lands) > 1 else []
    print('%s foot: on the ground %.0f %% of the time, lands %d times, lifts %d; between landings %s s' % (
        side, 100 * c.mean(), len(lands), len(lifts), ('median %.2f' % np.median(gaps)) if len(gaps) else 'none'))
