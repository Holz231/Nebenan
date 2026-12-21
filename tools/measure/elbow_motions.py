"""elbow_motions.py file.pt [before.pt]: the elbows of a motion file of ProtoMotions as training8.sh lays it, per kind
of motion (the folder it was packed from): in how many frames the hinge of an elbow lies past its range to stretch
(-0.087 rad) and past its range to bend (2.53 rad), by more than 0.0001 rad, what rounding adds, and by more than 1, 5,
20 and 90 degrees, and the lowest and the highest angle. With a second file the same for it. Needs the torch of
ProtoMotions; python -I.

21 December 2026, the data of 8d before and after nbHumanoidElbowsUnstretch (~/nebenan_t8d_7a7ca59.pt and
~/nebenan_t8d.pt). Of the 1 293 316 frames of the styles an elbow lay past its range to stretch in 64 766 (5.01 %), now
in none, the lowest angle -4.98 degrees; of the 4700 of CMU in 118 (2.51 %), now in none; of the 501 886 of CrowdDNA in
none either way. Of the 1 426 320 frames of the motions the library plays after the banks in 125 294 (8.78 %), now in
13 900 (0.97 %): by more than 5 degrees in 3978 instead of 35 852, by more than 20 in 1540 instead of 1614, by more
than 90 in 124 either way; and bent past the range in 16 270 (1.14 %), by more than 20 degrees in 206. The frames of
the banks hold no elbow past its range to stretch any more, so those arise on the way from the bank to the packed
motion; where, is not measured.
See "Überstreckte Ellbogen" in docs/Roadmap.md."""
import os
import sys

import torch

# the hinges of the elbows among the 46 of the model, see nebenan_humanoid.xml, and their range
ELBOWS = (21, 28)
LOWER, UPPER, SLACK = -0.087, 2.53, 1.0e-4
STEPS = (1.0, 5.0, 20.0, 90.0)
DEGREE = 57.29578


def kind_of(name):
    """The kind of a motion from the folder training8.sh packed it from, <kind>_motions"""
    folder = os.path.basename(os.path.dirname(str(name)))
    return folder[:-len('_motions')] if folder.endswith('_motions') else 'all'


def count(path):
    d = torch.load(path, weights_only=False, map_location='cpu', mmap=True)
    starts = [int(s) for s in d['length_starts'].tolist()]
    frames = [int(n) for n in d['motion_num_frames'].tolist()]
    out = {}
    for start, n, name in zip(starts, frames, d['motion_files']):
        a = d['dps'][start:start + n][:, list(ELBOWS)].double()
        low = (LOWER - a).max(dim=1).values
        high = (a - UPPER).max(dim=1).values
        r = out.setdefault(kind_of(name), {'frames': 0, 'low': [0] * 5, 'high': [0] * 5, 'least': 0.0, 'most': 0.0})
        r['frames'] += n
        for i, by in enumerate((SLACK,) + tuple(s / DEGREE for s in STEPS)):
            r['low'][i] += int((low > by).sum())
            r['high'][i] += int((high > by).sum())
        r['least'] = min(r['least'], float(a.min()))
        r['most'] = max(r['most'], float(a.max()))
    return out


def main():
    for path in sys.argv[1:3]:
        print(path)
        for kind, r in sorted(count(path).items()):
            n = r['frames']
            for end, key, edge in (('stretched', 'low', r['least']), ('bent', 'high', r['most'])):
                v = r[key]
                print('  %-6s %8d frames; an elbow %-9s past its range in %6d (%.3f %%), by more than 1 degree in %6d, '
                      '5 in %6d, 20 in %5d, 90 in %4d; farthest angle %.2f degrees' % (
                          kind, n, end, v[0], 100.0 * v[0] / n, v[1], v[2], v[3], v[4], edge * DEGREE))


if __name__ == '__main__':
    main()
