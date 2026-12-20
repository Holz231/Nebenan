"""joint_past.py dump.tsv: the lines of joint_dump.c: upper arms, thighs and trunk of a bank against their limits, the
runs of frames more than 5 degrees past with the pose in clinical angles, and the upper arms against limits of the turn
outward that follow how far the arm is lifted"""
import math
import sys
from collections import defaultdict
NAMES = ['pelvis', 'belly', 'ribs', 'lower chest', 'chest', 'neck', 'head', 'upper arm L', 'forearm L', 'hand L',
         'upper arm R', 'forearm R', 'hand R', 'thigh L', 'shin L', 'foot L', 'thigh R', 'shin R', 'foot R']
LIM = ['none', '+x', '-x', '+y', '-y', '+angle', '-angle', 'axis', 'cone', '?']
frames = defaultdict(dict)   # (motion, frame) -> bone -> row
order = []
with open(sys.argv[1]) as f:
    next(f)
    for line in f:
        c = line.rstrip('\n').split('\t')
        key = (c[0], int(c[1]))
        if key not in frames:
            order.append(key)
        frames[key][int(c[4])] = dict(ry=float(c[2]), uy=float(c[3]), sx=float(c[5]), sy=float(c[6]), tw=float(c[7]),
                                      past=float(c[8]), lim=int(c[9]), d=(float(c[10]), float(c[11]), float(c[12])))
plain = [k for k in order if not k[0].endswith('_mirror')]
print('frames', len(order), 'unmirrored', len(plain))


def runs(keys):
    out = []
    for m, k in sorted(keys):
        if out and out[-1][0] == m and k <= out[-1][2] + 3:
            out[-1][2] = k
            out[-1][3].append((m, k))
        else:
            out.append([m, k, k, [(m, k)]])
    return out


def elev(d):
    # angle of the bone from hanging straight down in the frame of its parent
    return math.degrees(math.acos(max(-1.0, min(1.0, -d[1]))))


def side(d):
    # angle of the bone from the midplane of its parent
    return math.degrees(math.asin(max(-1.0, min(1.0, abs(d[0])))))


def fwd(d):
    # angle of the bone forward of hanging, in the midplane
    return math.degrees(math.atan2(d[2], -d[1]))


print('\n===== upper arms: twist past its range')
for b, fore in ((7, 8), (10, 11)):
    keys = [k for k in plain if frames[k][b]['past'] > 5.0]
    lims = defaultdict(int)
    for k in keys:
        lims[LIM[frames[k][b]['lim']]] += 1
    print('%s: %d frames (%.2f %%) %s' % (NAMES[b], len(keys), 100.0 * len(keys) / len(plain), dict(lims)))
    for m, a, z, ks in runs(keys):
        r = [frames[k][b] for k in ks]
        e = [frames[k][fore]['tw'] for k in ks]
        print('   %-9s %4d-%4d (%3d) %-6s twist %6.1f..%6.1f past %5.1f..%5.1f  lifted %5.1f..%5.1f side %5.1f..%5.1f '
              'elbow %6.1f..%6.1f  pelvis up_y %5.2f' % (
                  m, a, z, len(ks), LIM[max(r, key=lambda x: x['past'])['lim']], min(x['tw'] for x in r),
                  max(x['tw'] for x in r), min(x['past'] for x in r), max(x['past'] for x in r),
                  min(elev(x['d']) for x in r), max(elev(x['d']) for x in r), min(side(x['d']) for x in r),
                  max(side(x['d']) for x in r), min(e), max(e), frames[ks[0]][1]['uy']))
print('twist outward of both arms, all unmirrored frames: share past the limit by more than 5 with the limit at')
for lim in (60, 70, 80, 90, 100):
    n = 0
    for k in plain:
        out = max(-frames[k][7]['tw'], frames[k][10]['tw'])
        n += out > lim + 5.0
    print('   %3d: %4d frames %.2f %%' % (lim, n, 100.0 * n / len(plain)))
print('   (left arm out is negative twist, right arm positive: check the limit codes above)')

