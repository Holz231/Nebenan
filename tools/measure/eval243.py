#!/usr/bin/env python3
"""eval243.py [--lines=O1,T1,...] old new group...: the rule of round 243, docs/Regeln/RULE243.txt, over the runs of the
groups.

Reads out/res/<variant>/human202.<group>.jsonl (HUMAN=1 check202.sh, the pose check of the library every update) and
out/res/<variant>/stance202.<group>.jsonl (check202.sh) of both variants, as eval241.py does. The groups run a figure
whose stance is its idle clip only and that walks and runs after clips of its gait (fig) beside the figure of the
library (lib). The lines: O1 in how many runs a joint of trunk, head and arms of fig lies more than a degree past its
limits and how far at most, T1 how far its pelvis is turned against its chest, G1 whether its pelvis, legs and feet are
the same in every run, H1 how its hands jolt beside before and beside those of lib, D1 how deep its bones get into each
other beside before, S1 whether lib is the same in every row. With --lines only those lines are judged, the others are
shown. It exits with 1 if a judged line fails.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from human234 import BONES  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.environ.get('NB_MEASURE_OUT', os.path.join(HERE, 'out'))
UPPER = range(BONES.index('belly'), BONES.index('thigh left'))
LEGS = range(BONES.index('thigh left'), len(BONES))
# what the upper body moves: the hands and the head beside their clip
MOVED = ('hand', 'head')
failed = []
judged = None


def load(variant, table, groups):
    runs = []
    for g in groups:
        for line in open(os.path.join(OUT, 'res', variant, '%s202.%s.jsonl' % (table, g)), encoding='utf-8'):
            r = json.loads(line)
            r['group'] = g
            runs.append(r)
    return runs


def line(name, holds, text):
    if judged is not None and name not in judged:
        print('%-3s %-5s %s' % (name, 'shown', text))
        return
    print('%-3s %-5s %s' % (name, 'holds' if holds else 'FAILS', text))
    if not holds:
        failed.append(name)


def mean(values):
    return sum(values) / len(values)


def past(figure, bones):
    """The most the bones lie past the limits of their joints, in degrees"""
    return max(figure['past'][i] for i in bones)


def same_below(p, q):
    """Whether pelvis, legs and feet of a run are the same in both tables of it: every column of the table of jolts but
    those of hands and head, and the legs in the table of the pose check"""
    (u, x), (v, y) = p, q
    jolts = all(x[k] == y[k] for k in x if not k.startswith(MOVED))
    legs = all(u['fig'][k] == v['fig'][k] for k in ('legs', 'apart', 'grounded', 'airborne', 'goes'))
    return jolts and legs and all(u['fig'][k][i] == v['fig'][k][i] for k in ('past', 'stand') for i in LEGS)


def main():
    global judged
    args = sys.argv[1:]
    if args and args[0].startswith('--lines='):
        judged = args.pop(0)[len('--lines='):].split(',')
    old, new, groups = args[0], args[1], args[2:]
    a, b = load(old, 'human', groups), load(new, 'human', groups)
    ja, jb = load(old, 'stance', groups), load(new, 'stance', groups)
    assert len(a) == len(b) == len(ja) == len(jb), 'the variants have run other runs'
    for u, v, x, y in zip(a, b, ja, jb):
        assert (u['stance'], u['walk']) == (v['stance'], v['walk']) == (x['stance'], x['walk']) == (y['stance'], y['walk'])
    n = len(a)
    print('%s against %s: %d runs of %d groups' % (new, old, n, len(groups)))

    before = sum(past(r['fig'], UPPER) > 1.0 for r in a)
    now = sum(past(r['fig'], UPPER) > 1.0 for r in b)
    most, mostBefore = max(past(r['fig'], UPPER) for r in b), max(past(r['fig'], UPPER) for r in a)
    line('O1', now == 0 and most <= 0.5 and before >= 3,
         'a joint of trunk, head and arms more than a degree past its limits in %d of %d runs, before %d; the most %.1f '
         'degrees, before %.1f; in no run and 0.5 degrees at most, before in at least 3' % (now, n, before, most, mostBefore))
    tx, ty = max(r['fig']['twist'] for r in a), max(r['fig']['twist'] for r in b)
    line('T1', ty <= 50.0 and tx >= 70.0,
         'the pelvis is turned %.1f degrees against the chest at most, before %.1f, that of the library figure %.1f; at most '
         '50, before at least 70' % (ty, tx, max(r['lib']['twist'] for r in b)))
    same = sum(same_below(p, q) for p, q in zip(zip(a, ja), zip(b, jb)))
    line('G1', same == n, 'pelvis, legs and feet are the same in %d of %d runs' % (same, n))
    hx, hy = [r['handJolt'] for r in ja], [r['handJolt'] for r in jb]
    over = sum(r['handJolt'] > r['handJoltRef'] for r in jb)
    line('H1', mean(hy) <= mean(hx) + 1.5 and over == 0,
         'a hand jolts %.2f mm in the mean, before %.2f, at most %.2f; more than that of the library figure in %d runs, its '
         'mean %.2f; the most %.1f mm, before %.1f' % (
             mean(hy), mean(hx), mean(hx) + 1.5, over, mean([r['handJoltRef'] for r in jb]), max(hy), max(hx)))
    rise = max(v['fig']['deep'] - u['fig']['deep'] for u, v in zip(a, b))
    dx, dy = max(r['fig']['deep'] for r in a), max(r['fig']['deep'] for r in b)
    line('D1', rise <= 5.0 and dy <= dx + 1.0,
         'bones get %.1f mm into each other at most, before %.1f; in a run %.1f mm deeper than before at most, at most 5.0' % (
             dy, dx, rise))

    # What stays open, to see
    print('    a joint of trunk, head and arms of the figure of the library more than a degree past in %d runs, the most '
          '%.1f degrees' % (sum(past(r['lib'], UPPER) > 1.0 for r in b), max(past(r['lib'], UPPER) for r in b)))
    print('    a joint of a leg more than a degree past in %d runs, before %d; the most %.1f degrees, before %.1f' % (
        sum(past(r['fig'], LEGS) > 1.0 for r in b), sum(past(r['fig'], LEGS) > 1.0 for r in a),
        max(past(r['fig'], LEGS) for r in b), max(past(r['fig'], LEGS) for r in a)))
    print('    a hand %.1f mm from where its clip has it at most, before %.1f; the head %.1f, before %.1f' % (
        max(r['handOff'] for r in jb), max(r['handOff'] for r in ja), max(r['headOff'] for r in jb),
        max(r['headOff'] for r in ja)))
    same = sum(u['lib'] == v['lib'] for u, v in zip(a, b)) + sum(
        all(p[k] == q[k] for k in p if k.endswith('Ref')) for p, q in zip(ja, jb))
    line('S1', same == 2 * n, 'lib: the figure of the library is the same in %d of %d tables of runs' % (same, 2 * n))

    print('every line holds' if not failed else 'FAILED: ' + ' '.join(failed))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
