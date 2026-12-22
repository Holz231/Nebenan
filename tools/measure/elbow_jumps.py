"""elbow_jumps.py dir...: the logs the measuring copy of elbow_jumps.patch writes while nebenan_match_check plays
motions after a bank (elbow_jumps.sh): where the offset that fades after a jump of the bank takes an elbow past a limit,
what of it the frame did and what the offset, whether the elbow is held at the limit it went through, and how long it is
held and how sharply it turns there. With NB_ELBOW_HOLD=2 the log has the offset after it was set anew, so only the
lines on the hold say something. Needs numpy; python -I.

22 December 2026, the 90 runs of Training 8d, 1 296 000 updates, the library of 589e1a6 (its 360 recordings to the
byte). An offset is how far the elbow had to go at the jump; it lies on the frames that follow. Past a limit by more
than 20 degrees after 204 jumps, and after every one because the frame moved on, by 85 degrees in the mean toward that
limit, while the offset shrank by 40: an arm that was stretched goes over to a frame that bends it and then punches.
Without the hold (NB_ELBOW_HOLD=0) by 77 degrees at the most to stretch and 46 to bend. The 174 degrees past the
stretch that rest_log.py gave were bent ones: more than half a turn, 108 updates of Punch, which Box3D reads as
stretched the other way. The hold takes the limit the elbow went through in 11 420 of 11 420 updates, those 108 too.
Held 2041 times, up to 0.65 s, but straight at the limit where the frame bends it over 45 degrees longer than 0.1 s
only 36 times in 6 hours, 0.25 s at the most. Fading on from the hold instead (NB_ELBOW_HOLD=2): 34 times, 0.25 s; not
built. See "Punch: woher der große Versatz am Ellbogen kommt" in docs/Roadmap.md."""
import glob
import os
import sys

import numpy as np

LOW, HIGH = -4.98, 145.0


def past(total, frame):
    """How far frame and offset together lie past a limit beyond the frame: below zero to stretch, above to bend"""
    if total < LOW:
        return min(total - LOW - min(frame - LOW, 0.0), 0.0)
    if total > HIGH:
        return max(total - HIGH - max(frame - HIGH, 0.0), 0.0)
    return 0.0


def read(folder):
    updates, jumps, tracks = 0, [], []
    for path in sorted(glob.glob(os.path.join(folder, 'log', '*.txt'))):
        tag = os.path.basename(path)[:-4]
        now, rows = {}, {}
        for line in open(path):
            p = line.split()
            if p[0] == 'updates':
                updates += int(p[1])
                continue
            bone = int(p[3])
            if p[0] == 'J':
                v = [float(x) for x in p[5:15]]
                now[bone] = dict(tag=tag, bone=bone, left=v[0], to=v[1], had=v[2], new=v[4], off0=v[6] * v[9],
                                 worst=0.0)
                jumps.append(now[bone])
                continue
            since, frame, at, off, raw, out = (float(x) for x in p[4:10])
            over = past(at + off, at)
            rows.setdefault(bone, []).append((float(p[2]), at, off, raw, out, over))
            j = now[bone]
            if abs(over) > max(abs(j['worst']), 0.1):
                j.update(worst=over, since=since, at=at, off=off, raw=raw, out=out)
        tracks += [np.array(r) for r in rows.values()]
    return updates, jumps, tracks


