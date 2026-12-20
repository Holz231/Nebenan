"""getup_pairs.py a.out b.out [a.out b.out ...]: getting up after the bank without a network, two outputs of
nebenan_match_check ... getup with the same seed against each other, fall by fall: how many figures stood up, how many
falls take another number of frames until the figure stands, sooner or later, and over all pairs the mean with its
standard error and a sign test. Reads the outputs only; python3 -I, no packages.

20 December 2026, the wrist bent back 90 degrees instead of 70 in the measuring copy (limits_wider.patch,
NB_LIM_HAND_BACK=90), seeds 9151 and 9152, 48 falls each: 96 of 96 stood up either way; 28 falls take another number
of frames, 17 sooner and 11 later, 6.9 frames sooner in the mean (standard error 4.8), sign test p = 0.34. With the
bank to get up converted at 90 degrees too: 30 falls, 18 sooner and 12 later, 6.8 frames sooner (4.9), p = 0.36."""
import math
import re
import sys


def falls(path):
    """Per fall of an output its number, the frames until the figure stands or the run ends, and whether it stood up"""
    out = []
    for line in open(path):
        m = re.search(r'_(\d+)\.bin.*?(\d+) frames, the pelvis', line)
        if m:
            out.append((int(m.group(1)), int(m.group(2)), 'stood up' in line))
    return out


if len(sys.argv) < 3 or len(sys.argv) % 2 != 1:
    sys.exit(__doc__)
deltas = []
for a_path, b_path in zip(sys.argv[1::2], sys.argv[2::2]):
    a, b = falls(a_path), falls(b_path)
    if not a or len(a) != len(b) or [x[0] for x in a] != [x[0] for x in b]:
        sys.exit('%s and %s are not the same falls' % (a_path, b_path))
    ds = [y[1] - x[1] for x, y in zip(a, b)]
    deltas += ds
    print('%s against %s: stood up %d and %d of %d; %d falls take another number of frames, sooner in %d, later in %d, '
          'by %+d to %+d frames, mean %.1f and %.1f frames' % (
              b_path, a_path, sum(x[2] for x in b), sum(x[2] for x in a), len(a), sum(x != 0 for x in ds),
              sum(x < 0 for x in ds), sum(x > 0 for x in ds), min(ds), max(ds), sum(y[1] for y in b) / len(b),
              sum(x[1] for x in a) / len(a)))
n = sum(x != 0 for x in deltas)
later = sum(x > 0 for x in deltas)
tail = sum(math.comb(n, i) for i in range(0, min(later, n - later) + 1)) / 2.0 ** n
mean = sum(deltas) / len(deltas)
error = (sum((x - mean) ** 2 for x in deltas) / max(len(deltas) - 1, 1) / len(deltas)) ** 0.5
print('all %d falls: %+.1f frames in the mean (standard error %.1f), later in %d and sooner in %d of the %d that '
      'differ, sign test p = %.2f' % (len(deltas), mean, error, later, n - later, n, min(1.0, 2.0 * tail)))
