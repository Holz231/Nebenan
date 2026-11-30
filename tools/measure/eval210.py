"""eval210.py table...: the rule docs/Regeln/RULE210b.txt on tables of play210 (fresh): per table Z1, Z2, S1, S2, S3."""
import re
import sys

held = True
for path in sys.argv[1:]:
    lines = open(path).read().strip().split('\n')
    j0 = float(re.search(r'jolt ([0-9.]+) mm', lines[0]).group(1))
    p0 = float(re.search(r'pelvis ([0-9.]+) m', lines[0]).group(1))
    print(lines[0])
    for line in lines[1:]:
        v = [float(x) for x in re.findall(r'-?[0-9]+\.?[0-9]*', line)]
        vx, vz, mean, most, near, far, left, of, after, plain = v
        speed = (vx * vx + vz * vz) ** 0.5
        slow = speed <= 2.0
        most_allowed, mean_allowed = (2.0, 1.5) if slow else (4.0, 2.0)
        checks = [('Z1' if slow else 'Z2', most <= most_allowed * j0 and mean <= mean_allowed * j0), ('S1', left == 0),
                  ('S2', far <= p0 + 0.05 + 0.12 * speed + 0.005), ('S3', after <= plain + 2.0)]
        missed = [name for name, ok in checks if not ok]
        held = held and not missed
        print('  %4.1f %4.1f: jolt %.2f J0 in the mean, %.2f J0 at most, pelvis %+.2f m (allowed %+.2f), '
              'walk after %+.1f mm: %s' %
              (vx, vz, mean / j0, most / j0, far - p0, 0.05 + 0.12 * speed, after - plain,
               'held' if not missed else 'MISSED ' + ' '.join(missed)))
print('all held' if held else 'not all held')
