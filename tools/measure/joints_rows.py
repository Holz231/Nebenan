"""joints_rows.py log_dir bone least_degrees [count]: single lines of the logs of joints_hold.patch (see
joints_log.py), those in which the offsets push a bone farther past a limit than its frame and the fading rest of the
jump allow, by more than least_degrees: seconds since the jump, span, length of the offset at the jump, its rate and
its length now in degrees, then twist and swing past the limits of the frame, of the pose at the jump, of the pose
before and after a way. Plain python -I.

21 December 2026: the left upper arm in Punch (bone 7, over 20 degrees: 9 updates of one jump, the offset 83 degrees
long and growing at 329 degrees a second, the pose up to 35 degrees of twist and 48 of swing past with the frame
within)."""
import glob
import os
import sys

DEG = 57.29578
bone, least = int(sys.argv[2]), float(sys.argv[3])
count = int(sys.argv[4]) if len(sys.argv) > 4 else 40
n = 0
for path in sorted(glob.glob(os.path.join(sys.argv[1], '*.txt'))):
    for line in open(path):
        p = line.split()
        if p[0] == 'updates' or int(p[1]) != bone:
            continue
        v = [float(x) for x in p]
        ratio = v[7]
        ft, fs, ftl, jt, js, jtl = v[8], v[9], int(p[10]), v[11], v[12], int(p[13])
        bt, bs, btl, bsl = v[14], v[15], int(p[16]), int(p[17])
        t1 = max(ft if ft > 0 and ftl == btl else 0.0, ratio * jt if jt > 0 and jtl == btl else 0.0)
        s1 = max(max(fs, 0.0), ratio * max(js, 0.0))
        more = max(bt - t1, bs - s1) * DEG
        if more > least:
            n += 1
            if n <= count:
                print('%-22s u %6d since %.3f span %.2f x0 %6.1f v0 %7.1f now %6.1f ratio %.2f | frame tw %6.1f(%d) '
                      'sw %6.1f | jump tw %6.1f(%d) sw %6.1f | pose tw %6.1f(%d) sw %6.1f(%d) | after tw %6.1f sw '
                      '%6.1f turned %5.1f knee %5.1f stand %d' % (
                          os.path.basename(path)[:-4], v[0], v[2], v[3], v[4] * DEG, v[5] * DEG, v[6] * DEG, ratio,
                          ft * DEG, ftl, fs * DEG, jt * DEG, jtl, js * DEG, bt * DEG, btl, bs * DEG, bsl,
                          v[20] * DEG, v[21] * DEG, v[22] * DEG, v[26] * DEG, int(p[27])))
print('%d rows' % n)
