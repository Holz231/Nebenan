"""range_npz.py model.xml npz_dir...: every hinge of the model of the training against its range, in the motions
export_gait.py writes of recordings of the library (qpos at 30 frames a second). A ball joint of the library is three
hinges there, about x, y and z one after the other, each with a range of its own, a box where the library has its limits
of twist and swing. Per folder and joint: in how many frames one of its hinges lies past its range by more than
0.0001 rad, what rounding adds, and by more than 1, 5 and 20 degrees, and how far at the most. Needs numpy; python -I.

21 December 2026, the 360 motions Training 8d plays after its banks, 648 360 frames: with 6c2e708 a hinge lay past its
range in 106 645 (16.45 %), the hands most (the left in 37 946 frames, by up to 43.2 degrees), then belly and thighs;
with the library that holds its ball joints after a jump of the bank in 106 350, no joint more often. See "Kugelgelenke
nach einem Sprung der Bank" in docs/Roadmap.md."""
import glob
import os
import re
import sys
from collections import OrderedDict

import numpy as np

STEPS = (1.0e-4, np.radians(1.0), np.radians(5.0), np.radians(20.0))


def ranges(model):
    text = open(model, encoding='utf-8').read()
    out = OrderedDict()
    for m in re.finditer(r'<joint name="([a-z_]+)" type="hinge"[^>]* range="([-0-9.e]+) ([-0-9.e]+)"', text):
        out[m.group(1)] = (float(m.group(2)), float(m.group(3)))
    return out


def joint_of(name):
    return re.sub(r'_[xyz]$', '', name)


def count(folder, hinges):
    frames = 0
    joints = OrderedDict((joint_of(n), None) for n in hinges)
    rows = {j: {'past': np.zeros(len(STEPS), dtype=int), 'most': 0.0} for j in joints}
    any_past = 0
    for path in sorted(glob.glob(os.path.join(folder, '*.npz'))):
        d = np.load(path)
        names = [str(j) for j in d['joints']]
        q = d['qpos'][:, 7:]
        frames += len(q)
        past_any = np.zeros(len(q), dtype=bool)
        by_joint = {j: np.zeros(len(q)) for j in joints}
        for name, (lower, upper) in hinges.items():
            a = q[:, names.index(name)]
            past = np.maximum(lower - a, a - upper)
            j = joint_of(name)
            by_joint[j] = np.maximum(by_joint[j], past)
        for j, past in by_joint.items():
            r = rows[j]
            for k, step in enumerate(STEPS):
                r['past'][k] += int((past > step).sum())
            r['most'] = max(r['most'], float(past.max()))
            past_any |= past > STEPS[0]
        any_past += int(past_any.sum())
    return frames, rows, any_past


def main():
    hinges = ranges(sys.argv[1])
    for folder in sys.argv[2:]:
        frames, rows, any_past = count(folder, hinges)
        print('%s: %d frames; a hinge past its range in %d (%.3f %%)' % (
            folder, frames, any_past, 100.0 * any_past / max(frames, 1)))
        for j, r in rows.items():
            print('  %-16s past in %6d frames, by more than 1 degree in %6d, 5 in %6d, 20 in %5d; at most %7.2f '
                  'degrees' % ((j,) + tuple(r['past']) + (np.degrees(r['most']),)))


if __name__ == '__main__':
    main()
