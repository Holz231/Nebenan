"""hinge_npz.py npz_dir...: the elbows and knees of the motions export_gait.py writes of recordings of the library
(qpos, the angles of the model at 30 frames a second), per folder: per hinge the lowest and the highest angle and in
how many frames it lies past its range to either end, by more than 0.0001 rad, what rounding adds, and by more than 1,
5 and 20 degrees; and in how many frames any of them does. The ranges are those of nebenan_humanoid.xml. Needs numpy;
python -I.

21 December 2026, the 360 motions Training 8d plays after its banks, 648 360 frames (rest_offsets.sh, then
export_gait.py). The library before it held its hinges (69bcbe8): an elbow stretched past its range in 6290 frames
(0.970 %), the left by more than 20 degrees in 304 and the right in 371, as low as -179.5 degrees; bent past it the left
in 138 and the right in 7177; a knee stretched past its range in 1. The first hold, at the half angles the library keeps
(dd06b2b): an elbow stretched past its range in 6157 frames, none by 1 degree, the lowest -5.064 where the range ends at
-4.985. The hold by the angle the joint reads (8832818): none, the lowest -4.985; the right elbow bent past its range in
6687 frames, by up to 3.9 degrees, as far as the frames of its bank are; no knee past.
See "Scharniere nach einem Sprung der Bank" in docs/Roadmap.md."""
import glob
import os
import sys

import numpy as np

# the hinges of the model and their ranges in radians, see nebenan_humanoid.xml
RANGES = {'forearm_left': (-0.087, 2.53), 'forearm_right': (-0.087, 2.53),
          'shin_left': (-2.79, 0.087), 'shin_right': (-2.79, 0.087)}
STEPS = (1.0e-4, np.radians(1.0), np.radians(5.0), np.radians(20.0))


def count(folder):
    frames = 0
    rows = {name: {'low': np.zeros(len(STEPS), dtype=int), 'high': np.zeros(len(STEPS), dtype=int), 'least': 0.0,
                   'most': 0.0} for name in RANGES}
    any_low = any_high = 0
    for path in sorted(glob.glob(os.path.join(folder, '*.npz'))):
        d = np.load(path)
        names = [str(j) for j in d['joints']]
        q = d['qpos'][:, 7:]
        frames += len(q)
        low = np.zeros(len(q), dtype=bool)
        high = np.zeros(len(q), dtype=bool)
        for name, (lower, upper) in RANGES.items():
            a = q[:, names.index(name)]
            r = rows[name]
            r['least'] = min(r['least'], float(a.min()))
            r['most'] = max(r['most'], float(a.max()))
            for k, by in enumerate(STEPS):
                r['low'][k] += int((lower - a > by).sum())
                r['high'][k] += int((a - upper > by).sum())
            low |= lower - a > STEPS[0]
            high |= a - upper > STEPS[0]
        any_low += int(low.sum())
        any_high += int(high.sum())
    return frames, rows, any_low, any_high


def main():
    for folder in sys.argv[1:]:
        frames, rows, any_low, any_high = count(folder)
        print('%s: %d frames; a hinge below its range in %d (%.3f %%), above it in %d (%.3f %%)' % (
            folder, frames, any_low, 100.0 * any_low / max(frames, 1), any_high, 100.0 * any_high / max(frames, 1)))
        for name, r in rows.items():
            print('  %-14s %8.3f to %8.3f degrees; below its range in %6d frames, by more than 1 degree in %6d, 5 in '
                  '%6d, 20 in %5d; above it in %6d, %6d, %6d, %5d' % (
                      (name, np.degrees(r['least']), np.degrees(r['most'])) + tuple(r['low']) + tuple(r['high'])))


if __name__ == '__main__':
    main()