print('\n===== thighs: swing past the cone')
for b, shin in ((13, 14), (16, 17)):
    keys = [k for k in plain if frames[k][b]['past'] > 5.0]
    lims = defaultdict(int)
    for k in keys:
        lims[LIM[frames[k][b]['lim']]] += 1
    print('%s: %d frames (%.2f %%) %s' % (NAMES[b], len(keys), 100.0 * len(keys) / len(plain), dict(lims)))
    for m, a, z, ks in runs(keys):
        r = [frames[k][b] for k in ks]
        e = [frames[k][shin]['tw'] for k in ks]
        w = max(r, key=lambda x: x['past'])
        print('   %-9s %4d-%4d (%3d) %-6s past %5.1f..%5.1f  sx %6.1f..%6.1f sy %6.1f..%6.1f tw %6.1f..%6.1f  '
              'fwd %6.1f..%6.1f side %5.1f..%5.1f knee %6.1f..%6.1f root_y %.2f' % (
                  m, a, z, len(ks), LIM[w['lim']], min(x['past'] for x in r), max(x['past'] for x in r),
                  min(x['sx'] for x in r), max(x['sx'] for x in r), min(x['sy'] for x in r), max(x['sy'] for x in r),
                  min(x['tw'] for x in r), max(x['tw'] for x in r),
                  min(fwd(x['d']) for x in r), max(fwd(x['d']) for x in r), min(side(x['d']) for x in r),
                  max(side(x['d']) for x in r), min(e), max(e), w['ry']))

print('\n===== trunk: belly, ribs, lower chest, chest')
for b in (1, 2, 3, 4, 5, 6):
    keys = [k for k in plain if frames[k][b]['past'] > 5.0]
    lims = defaultdict(int)
    for k in keys:
        lims[LIM[frames[k][b]['lim']]] += 1
    print('%s: %d frames (%.2f %%) %s' % (NAMES[b], len(keys), 100.0 * len(keys) / len(plain), dict(lims)))
    for m, a, z, ks in runs(keys):
        r = [frames[k][b] for k in ks]
        w = max(r, key=lambda x: x['past'])
        tot = [sum(frames[k][i]['sx'] for i in (1, 2, 3, 4)) for k in ks]
        print('   %-9s %4d-%4d (%3d) %-6s past %5.1f..%5.1f  sx %6.1f..%6.1f sy %6.1f..%6.1f tw %6.1f..%6.1f  '
              'trunk sx summed %6.1f..%6.1f' % (
                  m, a, z, len(ks), LIM[w['lim']], min(x['past'] for x in r), max(x['past'] for x in r),
                  min(x['sx'] for x in r), max(x['sx'] for x in r), min(x['sy'] for x in r), max(x['sy'] for x in r),
                  min(x['tw'] for x in r), max(x['tw'] for x in r), min(tot), max(tot)))

print('\n===== elbows (hinge angle past)')
for b in (8, 11):
    keys = [k for k in plain if frames[k][b]['past'] > 5.0]
    print('%s: %d frames (%.2f %%)' % (NAMES[b], len(keys), 100.0 * len(keys) / len(plain)))
print('\n===== any joint more than 5 past: %d of %d (%.2f %%)' % (
    sum(1 for k in order if max(frames[k][b]['past'] for b in frames[k]) > 5.0), len(order),
    100.0 * sum(1 for k in order if max(frames[k][b]['past'] for b in frames[k]) > 5.0) / len(order)))
for b in range(1, 19):
    n = sum(1 for k in order if frames[k][b]['past'] > 5.0)
    if n:
        print('   %-12s %4d %.2f %%' % (NAMES[b], n, 100.0 * n / len(order)))

print('\n===== upper arms turned out, against a limit that follows how far the arm is lifted')
sides = []
for k in order:
    sides.append((k, -frames[k][7]['tw'], elev(frames[k][7]['d'])))
    sides.append((k, frames[k][10]['tw'], elev(frames[k][10]['d'])))
print('turned out by more than 60: %d arms; lifted below 30: %d, 30 to 60: %d, above 60: %d' % (
    sum(s[1] > 60 for s in sides), sum(s[1] > 60 and s[2] < 30 for s in sides),
    sum(s[1] > 60 and 30 <= s[2] < 60 for s in sides), sum(s[1] > 60 and s[2] >= 60 for s in sides)))
for name, low, high, full in (('60 everywhere', 60, 60, 90), ('70 everywhere', 70, 70, 90), ('75 everywhere', 75, 75, 90),
                              ('80 everywhere', 80, 80, 90), ('90 everywhere', 90, 90, 90),
                              ('70 hanging to 100 lifted 90', 70, 100, 90), ('75 hanging to 100 lifted 90', 75, 100, 90),
                              ('60 hanging to 100 lifted 90', 60, 100, 90)):
    past = defaultdict(float)
    for k, out, lifted in sides:
        limit = low + (high - low) * max(0.0, min(1.0, lifted / full))
        if out - limit > 5.0:
            past[k] = max(past[k], out - limit)
    print('%-30s frames with an upper arm more than 5 past: %3d (%.2f %%), most %.1f' % (
        name, len(past), 100.0 * len(past) / len(order), max(past.values()) if past else 0.0))