def causes(updates, jumps):
    bad = [j for j in jumps if j['worst']]
    print('  %d updates, %d jumps times two elbows, %d past a limit after it' % (updates, len(jumps), len(bad)))
    for edge in (0.1, 5, 20, 45):
        sel = [j for j in bad if abs(j['worst']) > edge]
        if not sel:
            continue
        side = np.array([np.sign(j['worst']) for j in sel])
        frame = side * np.array([j['at'] - j['new'] for j in sel])
        offset = side * np.array([j['off'] - j['off0'] for j in sel])
        print('  over %4.1f degrees: %4d jumps (%d to bend); toward the limit the frame moved %.1f, the offset %.1f in '
              'the mean; the frame more in %d' % (edge, len(sel), (side > 0).sum(), frame.mean(), offset.mean(),
                                              (frame > offset).sum()))
    seen = set()
    for j in sorted(bad, key=lambda j: -abs(j['worst'])):
        key = (j['tag'].split('_')[0], round(j['left']), round(j['to']))
        if key in seen:
            continue
        seen.add(key)
        print('    %-13s bone %2d frame %6.0f to %6.0f: had %6.1f, new %6.1f, offset %7.1f; %.2f s later frame %6.1f '
              'and offset %7.1f, read as %7.1f, went out as %6.1f' % (
                  j['tag'], j['bone'], j['left'], j['to'], j['had'], j['new'], j['off0'], j['since'], j['at'], j['off'],
                  j['raw'], j['out']))
        if len(seen) == 8:
            break


def sides(tracks):
    a = np.concatenate(tracks)
    at, off, raw, out, over = a[:, 1:].T
    for name, v in (('stretch', -over[over < -0.1]), ('bend', over[over > 0.1])):
        print('  past the limit to %-7s in %5d updates, over 5 degrees %4d, 20: %4d, most %.1f' % (
            name, len(v), (v > 5).sum(), (v > 20).sum(), v.max() if len(v) else 0.0))
    hit = (np.abs(over) > 0.1) & (at >= LOW) & (at <= HIGH)
    turned = np.abs(at + off - raw) > 180.0
    right = np.abs(out - np.where(over < 0.0, LOW, HIGH)) < 0.05
    print('  went out at the limit it went through in %d of %d; bent or stretched more than half a turn %d, of them '
          'right %d' % ((hit & right).sum(), hit.sum(), (hit & turned).sum(), (hit & turned & right).sum()))


def held(tracks):
    lengths, straight, sharp = [], [], {'recordings alone': [], 'reaching a limit': [], 'leaving it': []}

    def spans(mask):
        edge = np.flatnonzero(np.diff(np.concatenate(([0], mask.astype(int), [0]))))
        return edge[::2], edge[1::2]

    for a in tracks:
        up, at, off, raw, out = a[:, :5].T
        if len(up) < 3:
            continue
        hold = np.abs((raw - out + 180.0) % 360.0 - 180.0) > 0.05
        kink = np.zeros(len(up))
        kink[1:-1] = np.abs(out[2:] - 2.0 * out[1:-1] + out[:-2])
        whole = np.zeros(len(up), bool)
        whole[1:-1] = (np.diff(up)[1:] == 1) & (np.diff(up)[:-1] == 1)
        still = np.abs(off) < 0.01
        alone = whole.copy()
        alone[1:-1] &= still[2:] & still[1:-1] & still[:-2]
        first, end = spans(hold)
        lengths += (end - first).tolist()
        sharp['recordings alone'].append(kink[alone])
        sharp['reaching a limit'].append(kink[first][whole[first]])
        sharp['leaving it'].append(kink[end - 1][whole[end - 1]])
        first, end = spans((out < -3.0) & (at > 45.0))
        straight += (end - first).tolist()
    n, s = np.array(lengths), np.array(straight)
    if len(n) == 0:
        print('  never held')
        return
    print('  held %d times, %d updates, median %d, longest %.2f s; straight at the limit where the frame bends the '
          'elbow over 45 degrees %d times, over 0.1 s %d, longest %.2f s' % (
              len(n), n.sum(), np.median(n), n.max() / 60.0, len(s), (s > 6).sum(), s.max() / 60.0))
    for name, v in sharp.items():
        v = np.concatenate(v)
        print('  %-17s the turn of an elbow changes from update to update by 99 %% %.2f, most %.2f degrees; over 8 in '
              '%d of %d' % (name, np.percentile(v, 99), v.max(), (v > 8).sum(), len(v)))


for folder in sys.argv[1:]:
    print(folder)
    n, hops, runs = read(folder)
    causes(n, hops)
    sides(runs)
    held(runs)
