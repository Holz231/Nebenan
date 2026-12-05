#!/usr/bin/env python3
"""eval237.py old new group...: the rule of round 237, docs/Regeln/RULE237.txt, over the runs of the groups.

Reads out/res/<variant>/human202.<group>.jsonl (HUMAN=1 check202.sh, the pose check of the library every update) and
out/res/<variant>/stance202.<group>.jsonl (check202.sh, the jolts) of both variants and judges every line of the rule
for the figure of the library (lib) and the figure in its stance (fig): in how many runs an upper arm, the head or the
neck, the spine and a thigh going back lie past their limits, in how many a foot lies in the shin of the other leg; run
for run what got worse; and the jolts of shin and pelvis and the soles under the floor. A run faces where it goes if
its walk says so (speed:angle:1) and runs if it goes at 2.5 m/s or more at some time. It exits with 1 if a line fails.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from human234 import ALL, BONES  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.environ.get('NB_MEASURE_OUT', os.path.join(HERE, 'out'))
ARMS = [BONES.index('upper arm left'), BONES.index('upper arm right')]
HEAD = [BONES.index('neck'), BONES.index('head')]
SPINE = [BONES.index(b) for b in ('belly', 'ribs', 'lower chest', 'chest')]
failed = []


def load(variant, table, groups):
    runs = []
    for g in groups:
        for line in open(os.path.join(OUT, 'res', variant, '%s202.%s.jsonl' % (table, g)), encoding='utf-8'):
            r = json.loads(line)
            r['group'] = g
            runs.append(r)
    return runs


def line(name, holds, text):
    print('%-3s %-5s %s' % (name, 'holds' if holds else 'FAILS', text))
    if not holds:
        failed.append(name)


def mean(values):
    return sum(values) / len(values)


def swing(figure, joints):
    """The most the joints lie past a limit of their swing, where that is the worst of the joint, in degrees"""
    return max(figure['past'][i] if figure['kind'][i] < 4 else 0.0 for i in joints)


def back(figure):
    """The most a thigh lies past the limit of the hip going back: kind 1 of the thighs, see human234.h"""
    return max(figure['legs'][1], figure['legs'][22])


def shod(figure):
    """How deep a foot lies in the shin of the other leg where that is the deepest pair, in mm"""
    pair = sorted(ALL[i].split()[0] for i in figure['deepPair'])
    return figure['deep'] if pair == ['foot', 'shin'] else 0.0


def runs_fast(walk):
    """A walk of check202.sh that runs: speed:angle:face[:to:from:until], 2.5 m/s or more at some time"""
    parts = walk.split(':')
    return float(parts[0]) >= 2.5 or (len(parts) > 3 and float(parts[3]) >= 2.5)


def main():
    old, new, groups = sys.argv[1], sys.argv[2], sys.argv[3:]
    a, b = load(old, 'human', groups), load(new, 'human', groups)
    ja, jb = load(old, 'stance', groups), load(new, 'stance', groups)
    assert len(a) == len(b) == len(ja) == len(jb), 'the variants have run other runs'
    for u, v, x, y in zip(a, b, ja, jb):
        assert (u['stance'], u['walk']) == (v['stance'], v['walk']) == (x['stance'], x['walk']) == (y['stance'], y['walk'])
    n = len(a)
    fast = [i for i in range(n) if runs_fast(a[i]['walk'])]
    facing = [i for i in range(n) if a[i]['walk'].split(':')[2] == '1']
    print('%s against %s: %d runs of %d groups, %d of them running, %d facing where they go' % (
        new, old, n, len(groups), len(fast), len(facing)))

    # The target, the figure of the library: arms, head and neck, spine, thighs going back, feet in shins
    who = 'lib'
    before = sum(swing(r[who], ARMS) > 1.0 for r in a)
    now = sum(swing(r[who], ARMS) > 1.0 for r in b)
    line('Z1', before >= 20 and now <= 0.02 * before,
         '%s: an upper arm more than a degree past the limits of its swing in %d runs, before %d; at most %.1f; the most '
         '%.1f degrees, before %.1f' % (who, now, before, 0.02 * before, max(swing(r[who], ARMS) for r in b),
                                        max(swing(r[who], ARMS) for r in a)))
    for name, what, joints in (('Z2', 'the head or the neck', HEAD), ('Z3', 'the spine', SPINE)):
        before = sum(swing(a[i][who], joints) > 1.0 for i in facing)
        now = sum(swing(b[i][who], joints) > 1.0 for i in facing)
        line(name, before >= 3 and now == 0,
             '%s: facing where it goes, %s more than a degree past the limits of its swing in %d runs, before %d; the '
             'most %.1f degrees, before %.1f' % (who, what, now, before, max(swing(b[i][who], joints) for i in facing),
                                                 max(swing(a[i][who], joints) for i in facing)))
        print('          in all runs in %d, before %d; the most %.1f degrees, before %.1f' % (
            sum(swing(r[who], joints) > 1.0 for r in b), sum(swing(r[who], joints) > 1.0 for r in a),
            max(swing(r[who], joints) for r in b), max(swing(r[who], joints) for r in a)))
    ahead = [i for i in facing if i in set(fast)]
    before = sum(back(a[i][who]) > 1.0 for i in ahead)
    now = sum(back(b[i][who]) > 1.0 for i in ahead)
    most = max([back(b[i][who]) for i in ahead] + [0.0])
    line('Z4', before >= 10 and now <= 0.25 * before and most <= 5.0,
         '%s: facing where it goes and running, a thigh more than a degree too far back in %d of %d runs, before %d; at '
         'most %.1f; the most %.1f degrees, before %.1f, at most 5.0' % (
             who, now, len(ahead), before, 0.25 * before, most, max([back(a[i][who]) for i in ahead] + [0.0])))
    print('          facing where it goes any joint more than a degree past in %d runs, before %d; in all runs a thigh '
          'more than 5 degrees back in %d, before %d' % (
              sum(max(b[i][who]['past']) > 1.0 for i in facing), sum(max(a[i][who]['past']) > 1.0 for i in facing),
              sum(back(r[who]) > 5.0 for r in b), sum(back(r[who]) > 5.0 for r in a)))
    before = sum(shod(a[i][who]) > 20.0 for i in fast)
    now = sum(shod(b[i][who]) > 20.0 for i in fast)
    line('Z5', before >= 10 and now <= 0.25 * before,
         '%s: running, a foot more than 20 mm in the shin of the other leg in %d runs, before %d; at most %.1f; the '
         'deepest %.0f mm, before %.0f' % (who, now, before, 0.25 * before, max([shod(b[i][who]) for i in fast] + [0.0]),
                                           max([shod(a[i][who]) for i in fast] + [0.0])))
    who = 'fig'
    print('    fig: an upper arm in %d runs, before %d; head or neck %d, before %d; spine %d, before %d; a thigh more '
          'than 5 degrees back %d, before %d' % (
              sum(swing(r[who], ARMS) > 1.0 for r in b), sum(swing(r[who], ARMS) > 1.0 for r in a),
              sum(swing(r[who], HEAD) > 1.0 for r in b), sum(swing(r[who], HEAD) > 1.0 for r in a),
              sum(swing(r[who], SPINE) > 1.0 for r in b), sum(swing(r[who], SPINE) > 1.0 for r in a),
              sum(back(r[who]) > 5.0 for r in b), sum(back(r[who]) > 5.0 for r in a)))

    # Run for run: what got worse
    for who in ('lib', 'fig'):
        worse = [max(v[who]['past']) - max(u[who]['past']) for u, v in zip(a, b)]
        count = sum(w > 1.0 for w in worse)
        line('S1', 100 * count <= n, '%s: a joint more than a degree farther past than before in %d runs, at most %d; the most '
             '%.1f degrees farther' % (who, count, n // 100, max(worse)))
        hands, others, pairs = 0, 0, {}
        for u, v in zip(a, b):
            if v[who]['deep'] > u[who]['deep'] + 5.0:
                x, y = sorted(ALL[i].split()[0] for i in v[who]['deepPair'])
                hands += (x, y) == ('hand', 'thigh')
                others += (x, y) != ('hand', 'thigh')
                pairs['%s and %s' % (x, y)] = pairs.get('%s and %s' % (x, y), 0) + 1
        line('S2', 100 * others <= n and 100 * hands <= 3 * n,
             '%s: bones more than 5 mm deeper than before, a hand in a thigh in %d runs, at most %d; others in %d runs, at '
             'most %d (%s)' % (who, hands, 3 * n // 100, others, n // 100,
                               ', '.join('%s %d' % p for p in sorted(pairs.items(), key=lambda p: -p[1]))))

    # The jolts and the soles
    for who, key in (('lib', 'pelvisJoltRef'), ('fig', 'pelvisJolt')):
        x, y = [r[key] for r in ja], [r[key] for r in jb]
        harder = sum(q - p > 5.0 for p, q in zip(x, y))
        line('S3', mean(y) <= mean(x) + 0.1 and 100 * harder <= n,
             '%s: the pelvis jolts %.2f mm in the mean, before %.2f; more than 5 mm harder in %d runs, at most %d' % (
                 who, mean(y), mean(x), harder, n // 100))
    for who, key in (('lib', 'underRef'), ('fig', 'under')):
        x, y = [r[key] for r in ja], [r[key] for r in jb]
        line('S4', mean(y) <= mean(x) + 0.1 and max(y) <= max(x) + 1.0,
             '%s: a sole under the floor %.2f mm in the mean, before %.2f; at most %.1f mm, before %.1f' % (
                 who, mean(y), mean(x), max(y), max(x)))
    for name, who, key in (('S5', 'lib', 'shinJoltRef'), ('S6', 'fig', 'shinJolt')):
        x, y = [r[key] for r in ja], [r[key] for r in jb]
        before, now = sum(p > 50 for p in x), sum(p > 50 for p in y)
        line(name, mean(y) <= mean(x) + 1.0 and 100 * (now - before) <= 2 * n,
             '%s: a shin jolts %.2f mm in the mean, before %.2f, at most %.2f; more than 50 mm in %d runs, before %d, at '
             'most %d' % (who, mean(y), mean(x), mean(x) + 1.0, now, before, before + 2 * n // 100))
        print('          more than 5 mm harder in %d runs, softer in %d; running %.2f mm in the mean, before %.2f' % (
            sum(q - p > 5.0 for p, q in zip(x, y)), sum(p - q > 5.0 for p, q in zip(x, y)),
            mean([y[i] for i in fast] or [0.0]), mean([x[i] for i in fast] or [0.0])))

    print('every line holds' if not failed else 'FAILED: ' + ' '.join(failed))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
