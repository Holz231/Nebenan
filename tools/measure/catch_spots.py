"""catch_spots.py OUT: the runs of catch_spots.sh, the banks A against B. Per style and in all: runs, catches, runs with
one, falls, how often the error the catch looks at rose over 0.3 and over 0.4 m, the mean error, and an exact two-sided
test whether runs with a catch and falls differ more than chance would. Then every spot a catch followed: the motion
and frame the last jump of the bank before the catch went to (a jump during a catch does not count), spots within 8
frames of each other as one; per spot how many jumps of A and of B land there, in how many runs, and in how many of
those runs a catch follows within 1 s (60 updates)."""
import glob
import os
import re
import sys
from collections import defaultdict
from math import comb

NEAR, AFTER = 8, 60


def exact(a, n1, b, n2):
    """Two-sided exact test of a of n1 against b of n2 (Fisher)"""
    k = a + b
    def p(x):
        return comb(n1, x) * comb(n2, k - x) / comb(n1 + n2, k)
    p0 = p(a)
    return min(1.0, sum(p(x) for x in range(max(0, k - n2), min(k, n1) + 1) if p(x) <= p0 * (1 + 1e-9)))


def runs(out):
    for ep in sorted(glob.glob(os.path.join(out, '[ab]', '*', '*.ep'))):
        v, st = ep.split(os.sep)[-3], ep.split(os.sep)[-2]
        e3, e4, c = map(int, open(ep).read().split())
        m = re.search(r'^all .*falls\s+(\d+), error ([\d.]+) /', open(ep[:-3] + '.out').read(), re.M)
        jumps, catches = [], []
        for line in open(ep[:-3] + '.j'):
            p = line.split()
            if p[0] == 'CATCH':
                catches.append(int(p[2]))
            elif p[p.index('caught') + 1] == '0':
                jumps.append((int(p[2]), p[p.index('to') + 2], int(p[p.index('to') + 3].lstrip('+'))))
        yield v, st, ep, e3, e4, c, int(m.group(1)), float(m.group(2)), jumps, catches


def main():
    out = os.path.expanduser(sys.argv[1])
    data = list(runs(out))
    rows = defaultdict(lambda: [0, 0, 0, 0, 0, 0, 0.0])
    for v, st, _, e3, e4, c, falls, err, _, _ in data:
        for key in ((st, v), ('all', v)):
            r = rows[key]
            r[0] += 1; r[1] += c; r[2] += c > 0; r[3] += falls; r[4] += e3; r[5] += e4; r[6] += err
    for st in sorted({k[0] for k in rows}, key=lambda s: (s == 'all', s)):
        for v in 'ab':
            r = rows[(st, v)]
            if r[0]:
                print('%-11s %s %5d runs, catches %3d in %3d runs, falls %3d, error over 0.3 m %5d times, over 0.4 m %4d, '
                      'mean error %.4f m' % (st, v.upper(), r[0], r[1], r[2], r[3], r[4], r[5], r[6] / r[0]))
        a, b = rows[(st, 'a')], rows[(st, 'b')]
        if a[0] and b[0]:
            print('%-11s   runs with a catch p = %.2f, falls p = %.2f'
                  % ('', exact(a[2], a[0], b[2], b[0]), exact(a[3], a[0], b[3], b[0])))
    # the spots: the last jump not during a catch before each catch
    spots = []
    for _, _, _, _, _, _, _, _, jumps, catches in data:
        for c in catches:
            before = [j for j in jumps if j[0] <= c]
            if before:
                _, m, f = before[-1]
                if not any(s[0] == m and abs(s[1] - f) <= NEAR for s in spots):
                    spots.append((m, f))
    print('spots a catch followed (the last jump before it), %d:' % len(spots))
    for m, f in sorted(spots):
        line = '  %-16s +%-5d' % (m, f)
        for v in 'ab':
            n, rs, hit = 0, set(), set()
            for vv, _, ep, _, _, _, _, _, jumps, catches in data:
                if vv != v:
                    continue
                for u, mm, ff in jumps:
                    if mm == m and abs(ff - f) <= NEAR:
                        n += 1
                        rs.add(ep)
                        if any(u <= c <= u + AFTER for c in catches):
                            hit.add(ep)
            line += '  %s: %4d jumps in %4d runs, a catch after it in %2d' % (v.upper(), n, len(rs), len(hit))
        print(line)


if __name__ == '__main__':
    main()
