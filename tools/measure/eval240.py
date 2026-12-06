#!/usr/bin/env python3
"""eval240.py [--lines=Z1,Z2,...] old new group...: the rule of round 240, docs/Regeln/RULE240.txt, over the runs of
the groups.

Reads out/res/<variant>/human202.<group>.jsonl (HUMAN=1 check202.sh, the pose check of the library every update) and
out/res/<variant>/stance202.<group>.jsonl (check202.sh) of both variants. The groups run a figure whose idle clip is a
stance of its own and that walks and runs after clips of its gait (fig) beside the figure of the library (lib), and
the script judges every line of the rule for fig: how far its pelvis sinks starting to walk and walking, how its pelvis
and its shins jolt, how far a joint of trunk, head and arms lies past its limits in the runs that face where they go
(speed:angle:1), and where its feet stand at rest; N1 says whether pelvis and shins jolt no more than before, for a
figure that stands as the library does. With --lines only those lines are judged, the others are shown. It exits with
1 if a judged line fails.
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

    # The target: out of its stance and back into it with the clips of its gait
    dip = lambda r: max(r['startDip'], r['walkDip'])
    before, now = sum(dip(r) > 35.0 for r in ja), sum(dip(r) > 35.0 for r in jb)
    line('Z1', before >= 10 and now == 0,
         'the pelvis sinks more than 35 mm under that of the library figure, starting or walking, in %d runs, before %d; the '
         'most %.1f mm, before %.1f' % (now, before, max(dip(r) for r in jb), max(dip(r) for r in ja)))
    x, y = [r['pelvisJolt'] for r in ja], [r['pelvisJolt'] for r in jb]
    ref = mean([r['pelvisJoltRef'] for r in jb])
    line('Z2', mean(y) <= 0.6 * mean(x) and mean(y) <= ref + 3.0,
         'the pelvis jolts %.2f mm in the mean, before %.2f, at most %.2f; that of the library figure %.2f, at most 3.0 more' % (
             mean(y), mean(x), 0.6 * mean(x), ref))
    x, y = [r['shinJolt'] for r in ja], [r['shinJolt'] for r in jb]
    ref = mean([r['shinJoltRef'] for r in jb])
    line('Z3', mean(y) <= 0.8 * mean(x) and sum(q > 50.0 for q in y) <= sum(p > 50.0 for p in x),
         'a shin jolts %.2f mm in the mean, before %.2f, at most %.2f; more than 50 mm in %d runs, before %d; that of the '
         'library figure %.2f in the mean' % (mean(y), mean(x), 0.8 * mean(x), sum(q > 50.0 for q in y),
                                             sum(p > 50.0 for p in x), ref))
    facing = [i for i in range(n) if a[i]['walk'].split(':')[2] == '1']
    before = sum(past(a[i]['fig'], UPPER) > 1.0 for i in facing)
    now = sum(past(b[i]['fig'], UPPER) > 1.0 for i in facing)
    line('Z4', before >= 10 and now == 0,
         'facing where it goes, a joint of trunk, head and arms more than a degree past its limits in %d of %d runs, before '
         '%d; the most %.1f degrees, before %.1f' % (
             now, len(facing), before, max((past(b[i]['fig'], UPPER) for i in facing), default=0.0),
             max((past(a[i]['fig'], UPPER) for i in facing), default=0.0)))
    print('    with a fixed heading in %d of %d runs, before %d; the figure of the library in %d' % (
        sum(past(b[i]['fig'], UPPER) > 1.0 for i in range(n) if i not in set(facing)), n - len(facing),
        sum(past(a[i]['fig'], UPPER) > 1.0 for i in range(n) if i not in set(facing)),
        sum(past(b[i]['lib'], UPPER) > 1.0 for i in range(n) if i not in set(facing))))
    x, y = [r['rest'] for r in ja], [r['rest'] for r in jb]
    line('Z5', max(y) <= 46.0,
         'at rest the feet stand %.1f mm from where the idle clip has them at most, before %.1f, at most 46' % (max(y), max(x)))

    px, py = [r['pelvisJolt'] for r in ja], [r['pelvisJolt'] for r in jb]
    sx, sy = [r['shinJolt'] for r in ja], [r['shinJolt'] for r in jb]
    line('N1', mean(py) <= mean(px) + 1.0 and mean(sy) <= mean(sx) + 2.0,
         'the pelvis jolts %.2f mm in the mean, before %.2f, at most %.2f; a shin %.2f, before %.2f, at most %.2f' % (
             mean(py), mean(px), mean(px) + 1.0, mean(sy), mean(sx), mean(sx) + 2.0))

    # What stays open, to see
    before = sum(past(r['fig'], LEGS) > 1.0 for r in a)
    now = sum(past(r['fig'], LEGS) > 1.0 for r in b)
    print('    a joint of a leg more than a degree past its limits in %d runs, before %d; the most %.1f degrees, before %.1f' % (
        now, before, max(past(r['fig'], LEGS) for r in b), max(past(r['fig'], LEGS) for r in a)))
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
