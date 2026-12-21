"""joints_log.py log_dir...: the logs the measuring copy of joints_hold.patch writes while nebenan_match_check plays
motions after a bank (NB_JOINTS_LOG, see joints_hold.sh): per ball joint, in how many updates the pose with the fading
offsets lies farther past a limit than its frame, through its twist or its swing, how many of those the fading rest of
what the joint had in the pose the offsets started from covers, and how many lie beyond both; what a way of
NB_JOINTS_MODE turned and what it left; for the thighs how far the ankle moves. Plain python -I.

A line of a log: update, bone, seconds since the jump, span of the offset, its length at the jump, its rate at the
jump, its length now, the ratio of the two lengths (at most 1), then how far past its limits in radians (twist, swing,
and the limit of the twist) the frame lies, the joint in the pose the offsets of the jump started from, the pose before
a way changed it (with the limit of the swing too), what the rule in use allows (twist, swing), the pose as it went out
(twist, swing), by how much the way turned the bone, the turn of the leg about the line from hip to ankle, how far the
ankle moved in the frame of the pelvis in meters, how far the shares of twist and swing would move it, the angle of the
knee, whether the foot of that leg stands in the frame of the bank (-1 for other bones), whether the offsets fade by
component, and whether this is the first update after a jump.

21 December 2026, the 90 runs of joints_hold.sh, 1 296 000 updates, library 6c2e708 (MODE=0, 360 recordings byte for
byte those of the library): a ball joint lies farther past a limit than its frame in 20 529 joint-updates (over 1
degree in 7801, 5 in 1372, 20 in 30), beyond frame and the fading rest of the jump in 14 716 (3080, 298, 10), the
offset still growing at the jump in 8123 of them. See "Kugelgelenke nach einem Sprung der Bank" in docs/Roadmap.md."""
import glob
import os
import sys
from collections import Counter

NAMES = ['pelvis', 'belly', 'ribs', 'lower chest', 'chest', 'neck', 'head', 'upper arm L', 'forearm L', 'hand L',
         'upper arm R', 'forearm R', 'hand R', 'thigh L', 'shin L', 'foot L', 'thigh R', 'shin R', 'foot R']
DEG = 57.29578
EDGE = 1.0e-4


def pct(values, q):
    if not values:
        return 0.0
    s = sorted(values)
    return s[min(len(s) - 1, int(q * len(s)))]


def read(folder):
    updates = 0
    rows = {}
    shifts = {'clamp': [], 'clamp_stand': [], 'done': [], 'theta': [], 'turned': {}}
    for path in sorted(glob.glob(os.path.join(folder, '*.txt'))):
        style = os.path.basename(path).split('_')[0]
        for line in open(path):
            p = line.split()
            if p[0] == 'updates':
                updates += int(p[1])
                continue
            bone = int(p[1])
            v = [float(x) for x in p]
            x0, v0, length, ratio = v[4], v[5], v[6], v[7]
            ft, fs, ftl = v[8], v[9], int(p[10])
            jt, js, jtl = v[11], v[12], int(p[13])
            bt, bs, btl = v[14], v[15], int(p[16])
            at, as_ = v[18], v[19]
            aft, afs, turned = v[20], v[21], v[22]
            theta, shift, clamp, knee = v[23], v[24], v[25], v[26]
            stand, vector, fresh = int(p[27]), int(p[28]), int(p[29])
            r = rows.setdefault(bone, Counter())
            # Past its frame alone
            t0 = ft if ft > 0.0 and ftl == btl else 0.0
            s0 = max(fs, 0.0)
            # And past the fading rest of what it had at the jump
            t1 = max(t0, ratio * jt if jt > 0.0 and jtl == btl else 0.0)
            s1 = max(s0, ratio * max(js, 0.0))
            for rule, (ta, sa) in (('f', (t0, s0)), ('j', (t1, s1))):
                pt, ps = bt - ta, bs - sa
                more = max(pt, ps)
                if more <= EDGE:
                    continue
                d = more * DEG
                r[rule] += 1
                r[rule + '1'] += d > 1.0
                r[rule + '5'] += d > 5.0
                r[rule + '20'] += d > 20.0
                r[rule + 'most'] = max(r[rule + 'most'], d)
                r[rule + 'twist'] += pt > EDGE
                r[rule + 'swing'] += ps > EDGE
                if rule == 'j':
                    r['grows'] += v0 > 0.0 and vector == 0
                    r['longer'] += length > x0 * 1.0001
                    r['fresh'] += fresh
                    r['vector'] += vector
                    r['style_' + style] += 1
                    if bone in (13, 16):
                        shifts['clamp'].append(clamp * 1000.0)
                        if stand == 1:
                            shifts['clamp_stand'].append(clamp * 1000.0)
                        r['stand'] += stand == 1
                        r['bent'] += knee < -0.5
            if turned > 1.0e-5:
                r['turned'] += 1
                shifts['turned'].setdefault(bone, []).append(turned * DEG)
                if bone in (13, 16):
                    shifts['done'].append(shift * 1000.0)
                    if theta != 0.0:
                        shifts['theta'].append(abs(theta) * DEG)
            left = max(aft - at, afs - as_)
            if left > 2.0e-5:
                r['left'] += 1
                r['left1'] += left * DEG > 1.0
                r['left5'] += left * DEG > 5.0
                r['leftmost'] = max(r['leftmost'], left * DEG)
    return updates, rows, shifts


