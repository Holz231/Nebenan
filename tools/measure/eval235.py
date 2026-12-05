#!/usr/bin/env python3
"""eval235.py old new group...: the rule of round 235, docs/Regeln/RULE235.txt, over the runs of the groups.

Reads out/res/<variant>/human202.<group>.jsonl (HUMAN=1 check202.sh, the pose check of the library every update) and
out/res/<variant>/stance202.<group>.jsonl (check202.sh, the jolts) of both variants and judges every line of the rule
for the figure of the library (lib) and the figure in its stance (fig): how many runs have a joint more than 20 degrees
past its limits, bones more than 100 mm in each other, the most a joint lies past; run for run what got worse; and the
jolts of shin and pelvis and the soles under the floor. It exits with 1 if a line fails.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from human234 import ALL  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.environ.get('NB_MEASURE_OUT', os.path.join(HERE, 'out'))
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


def main():
    old, new, groups = sys.argv[1], sys.argv[2], sys.argv[3:]
    a, b = load(old, 'human', groups), load(new, 'human', groups)
    ja, jb = load(old, 'stance', groups), load(new, 'stance', groups)
    assert len(a) == len(b) == len(ja) == len(jb), 'the variants have run other runs'
    for u, v, x, y in zip(a, b, ja, jb):
        assert (u['stance'], u['walk']) == (v['stance'], v['walk']) == (x['stance'], x['walk']) == (y['stance'], y['walk'])
    n = len(a)
    print('%s against %s: %d runs of %d groups' % (new, old, n, len(groups)))

    # The target: joints far past their limits and bones deep in each other, in how many runs
    for name, who, share in (('Z1', 'lib', 0.125), ('Z2', 'fig', 0.5)):
        before = sum(max(r[who]['past']) > 20 for r in a)
        now = sum(max(r[who]['past']) > 20 for r in b)
        line(name, before >= 50 and now <= share * before,
             '%s: a joint more than 20 degrees past its limits in %d runs, before %d; at most %.1f' % (
                 who, now, before, share * before))
        print('          more than 10 degrees in %d, before %d; more than 5 in %d, before %d' % (
            sum(max(r[who]['past']) > 10 for r in b), sum(max(r[who]['past']) > 10 for r in a),
            sum(max(r[who]['past']) > 5 for r in b), sum(max(r[who]['past']) > 5 for r in a)))
    for who in ('lib', 'fig'):
        before = sum(r[who]['deep'] > 100 for r in a)
        now = sum(r[who]['deep'] > 100 for r in b)
        line('Z3', before >= 20 and now <= 0.3 * before,
             '%s: bones more than 100 mm in each other in %d runs, before %d; at most %.1f' % (who, now, before, 0.3 * before))
        print('          more than 50 mm in %d, before %d' % (sum(r[who]['deep'] > 50 for r in b),
                                                              sum(r[who]['deep'] > 50 for r in a)))
    for who, share in (('lib', 0.5), ('fig', 1.0)):
        before = max(max(r[who]['past']) for r in a)
        now = max(max(r[who]['past']) for r in b)
        line('Z4', now <= share * before and now < before,
             '%s: the most a joint lies past its limits %.1f degrees, before %.1f' % (who, now, before))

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
        line('S2', 100 * others <= n and 100 * hands <= 10 * n,
             '%s: bones more than 5 mm deeper than before, a hand in a thigh in %d runs, at most %d; others in %d runs, at '
             'most %d (%s)' % (who, hands, 10 * n // 100, others, n // 100,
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
    for name, who, key, more, runs in (('S5', 'lib', 'shinJoltRef', 0.5, 1), ('S6', 'fig', 'shinJolt', 4.5, 2)):
        x, y = [r[key] for r in ja], [r[key] for r in jb]
        before, now = sum(p > 50 for p in x), sum(p > 50 for p in y)
        line(name, mean(y) <= mean(x) + more and 100 * (now - before) <= runs * n,
             '%s: a shin jolts %.2f mm in the mean, before %.2f, at most %.2f; more than 50 mm in %d runs, before %d, at '
             'most %d' % (who, mean(y), mean(x), mean(x) + more, now, before, before + runs * n // 100))
        print('          more than 5 mm harder in %d runs, softer in %d' % (
            sum(q - p > 5.0 for p, q in zip(x, y)), sum(p - q > 5.0 for p, q in zip(x, y))))

    print('every line holds' if not failed else 'FAILED: ' + ' '.join(failed))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
