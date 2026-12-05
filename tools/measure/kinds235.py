#!/usr/bin/env python3
"""kinds235.py old new group...: the pose check and the jolts of two variants by the kind of run, round 235.

Reads out/res/<variant>/human202.<group>.jsonl and stance202.<group>.jsonl of both, see check202.sh, and prints for
each kind of run, steady or leaving its stance, walking or running at most, ahead, to the side or back, facing where it
goes or not, out of a clip or a made stance: in how many runs a joint lies more than 20 and 10 degrees past its limits
and bones more than 100 mm in each other, for the figure of the library and the one in its stance, and how a shin of
each jolts. Then which bones lie deeper in each other than before, and for every stance how far a joint lies past its
limits while the figure still stands as it was made, with how far its foot is turned out.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from human234 import ALL  # noqa: E402

OUT = os.environ.get('NB_MEASURE_OUT', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out'))


def load(variant, table, groups):
    runs = []
    for g in groups:
        for line in open(os.path.join(OUT, 'res', variant, '%s202.%s.jsonl' % (table, g)), encoding='utf-8'):
            r = json.loads(line)
            r['group'] = g
            runs.append(r)
    return runs


def kind(r):
    w = r['walk'].split(':')
    top = max(float(w[0]), float(w[3]) if len(w) > 3 else 0.0)
    a = abs(float(w[1]))
    way = 'ahead' if a <= 60 else ('side' if a <= 120 else 'back')
    return '%s %s %-5s%s %s' % ('leave ' if len(w) > 3 else 'steady', 'run ' if top > 2.0 else 'walk', way,
                                ' facing' if w[2] == '1' else '', 'made' if r['stance'] != '0:0:0:0:0:0:0:0' else 'clip')


def mean(values):
    return sum(values) / len(values)


def main():
    old, new, groups = sys.argv[1], sys.argv[2], sys.argv[3:]
    a, b = load(old, 'human', groups), load(new, 'human', groups)
    ja, jb = load(old, 'stance', groups), load(new, 'stance', groups)
    kinds = {}
    for u, v, x, y in zip(a, b, ja, jb):
        assert (u['stance'], u['walk']) == (v['stance'], v['walk']) == (x['stance'], x['walk']) == (y['stance'], y['walk'])
        kinds.setdefault(kind(u), []).append((u, v, x, y))
    for who, key in (('lib', 'shinJoltRef'), ('fig', 'shinJolt')):
        print(who)
        for k in sorted(kinds):
            p = kinds[k]
            count = lambda i, f: sum(f(r[i]) for r in p)  # noqa: E731
            print('  %-32s %5d runs  past 20: %5d -> %5d  10: %5d -> %5d  most %5.1f -> %5.1f  deep 100 mm: %5d -> %5d  '
                  'shin %5.2f -> %5.2f mm, over 50: %3d -> %3d' % (
                      k, len(p), count(0, lambda r: max(r[who]['past']) > 20), count(1, lambda r: max(r[who]['past']) > 20),
                      count(0, lambda r: max(r[who]['past']) > 10), count(1, lambda r: max(r[who]['past']) > 10),
                      max(max(r[0][who]['past']) for r in p), max(max(r[1][who]['past']) for r in p),
                      count(0, lambda r: r[who]['deep'] > 100), count(1, lambda r: r[who]['deep'] > 100),
                      mean([r[2][key] for r in p]), mean([r[3][key] for r in p]),
                      count(2, lambda r: r[key] > 50), count(3, lambda r: r[key] > 50)))
        pairs = {}
        for u, v in zip(a, b):
            if v[who]['deep'] > u[who]['deep'] + 5.0:
                name = ' and '.join(sorted(ALL[i].split()[0] for i in v[who]['deepPair']))
                n, most = pairs.get(name, (0, 0.0))
                pairs[name] = (n + 1, max(most, v[who]['deep']))
        print('  more than 5 mm deeper than before: ' + (', '.join(
            '%s %d (to %.0f mm)' % (k, n, most) for k, (n, most) in sorted(pairs.items(), key=lambda x: -x[1][0])) or 'none'))
    stands = {}
    for r in a:
        stands.setdefault(r['stance'], max(r['fig']['stand']))
    wide = [s for s in stands if float(s.split(':')[3]) >= 61.0]
    print('standing as made: %d stances, %d with a foot turned out 61 degrees or more, %d of those more than a degree past '
          'a limit; of the others %d' % (len(stands), len(wide), sum(stands[s] > 1.0 for s in wide),
                                         sum(stands[s] > 1.0 for s in stands if s not in wide)))
    for s, past in sorted(stands.items(), key=lambda x: -x[1]):
        if past > 1.0:
            print('  %-34s %5.1f degrees' % (s, past))


if __name__ == '__main__':
    main()
