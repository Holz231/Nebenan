"""survey_motions.py [--coverage] file.npz ...: what motions of export_motion.py or export_100style.py hold, as a
steering over recorded clips needs to know (F101 in the roadmap). Reads the files only, with numpy and
allow_pickle=False. Run with python3 -I.

One line a motion: how long, how fast the root goes over the ground (10th, 50th and 90th percentile, m/s), the share of
the time it stands (slower than 0.15 m/s), how often it stops for more than 0.3 s, how fast it turns where it moves
(median and 95th percentile, rad/s), how far its way lies from where it faces where it moves (median, degrees: 0 ahead,
90 to the side, 180 back), how far it turns over the whole motion (degrees), and how far the motion takes a hinge of the
model past its range at most (degrees) and how many of the 46 hinges go more than 5 degrees past. The way is smoothed
over 9 frames. Where the figure faces is the axis of the root on the ground that lines up best with its way in the first
motion whose name ends in _FW, else its x axis.

--coverage adds how many seconds all the motions together hold of every way against the facing and every speed."""
import os
import sys

import numpy as np

WAYS = [('ahead', 0, 30), ('slant', 30, 60), ('side', 60, 120), ('slant back', 120, 150), ('back', 150, 181)]
SPEEDS = [0.15, 0.6, 1.2, 1.8, 2.5, 99.0]


def smooth(x, k):
    w = np.ones(k) / k
    return np.array([np.convolve(x[:, i], w, mode='same') for i in range(x.shape[1])]).T


def facing_axes(rotation):
    return {'x': rotation[:, :2, 0], 'y': rotation[:, :2, 1], '-x': -rotation[:, :2, 0], '-y': -rotation[:, :2, 1]}


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    coverage = '--coverage' in sys.argv[1:]
    if not args:
        sys.exit('survey_motions.py [--coverage] file.npz ...')
    pick = 'x'
    forward = [f for f in args if f.endswith('_FW.npz')]
    if forward:
        d = np.load(forward[0], allow_pickle=False)
        v = np.gradient(smooth(d['root_pos'][:, :2], 9), axis=0)
        axes = facing_axes(d['local_rot'][:, 0])
        pick = max(axes, key=lambda a: np.mean(np.sum(axes[a] * v, 1)))
    head = '%-22s %6s %5s %5s %5s %6s %5s %6s %6s %5s %7s %5s %4s' % (
        'motion', 'len s', 'v10', 'v50', 'v90', 'stand', 'stops', 'turn50', 'turn95', 'way', 'turned', 'past', '>5')
    print(head)
    table = np.zeros((len(WAYS) + 1, len(SPEEDS)))
    for f in args:
        d = np.load(f, allow_pickle=False)
        fps = int(d['fps'])
        v = np.gradient(smooth(d['root_pos'][:, :2], 9), axis=0) * fps
        speed = np.linalg.norm(v, axis=1)
        face = facing_axes(d['local_rot'][:, 0])[pick]
        face = face / np.maximum(np.linalg.norm(face, axis=1, keepdims=True), 1e-9)
        yaw = np.unwrap(np.arctan2(face[:, 1], face[:, 0]))
        turn = np.abs(np.gradient(smooth(yaw[:, None], 9)[:, 0])) * fps
        moving = speed > 0.3
        way = np.degrees(np.abs(np.arctan2(face[:, 0] * v[:, 1] - face[:, 1] * v[:, 0], np.sum(face * v, 1))))
        stands = speed < 0.15
        stops, run = 0, 0
        for s in stands:
            run = run + 1 if s else 0
            stops += run == int(0.3 * fps)
        past = np.degrees(d['past'])
        line = '%-22s %6.1f %5.2f %5.2f %5.2f %6.2f %5d %6.2f %6.2f %5.0f %7.0f %5.0f %4d' % (
            os.path.basename(f)[:-4], len(speed) / fps, np.percentile(speed, 10), np.median(speed),
            np.percentile(speed, 90), stands.mean(), stops, np.median(turn[moving]) if moving.any() else 0.0,
            np.percentile(turn, 95), np.median(way[moving]) if moving.any() else 0.0, np.degrees(yaw[-1] - yaw[0]),
            past.max(), int(np.sum(past > 5.0)))
        print(line)
        for i in range(len(speed)):
            column = int(np.searchsorted(SPEEDS, speed[i], side='right'))
            if column == 0:
                table[len(WAYS), 0] += 1.0 / fps
                continue
            row = next(r for r, w in enumerate(WAYS) if w[1] <= way[i] < w[2])
            table[row, min(column, len(SPEEDS) - 1)] += 1.0 / fps
    if coverage:
        print()
        print('seconds of every way and speed (m/s), all motions together')
        bounds = ['<0.15'] + ['%.2f-%.2f' % (SPEEDS[k - 1], SPEEDS[k]) for k in range(1, len(SPEEDS) - 1)] + \
                 ['>%.1f' % SPEEDS[-2]]
        print('%-12s' % '' + ''.join('%11s' % b for b in bounds))
        for r, w in enumerate(WAYS):
            print('%-12s' % w[0] + '%11s' % '' + ''.join('%11.0f' % table[r, c] for c in range(1, len(SPEEDS))))
        print('%-12s' % 'standing' + '%11.0f' % table[len(WAYS), 0])


if __name__ == '__main__':
    main()