def main():
    for folder in sys.argv[1:]:
        updates, rows, shifts = read(folder)
        print('%s: %d updates' % (folder, updates))
        total = Counter()
        for bone in sorted(rows):
            r = rows[bone]
            styles = sorted(((v, k[6:]) for k, v in r.items() if k.startswith('style_')), reverse=True)[:3]
            print('  %-12s past its frame %6d (twist %5d, swing %5d; >1 %5d, >5 %5d, >20 %4d, most %5.1f) | past frame '
                  'and jump %6d (twist %5d, swing %5d; >1 %5d, >5 %4d, >20 %3d, most %5.1f; offset growing at the jump '
                  '%5d, longer now than then %5d, by component %d) | turned %6d, left %5d (>1 %4d, >5 %3d, most %4.1f) '
                  '| %s' % (
                      NAMES[bone], r['f'], r['ftwist'], r['fswing'], r['f1'], r['f5'], r['f20'], r['fmost'], r['j'],
                      r['jtwist'], r['jswing'], r['j1'], r['j5'], r['j20'], r['jmost'], r['grows'], r['longer'],
                      r['vector'], r['turned'], r['left'], r['left1'], r['left5'], r['leftmost'],
                      ', '.join('%s %d' % (k, v) for v, k in styles)))
            for k in ('f', 'f1', 'f5', 'f20', 'j', 'j1', 'j5', 'j20', 'grows', 'longer', 'turned', 'left', 'left1',
                      'left5'):
                total[k] += r[k]
        print('  all ball joints: past the frame %d (>1 %d, >5 %d, >20 %d); past frame and jump %d (>1 %d, >5 %d, >20 '
              '%d), offset growing at the jump in %d, longer than at the jump in %d; turned %d, left %d (>1 %d, >5 %d)'
              % tuple(total[k] for k in ('f', 'f1', 'f5', 'f20', 'j', 'j1', 'j5', 'j20', 'grows', 'longer', 'turned',
                                         'left', 'left1', 'left5')))
        thighs = Counter()
        for bone in (13, 16):
            for k in ('j', 'stand', 'bent'):
                thighs[k] += rows.get(bone, Counter())[k]
        c = shifts['clamp']
        print('  thighs past frame and jump: %d, the foot standing in %d, the knee bent over 29 degrees in %d; the '
              'shares would move the ankle by %.1f mm in the median, %.1f at 95 %%, %.1f at the most, over 20 mm in '
              '%d, over 50 mm in %d; standing feet: %.1f / %.1f / %.1f, over 20 mm in %d' % (
                  thighs['j'], thighs['stand'], thighs['bent'], pct(c, 0.5), pct(c, 0.95), max(c or [0.0]),
                  sum(x > 20.0 for x in c), sum(x > 50.0 for x in c), pct(shifts['clamp_stand'], 0.5),
                  pct(shifts['clamp_stand'], 0.95), max(shifts['clamp_stand'] or [0.0]),
                  sum(x > 20.0 for x in shifts['clamp_stand'])))
        d = shifts['done']
        if d:
            print('  thighs a way turned: %d, the ankle moved %.1f mm in the median, %.1f at 95 %%, %.1f at the most, '
                  'over 5 mm in %d, over 20 mm in %d; legs turned about the line from hip to ankle %d, by %.1f degrees '
                  'in the median, %.1f at 95 %%, %.1f at the most' % (
                      len(d), pct(d, 0.5), pct(d, 0.95), max(d), sum(x > 5.0 for x in d), sum(x > 20.0 for x in d),
                      len(shifts['theta']), pct(shifts['theta'], 0.5), pct(shifts['theta'], 0.95),
                      max(shifts['theta'] or [0.0])))
        for bone in sorted(shifts['turned']):
            t = shifts['turned'][bone]
            print('    %-12s turned in %6d updates by %.2f degrees in the median, %.1f at 95 %%, %.1f at the most' % (
                NAMES[bone], len(t), pct(t, 0.5), pct(t, 0.95), max(t)))


if __name__ == '__main__':
    main()
