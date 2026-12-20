"""hand_steps.py now_dir other_dir...: how the hands and the root of the motions of other_dir, as export_motion.py
writes them, move against those of now_dir, frame by frame, for "Hände beim Aufstützen" in docs/Roadmap.md: the turn a
hand was given, how much that turn changes in a frame, how fast the hands turn against their forearms, and how far the
root moves up or down in a frame. Give now_dir first as well to have its own line. Run with the Python of ProtoMotions
and -I from anywhere on the directories hand_flat.py writes.

20 December 2026, the 15 motions of CMU, 4700 hands and frames, now flat within point pointin of hand_flat.py: hands
turned in 0, 472, 472, 4698 and 4696; the turn changes in a frame by more than 10 degrees in 0, 4, 4, 17 and 7, at most
by 19.4 flat and within (140_03_1 frame 35), 20.7 and 34.5; a hand turns in a frame by more than 10 degrees in 162,
176, 176, 239 and 212 of 4670, by more than 30 in 2, 2, 2, 11 and 8, at most by 36.8, 36.8, 36.8, 81.0 and 50.1; the
root moves up or down in a frame by more than 20 mm in 189, 204, 202, 189 and 184 frames, by 109 mm at most in all."""
import glob
import os
import sys

import numpy as np

HANDS = (9, 12)
UP_AXIS = 2  # export_motion.turn puts the up of the library, y, on z


def angle(a, b):
    """The angle between two stacks of rotation matrices, in degrees"""
    t = np.einsum('...ij,...ij->...', a, b)
    return np.degrees(np.arccos(np.clip(0.5 * (t - 1.0), -1.0, 1.0)))


base = sys.argv[1]
for other in sys.argv[1:]:
    given, change, speed, speed0, up, up0, names = [], [], [], [], [], [], []
    worst = (0.0, '')
    for path in sorted(glob.glob(os.path.join(base, '*.npz'))):
        a, b = np.load(path), np.load(os.path.join(other, os.path.basename(path)))
        ra, rb = a['local_rot'][:, HANDS], b['local_rot'][:, HANDS]
        c = angle(ra, rb)
        given += list(c.ravel())
        step = np.abs(np.diff(c, axis=0))
        change += list(step.ravel())
        if step.size and step.max() > worst[0]:
            worst = (float(step.max()),
                     '%s frame %d' % (os.path.basename(path)[:-4], int(np.argmax(step.max(axis=1))) + 1))
        speed += list(angle(rb[:-1], rb[1:]).ravel())
        speed0 += list(angle(ra[:-1], ra[1:]).ravel())
        axis = UP_AXIS
        assert np.ptp((a['root_pos'] - b['root_pos'])[:, [i for i in range(3) if i != axis]]) == 0.0
        up += list(np.abs(np.diff(b['root_pos'][:, axis])))
        up0 += list(np.abs(np.diff(a['root_pos'][:, axis])))
        for k in range(len(ra)):
            if not np.array_equal(a['local_rot'][k][[i for i in range(19) if i not in HANDS]],
                                  b['local_rot'][k][[i for i in range(19) if i not in HANDS]]):
                names.append(os.path.basename(path))
                break
    given, change, speed, speed0, up, up0 = map(np.array, (given, change, speed, speed0, up, up0))
    print('%s: hands turned by more than 0.1 degrees in %d of %d hands and frames, by %.0f in the median of those, '
          '%.0f at most; that turn changes in a frame by %.1f degrees in the median of the frames it changes in, more '
          'than 5 in %d, more than 10 in %d, more than 20 in %d, at most %.1f (%s)' % (
              os.path.basename(other), int(np.sum(given > 0.1)), len(given),
              np.median(given[given > 0.1]) if np.any(given > 0.1) else 0.0, given.max(),
              np.median(change[change > 0.01]) if np.any(change > 0.01) else 0.0, int(np.sum(change > 5.0)),
              int(np.sum(change > 10.0)), int(np.sum(change > 20.0)), change.max(), worst[1]))
    print('   a hand turns in a frame by more than 10 degrees in %d hands and frames (%d in %s), more than 20 in %d '
          '(%d), more than 30 in %d (%d), at most %.1f (%.1f); the root moves up or down in a frame by more than 20 mm '
          'in %d frames (%d), more than 40 in %d (%d), at most %.0f mm (%.0f); bones other than the hands differ in %d '
          'motions' % (int(np.sum(speed > 10.0)), int(np.sum(speed0 > 10.0)), os.path.basename(base),
                       int(np.sum(speed > 20.0)), int(np.sum(speed0 > 20.0)), int(np.sum(speed > 30.0)),
                       int(np.sum(speed0 > 30.0)), speed.max(), speed0.max(), int(np.sum(up > 0.02)),
                       int(np.sum(up0 > 0.02)), int(np.sum(up > 0.04)), int(np.sum(up0 > 0.04)), 1000 * up.max(),
                       1000 * up0.max(), len(names)))
