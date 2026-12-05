#!/usr/bin/env python3
"""stance236.py group... -- variant...: the figure in its stance, one line a variant, round 236.

Reads out/res/<variant>/human202.<group>.jsonl and stance202.<group>.jsonl, see check202.sh, and prints over the runs
of the groups, for each variant: in how many runs a joint lies more than 20, 10 and 5 degrees past its limits and the
most, in how many bones lie more than 100 and 50 mm in each other, how a shin and the pelvis jolt in the mean and at
most, how far a sole gets under the floor, and how far the pelvis gets below where it stands while it walks. With
WHO=lib the figure of the library. The trials of round 236, walking in a stance up to fighting speed, were compared
with it; how a run looks beside a recording of a person, see footwork235.py and FOOTDUMP in stance202.c.
"""
import json
import os
import sys

OUT = os.environ.get('NB_MEASURE_OUT', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out'))


def mean(values):
    return sum(values) / len(values)


def main():
    cut = sys.argv.index('--')
    groups, variants = sys.argv[1:cut], sys.argv[cut + 1:]
    who = os.environ.get('WHO', 'fig')
    keys = ('shinJolt', 'pelvisJolt', 'under', 'walkDip') if who == 'fig' else ('shinJoltRef', 'pelvisJoltRef', 'underRef')
    print('%-8s %5s %5s %5s %5s %6s %5s %5s | shin mean, over 50, most | pelvis mean, most | under mean, most | walk dip' % (
        'variant', 'runs', '>20', '>10', '>5', 'most', 'd100', 'd50'))
    for v in variants:
        h, s = [], []
        for g in groups:
            h += [json.loads(t) for t in open(os.path.join(OUT, 'res', v, 'human202.%s.jsonl' % g), encoding='utf-8')]
            s += [json.loads(t) for t in open(os.path.join(OUT, 'res', v, 'stance202.%s.jsonl' % g), encoding='utf-8')]
        past = [max(r[who]['past']) for r in h]
        deep = [r[who]['deep'] for r in h]
        shin, pelvis, under = ([r[k] for r in s] for k in keys[:3])
        dip = '%.1f, most %.1f' % (mean([r[keys[3]] for r in s]), max(r[keys[3]] for r in s)) if len(keys) > 3 else '-'
        print('%-8s %5d %5d %5d %5d %6.1f %5d %5d | %5.2f %4d %5.1f | %5.2f %5.1f | %4.2f %5.1f | %s' % (
            v, len(h), sum(a > 20 for a in past), sum(a > 10 for a in past), sum(a > 5 for a in past), max(past),
            sum(d > 100 for d in deep), sum(d > 50 for d in deep), mean(shin), sum(a > 50 for a in shin), max(shin),
            mean(pelvis), max(pelvis), mean(under), max(under), dip))


if __name__ == '__main__':
    main()
