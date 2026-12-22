"""rest_log.py log_dir...: the logs the measuring copy of rest_offsets.patch writes while nebenan_match_check plays
motions after a bank (NB_REST_LOG, see rest_offsets.sh): per joint, in how many updates the frame of the bank lies past
its limits, in how many the pose with the fading offsets lies farther past than the frame, how far, and whether an
offset was fading then. With NB_REST_MODE 1 or 2 also what is left after the joint took a share of its offset.

A line of a log: update, bone, seconds since the bank went over to a frame, how far the frame of the bank lies past the
limits of the joint in radians, the pose with the offset, the length of the offset, the pose as it went out, the share
of the offset it took, the span the offset fades over. Only joints past by more than 0.0001 rad are written.

21 December 2026, the 90 runs of Training 8d, 1 296 000 updates. Without the hold of the hinges (NB_REST_HOLD=0, the
library of 69bcbe8) the offset pushes a joint farther past its limits than its frame in 32 672 joint-updates, by more
than 1 degree in 15 025, 5 in 5505, 20 in 1572, in every one while an offset fades within its span: the forearms in
6379 and 6129 (174 degrees at the most as read here, of
elbows bent past half a turn; 77 past the stretch and 46 past the bend, see elbow_jumps.py), a shin in 2,
belly 5327, thighs 3579 and 1513, hands 1616 and 3196, left
upper arm 1807, feet 1155 and 938, head 869, neck 122, chest 38. With the hold of the library the patch applies to
(dd06b2b): forearms and shins in none, the others as before, 20 162 (over 5 degrees 1340, 20: 33). With NB_REST_MODE=1
no joint is left past. The log measures a hinge at the half angles the library keeps, as that hold did: 0.08 degrees
past the limit to stretch as the joint reads it, which tools/measure/hinge_npz.py counts.
See "Scharniere nach einem Sprung der Bank" in docs/Roadmap.md."""
import glob
import os
import sys
from collections import Counter

NAMES = ['pelvis', 'belly', 'ribs', 'lower chest', 'chest', 'neck', 'head', 'upper arm L', 'forearm L', 'hand L',
         'upper arm R', 'forearm R', 'hand R', 'thigh L', 'shin L', 'foot L', 'thigh R', 'shin R', 'foot R']
DEG = 57.29578
EDGE = 1.0e-4


def read(folder):
    updates = 0
    rows = {}
    for path in sorted(glob.glob(os.path.join(folder, '*.txt'))):
        style = os.path.basename(path).split('_')[0]
        for line in open(path):
            p = line.split()
            if p[0] == 'updates':
                updates += int(p[1])
                continue
            bone = int(p[1])
            since, bank, past, offset, after, share, span = (float(v) for v in p[2:9])
            r = rows.setdefault(bone, Counter())
            r['bank'] += bank > EDGE
            r['bank5'] += bank * DEG > 5.0
            r['after'] += after > EDGE
            r['after5'] += after * DEG > 5.0
            if past > bank + EDGE:
                more = (past - bank) * DEG
                r['pushed'] += 1
                r['pushed1'] += more > 1.0
                r['pushed5'] += more > 5.0
                r['pushed20'] += more > 20.0
                r['most'] = max(r['most'], more)
                r['fading'] += offset > 1.0e-6
                r['within_span'] += since < span
                r['first_quarter'] += since < 0.25
                r['left'] += after > bank + 2.0e-5
                r['left_most'] = max(r['left_most'], (after - bank) * DEG)
                r['style_' + style] += 1
    return updates, rows


def main():
    for folder in sys.argv[1:]:
        updates, rows = read(folder)
        print('%s: %d updates' % (folder, updates))
        total = Counter()
        for bone in sorted(rows):
            r = rows[bone]
            styles = sorted(((v, k[6:]) for k, v in r.items() if k.startswith('style_')), reverse=True)[:3]
            print('  %-12s bank past its limits in %7d updates (%.3f %%), over 5 degrees in %6d; the offset pushes it '
                  'farther in %6d (%.3f %%), by more than 1 degree in %6d, 5 in %5d, 20 in %4d, most %.1f; of those an '
                  'offset fading in %6d, within its span %6d, within 0.25 s of the jump %6d; left after the share %d, '
                  'most %.2f; most in %s' % (
                      NAMES[bone], r['bank'], 100.0 * r['bank'] / updates, r['bank5'], r['pushed'],
                      100.0 * r['pushed'] / updates, r['pushed1'], r['pushed5'], r['pushed20'], r['most'], r['fading'],
                      r['within_span'], r['first_quarter'], r['left'], r['left_most'],
                      ', '.join('%s %d' % (k, v) for v, k in styles)))
            for k in ('bank', 'pushed', 'pushed1', 'pushed5', 'pushed20', 'fading', 'left'):
                total[k] += r[k]
        print('  all joints: bank past in %d joint-updates, pushed farther in %d (over 1 degree %d, 5 %d, 20 %d), an '
              'offset fading in %d of them, left after the share %d' % (
                  total['bank'], total['pushed'], total['pushed1'], total['pushed5'], total['pushed20'],
                  total['fading'], total['left']))


if __name__ == '__main__':
    main()
