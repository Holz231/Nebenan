"""survey_motions.py file.npz ...: what motions of export_motion.py or export_100style.py hold, as a plan of a steering
over recorded clips needs to know, one line each: how long, how fast the root goes over the ground (10th, 50th and
90th percentile, m/s), the share of the time it stands (slower than 0.15 m/s), how often it stops for more than 0.3 s,
how fast it turns where it moves (median and 95th percentile, rad/s), how far its way lies from where it faces where it
moves (median, degrees: 0 ahead, 90 to the side, 180 back), and how far it turns over the whole motion (degrees). The
way is smoothed over 9 frames. Where the figure faces is the axis of the root on the ground that lines up best with
its way in the first motion whose name ends in _FW, else its x axis. Reads the files only, with numpy and
allow_pickle=False. Run with python3 -I."""
import os
import sys

import numpy as np


def smooth(x, k):
    w = np.ones(k) / k
    return np.array([np.convolve(x[:, i], w, mode='same') for i in range(x.shape[1])]).T


def facing_axes(rotation):
    return {'x': rotation[:, :2, 0], 'y': rotation[:, :2, 1], '-x': -rotation[:, :2, 0], '-y': -rotation[:, :2, 1]}


def main():
    files = sys.argv[1:]
    if not files:
        sys.exit('survey_motions.py file.npz ...')
    pick = 'x'
    forward = [f for f in files if f.endswith('_FW.npz')]
    if forward:
        d = np.load(forward[0], allow_pickle=False)
        v = np.gradient(smooth(d['root_pos'][:, :2], 9), axis=0)
        axes = facing_axes(d['local_rot'][:, 0])
        pick = max(axes, key=lambda a: np.mean(np.sum(axes[a] * v, 1)))
    print('%-22s %6s %5s %5s %5s %6s %5s %6s %6s %5s %7s' % ('motion', 'len s', 'v10', 'v50', 'v90', 'stand', 'stops',
                                                            'turn50', 'turn95', 'way', 'turned'))
    for f in files:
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
        print('%-22s %6.1f %5.2f %5.2f %5.2f %6.2f %5d %6.2f %6.2f %5.0f %7.0f' % (
            os.path.basename(f)[:-4], len(speed) / fps, np.percentile(speed, 10), np.median(speed),
            np.percentile(speed, 90), stands.mean(), stops, np.median(turn[moving]) if moving.any() else 0.0,
            np.percentile(turn, 95), np.median(way[moving]) if moving.any() else 0.0, np.degrees(yaw[-1] - yaw[0])))


if __name__ == '__main__':
    main()
