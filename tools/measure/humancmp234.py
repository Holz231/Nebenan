#!/usr/bin/env python3
"""humancmp234.py old new [fig|lib] group...: the pose check of two variants run for run, round 234.

Reads out/res/<variant>/human202.<group>.jsonl of both, written by HUMAN=1 check202.sh, see human234.h, and compares
every run: how far its worst joint lies past its limits and how deep its bones lie in each other. It counts the runs
where the new variant is worse, a joint more than a degree farther past or bones more than 5 mm deeper, and where it
is better, lists the worst of them, and gives the sums both have. It exits with 1 if a run got worse: the guard of a
rule that changes the pose, no known run in which a joint lies farther past its limits or bones deeper in each other
than before.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from human234 import ALL, BONES, load, meaning  # noqa: E402


def main():
    old, new = sys.argv[1], sys.argv[2]
    who = 'fig'
    groups = sys.argv[3:]
    if groups and groups[0] in ('fig', 'lib'):
        who = groups[0]
        groups = groups[1:]
    a, b = load(old, groups), load(new, groups)
    assert len(a) == len(b), 'the variants have run other runs'
    worse, better, deeper, shallower = [], 0, [], 0
    for u, v in zip(a, b):
        assert (u['group'], u['stance'], u['walk']) == (v['group'], v['stance'], v['walk'])
        pu, pv = max(u[who]['past']), max(v[who]['past'])
        du, dv = u[who]['deep'], v[who]['deep']
        if pv > pu + 1.0:
            worse.append((pv - pu, pu, pv, v))
        better += pu > pv + 1.0
        if dv > du + 5.0:
            deeper.append((dv - du, du, dv, v))
        shallower += du > dv + 5.0
    print('%s against %s, %s: %d runs of %d groups' % (new, old, who, len(a), len(groups)))
    for name, x in (('before', a), ('now', b)):
        past = [max(r[who]['past']) for r in x]
        deep = [r[who]['deep'] for r in x]
        print('  %-6s a joint more than 5 degrees past its limits in %5d runs, 10 in %5d, 20 in %5d, the most %5.1f; bones '
              'deeper than 20 mm in %5d runs, 50 in %5d, 100 in %5d, the most %3.0f mm' % (
                  name, sum(p > 5 for p in past), sum(p > 10 for p in past), sum(p > 20 for p in past), max(past),
                  sum(d > 20 for d in deep), sum(d > 50 for d in deep), sum(d > 100 for d in deep), max(deep)))
    print('  a joint more than a degree farther past in %d runs, less far in %d; bones more than 5 mm deeper in %d runs, less '
          'deep in %d' % (len(worse), better, len(deeper), shallower))
    for gain, before, now, r in sorted(worse, key=lambda x: -x[0])[:8]:
        i = r[who]['past'].index(max(r[who]['past']))
        print('    %-14s %-30s %-22s %5.1f -> %5.1f degrees, %s, %s' % (
            r['group'], r['stance'], r['walk'], before, now, BONES[i], meaning(BONES[i], r[who]['kind'][i])))
    for gain, before, now, r in sorted(deeper, key=lambda x: -x[0])[:8]:
        x, y = r[who]['deepPair']
        print('    %-14s %-30s %-22s %3.0f -> %3.0f mm, %s and %s' % (
            r['group'], r['stance'], r['walk'], before, now, ALL[x], ALL[y]))
    sys.exit(1 if worse or deeper else 0)


if __name__ == '__main__':
    main()
