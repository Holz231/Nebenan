#!/usr/bin/env python3
"""eval241.py [--lines=Z1,B1,...] old new group...: the rule of round 241, docs/Regeln/RULE241.txt, over the runs of the
groups.

Reads out/res/<variant>/human202.<group>.jsonl (HUMAN=1 check202.sh, the pose check of the library every update) and
out/res/<variant>/stance202.<group>.jsonl (check202.sh) of both variants, as eval240.py does. The groups run a figure
whose stance is its idle clip only and that walks and runs after clips of its gait (fig) beside the figure of the
library (lib). The lines: Z1 how far the pelvis of fig sinks starting to walk and walking, Z2 how its pelvis jolts
beside that of lib and beside before, Z3 and N3 how its shins jolt, Z4 how far a joint of trunk, head and arms lies
past its limits in the runs that face where they go (speed:angle:1), Z5 where its feet stand at rest, B1 and B2 in how
many runs a joint of a leg lies more than a degree past its limits and how far at most, B3 how far past beside before,
U1 how far a sole gets under the ground, N1 whether pelvis and shins jolt no more than before, S1 whether lib is the
same in every row. With --lines only those lines are judged, the others are shown. It exits with 1 if a judged line
fails.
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

    dip = lambda r: max(r['startDip'], r['walkDip'])
    before, now = sum(dip(r) > 35.0 for r in ja), sum(dip(r) > 35.0 for r in jb)
    line('Z1', before >= 10 and now == 0,
         'the pelvis sinks more than 35 mm under that of the library figure, starting or walking, in %d runs, before %d; the '
         'most %.1f mm, before %.1f' % (now, before, max(dip(r) for r in jb), max(dip(r) for r in ja)))
    px, py = [r['pelvisJolt'] for r in ja], [r['pelvisJolt'] for r in jb]
    ref = mean([r['pelvisJoltRef'] for r in jb])
    line('Z2', mean(py) <= 0.75 * mean(px) and mean(py) <= ref + 2.0,
         'the pelvis jolts %.2f mm in the mean, before %.2f, at most %.2f; that of the library figure %.2f, at most 2.0 more' % (
             mean(py), mean(px), 0.75 * mean(px), ref))
    sx, sy = [r['shinJolt'] for r in ja], [r['shinJolt'] for r in jb]
    ref = mean([r['shinJoltRef'] for r in jb])
    over = 'more than 50 mm in %d runs, before %d; that of the library figure %.2f in the mean' % (
        sum(q > 50.0 for q in sy), sum(p > 50.0 for p in sx), ref)
    fewer = sum(q > 50.0 for q in sy) <= sum(p > 50.0 for p in sx)
    line('Z3', mean(sy) <= 0.8 * mean(sx) and fewer,
         'a shin jolts %.2f mm in the mean, before %.2f, at most %.2f; %s' % (mean(sy), mean(sx), 0.8 * mean(sx), over))
    line('N3', mean(sy) <= 0.9 * mean(sx) and fewer,
         'a shin jolts %.2f mm in the mean, before %.2f, at most %.2f; %s' % (mean(sy), mean(sx), 0.9 * mean(sx), over))
    facing = [i for i in range(n) if a[i]['walk'].split(':')[2] == '1']
    before = sum(past(a[i]['fig'], UPPER) > 1.0 for i in facing)
    now = sum(past(b[i]['fig'], UPPER) > 1.0 for i in facing)
    line('Z4', before >= 10 and now == 0,
         'facing where it goes, a joint of trunk, head and arms more than a degree past its limits in %d of %d runs, before '
         '%d; the most %.1f degrees, before %.1f' % (
             now, len(facing), before, max((past(b[i]['fig'], UPPER) for i in facing), default=0.0),
             max((past(a[i]['fig'], UPPER) for i in facing), default=0.0)))
    x, y = [r['rest'] for r in ja], [r['rest'] for r in jb]
    line('Z5', max(y) <= 46.0,
         'at rest the feet stand %.1f mm from where the idle clip has them at most, before %.1f, at most 46' % (max(y), max(x)))

    # The legs: within what the joints of a person let them take
    before = sum(past(r['fig'], LEGS) > 1.0 for r in a)
    now = sum(past(r['fig'], LEGS) > 1.0 for r in b)
    most, mostBefore = max(past(r['fig'], LEGS) for r in b), max(past(r['fig'], LEGS) for r in a)
    text = ('a joint of a leg more than a degree past its limits in %d of %d runs, before %d; the most %.1f degrees, before '
            '%.1f' % (now, n, before, most, mostBefore))
    line('B1', now <= 2 and most <= 8.0 and before >= 20, text + '; in at most 2 runs and 8.0 degrees, before in at least 20')
    line('B2', now <= 1 and most <= 4.0, text + '; in at most 1 run and 4.0 degrees')
    line('B3', most <= min(0.5 * mostBefore, 20.0),
         text + '; at most half as far as before and 20.0 degrees, %.1f' % min(0.5 * mostBefore, 20.0))
    ux, uy = max(r['under'] for r in ja), max(r['under'] for r in jb)
    line('U1', uy <= max(ux + 1.0, 5.0),
         'a sole gets %.1f mm under the ground at most, before %.1f, at most %.1f' % (uy, ux, max(ux + 1.0, 5.0)))
    line('N1', mean(py) <= mean(px) + 1.0 and mean(sy) <= mean(sx) + 2.0,
         'the pelvis jolts %.2f mm in the mean, before %.2f, at most %.2f; a shin %.2f, before %.2f, at most %.2f' % (
             mean(py), mean(px), mean(px) + 1.0, mean(sy), mean(sx), mean(sx) + 2.0))

    # What stays open, to see
    print('    with a fixed heading a joint of trunk, head and arms more than a degree past in %d of %d runs, before %d; the '
          'figure of the library in %d' % (
              sum(past(b[i]['fig'], UPPER) > 1.0 for i in range(n) if i not in set(facing)), n - len(facing),
              sum(past(a[i]['fig'], UPPER) > 1.0 for i in range(n) if i not in set(facing)),
              sum(past(b[i]['lib'], UPPER) > 1.0 for i in range(n) if i not in set(facing))))
    print('    a joint of a leg of the figure of the library more than a degree past in %d runs, the most %.1f degrees' % (
        sum(past(r['lib'], LEGS) > 1.0 for r in b), max(past(r['lib'], LEGS) for r in b)))
    print('    a stride %.2f m in the mean, before %.2f, that of the library figure %.2f; the feet slide %.0f mm in the mean, '
          'before %.0f, those of the library figure %.0f' % (
              mean([r['stride'] for r in jb]), mean([r['stride'] for r in ja]), mean([r['strideRef'] for r in jb]),
              mean([r['slide'] for r in jb]), mean([r['slide'] for r in ja]), mean([r['slideRef'] for r in jb])))
    same = sum(u['lib'] == v['lib'] for u, v in zip(a, b)) + sum(
        all(p[k] == q[k] for k in ('shinJoltRef', 'pelvisJoltRef', 'underRef')) for p, q in zip(ja, jb))
    line('S1', same == 2 * n, 'lib: the figure of the library is the same in %d of %d tables of runs' % (same, 2 * n))

    print('every line holds' if not failed else 'FAILED: ' + ' '.join(failed))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
