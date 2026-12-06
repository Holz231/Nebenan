#!/usr/bin/env python3
"""eval239.py old new group...: the rule of round 239, docs/Regeln/RULE239.txt, over the runs of the groups.

Reads out/res/<variant>/human202.<group>.jsonl (HUMAN=1 check202.sh, the pose check of the library every update) and
out/res/<variant>/stance202.<group>.jsonl (check202.sh, the jolts) of both variants and judges every line of the rule
for the figure of the library (lib) and the figure in its stance (fig): in how many runs that face where they go the
toes of a foot come up too far against its shin running, a joint lies past its limits at all, and a thigh goes too far
back, and how far at most; run for run what got worse; and the jolts of shin and pelvis and the soles under the floor.
A run faces where it goes if its walk says so (speed:angle:1) and runs if it goes at 2.5 m/s or more at some time. It
exits with 1 if a line fails.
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


def toes(figure):
    """The most the toes of a foot come up past the limit of the ankle: kind 0 of the feet, see human234.h"""
    return max(figure['legs'][14], figure['legs'][35])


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

    # The target, the figure of the library facing where it goes: running, the toes of no foot too far up, and no
    # joint past its limits at all; what round 238 reached for the thighs stays
    who = 'lib'
    quick = set(fast)
    runs = [i for i in facing if i in quick]
    before = sum(toes(a[i][who]) > 1.0 for i in runs)
    now = sum(toes(b[i][who]) > 1.0 for i in runs)
    most = max([toes(b[i][who]) for i in runs] + [0.0])
    line('Z1', before >= 10 and 20 * now <= before and most <= 3.0,
         '%s: facing where it goes and running, the toes of a foot more than a degree too far up in %d of %d runs, before '
         '%d; at most %.1f; the most %.1f degrees, before %.1f, at most 3.0' % (
             who, now, len(runs), before, before / 20.0, most, max([toes(a[i][who]) for i in runs] + [0.0])))
    before = sum(max(a[i][who]['past']) > 1.0 for i in facing)
    now = sum(max(b[i][who]['past']) > 1.0 for i in facing)
    most = max([max(b[i][who]['past']) for i in facing] + [0.0])
    line('Z2', before >= 10 and 20 * now <= before and most <= 3.0,
         '%s: facing where it goes, any joint more than a degree past its limits in %d of %d runs, before %d; at most '
         '%.1f; the most %.1f degrees, before %.1f, at most 3.0' % (
             who, now, len(facing), before, before / 20.0, most, max([max(a[i][who]['past']) for i in facing] + [0.0])))
    before = sum(back(a[i][who]) > 1.0 for i in facing)
    now = sum(back(b[i][who]) > 1.0 for i in facing)
    most = max([back(b[i][who]) for i in facing] + [0.0])
    line('Z3', 100 * (now - before) <= len(facing) and most <= max(3.0, max([back(a[i][who]) for i in facing] + [0.0])),
         '%s: facing where it goes, a thigh more than a degree too far back in %d of %d runs, before %d; at most %d; the '
         'most %.1f degrees, before %.1f' % (who, now, len(facing), before, before + len(facing) // 100, most,
                                           max([back(a[i][who]) for i in facing] + [0.0])))
    print('          in all runs the toes of a foot more than a degree too far up in %d, before %d; a thigh more than 5 '
          'degrees back in %d, before %d' % (
              sum(toes(r[who]) > 1.0 for r in b), sum(toes(r[who]) > 1.0 for r in a),
              sum(back(r[who]) > 5.0 for r in b), sum(back(r[who]) > 5.0 for r in a)))
    same = sum(u['fig'] == v['fig'] for u, v in zip(a, b)) + sum(
        all(x[k] == y[k] for k in ('shinJolt', 'pelvisJolt', 'under')) for x, y in zip(ja, jb))
    line('Z4', same == 2 * n, 'fig: the figure in its stance is the same in %d of %d tables of runs' % (same, 2 * n))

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
