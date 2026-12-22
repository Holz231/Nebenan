"""elbow_ends.py dump_dir: the elbows of banks at both ends of their range: per set of banks, in how many frames an
elbow stretches past its limit at all (0.087 rad past straight, 5 degrees) and in how many it bends past its limit to
bend (2.53 rad, 145 degrees), by how much at most and in how many by more than 5 degrees, and the lowest and the highest
angle of the set. Reads the lines of joint_dump.c as elbow_past.py does, one file a bank, <set>_<bank>.tsv, the set
getup, cmu, crowd or style. python3 -I, no packages.

21 December 2026, the data of 8d as a3867f6 wrote them, before nbHumanoidElbowsWithin: an elbow stretches past its
limit in 31 176 of the 704 335 frames of the 36 styles (4.43 %; 5467 elbows by more than 5 degrees, by 23.5 at most)
and in 118 of the 3920 frames of the bank to get up (3.01 %, by 13.2 at most), in none of the 249 909 of CrowdDNA, whose
lowest angle is -2.1 degrees; it bends past its limit to bend in 2064 frames of the styles (0.29 %, by 5.8 degrees at
most, by more than 5 in 11) and in 33 of CrowdDNA (0.013 %, by 3.4 at most), in none of CMU. With the elbows turned back
in the conversion, the banks written the same day: no elbow stretches past its limit in any frame of the styles or of
the bank to get up, the lowest angle is -5.0 degrees; those bent past their limit to bend are the same 2064,
until the 22nd, see elbow_bent.py.
See "Überstreckte Ellbogen" in docs/Roadmap.md."""
import glob
import math
import os
import sys
from collections import defaultdict

# the forearms, and the range of the elbow as nbMakeHumanoidBones gives it, in degrees
FOREARMS = (8, 11)
LOWER, UPPER = math.degrees(-0.087), math.degrees(2.53)


def main():
    sets = defaultdict(list)
    for path in sorted(glob.glob(os.path.join(sys.argv[1], '*.tsv'))):
        sets[os.path.basename(path).split('_')[0]].append(path)
    for name in ('getup', 'cmu', 'crowd', 'style'):
        frames, lowest, highest = 0, 0.0, 0.0
        past = {'stretched': [], 'bent': []}
        seen = {'stretched': set(), 'bent': set()}
        for path in sets[name]:
            with open(path) as f:
                for line in f:
                    c = line.split('\t')
                    bone = int(c[5])
                    if bone not in FOREARMS:
                        continue
                    frames += bone == FOREARMS[0]
                    angle = float(c[8])
                    lowest, highest = min(lowest, angle), max(highest, angle)
                    for end, by in (('stretched', LOWER - angle), ('bent', angle - UPPER)):
                        if by > 0.0:
                            past[end].append(by)
                            seen[end].add((c[0], c[1], c[2]))
        if not frames:
            continue
        print('%s: %d frames, the angle of an elbow from %.1f to %.1f degrees' % (name, frames, lowest, highest))
        for end in ('stretched', 'bent'):
            v = past[end]
            print('  %s past its limit: %d elbows in %d frames (%.3f %%), by %.1f degrees at most, by more than 5 '
                  'in %d' % (end, len(v), len(seen[end]), 100.0 * len(seen[end]) / frames, max(v, default=0.0),
                             sum(1 for by in v if by > 5.0)))


if __name__ == '__main__':
    main()
