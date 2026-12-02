# eval219.py old new base fresh [fresh...] -- known [known...]: the rule of round 219, docs/Regeln/RULE219.txt, for a
# figure that stops out of walking slowly ahead in a stance of its own, on three states that check202.sh has measured:
# old the round before, new, and base without the walk in the stance. Of the runs of the fresh groups slower than
# 0.55 m/s and less than 60 degrees from ahead: Z1 a shin jolts at most 8 mm more than with base in a run, Z2 no more
# than with base in the mean, Z3 the feet stand at most 2 mm from their places in the end and still at most 0.5 s
# later than with base in a run and no later in the mean, Z4 out of stances whose feet stand 25 cm or more apart the
# foot ahead stays ahead in every run after the first second, Z5 starting to walk the pelvis gets at most 12 mm lower
# than with base in a run and 2 mm in the mean, Z6 no sole gets more than 5 mm below the ground. S1 every other run of
# the fresh groups and S2 every run of the known groups is as with old to the bit.
import json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W


def runs(state, groups):
    rows = []
    for g in groups:
        rows += [json.loads(l) for l in open(os.path.join(W, 'res', state, 'stance202.%s.jsonl' % g))]
    return rows


def stagger(r):
    # the aggressive stance of CLIP=1 stands 57 cm apart, see demo/aggro_idle.h
    s = [float(x) for x in r['stance'].split(':')]
    return 0.57 if not any(s) else s[0] + s[1]


def slow(r):
    speed, angle = (float(x) for x in r['walk'].split(':')[:2])
    return speed < 0.55 and abs(angle) < 60.0


def main():
    cut = sys.argv.index('--')
    old, new, base, fresh, known = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:cut], sys.argv[cut + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-108s %s' % (name, text, 'held' if passed else 'MISSED'))

    a, b, c = runs(old, fresh), runs(new, fresh), runs(base, fresh)
    assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b] == [
        (r['stance'], r['walk']) for r in c]
    triples = [(u, v, w) for u, v, w in zip(a, b, c) if slow(u)]
    n = len(triples)
    mean = lambda rows, k: sum(r[k] for r in rows) / len(rows)
    olds, news, bases = [t[0] for t in triples], [t[1] for t in triples], [t[2] for t in triples]
    more = max(v['shinJolt'] - w['shinJolt'] for _, v, w in triples)
    line('Z1', 'of %d slow runs ahead a shin jolts %.1f mm at most, %.1f more than without the walk in the stance in a '
         'run at most, at most 8; with the round before %.1f more' % (
             n, max(v['shinJolt'] for v in news), more, max(u['shinJolt'] - w['shinJolt'] for u, _, w in triples)),
         more <= 8.0)
    line('Z2', 'in the mean %.2f mm, without it %.2f, with the round before %.2f, no more than without it' % (
        mean(news, 'shinJolt'), mean(bases, 'shinJolt'), mean(olds, 'shinJolt')),
         mean(news, 'shinJolt') <= mean(bases, 'shinJolt'))
    later = [v['restTime'] - w['restTime'] for _, v, w in triples]
    line('Z3', 'in the end the feet stand %.1f mm from their places at most, at most 2; still %.2f s later than without it '
         'at most, at most 0.5, %.2f in the mean, no later' % (max(v['rest'] for v in news), max(later), sum(later) / n),
         max(v['rest'] for v in news) <= 2.0 and max(later) <= 0.5 and sum(later) <= 0.0)
    wide = [v for v in news if stagger(v) >= 0.25]
    line('Z4', 'of %d of them out of stances 25 cm apart or more the foot ahead falls behind in %d; %.1f mm ahead at least' % (
        len(wide), sum(v['behind'] > 0 for v in wide), min(v['lead'] for v in wide)), all(v['behind'] == 0 for v in wide))
    deeper = [v['startDip'] - w['startDip'] for _, v, w in triples]
    line('Z5', 'starting to walk the pelvis gets %.1f mm lower than without it at most, at most 12, %.1f in the mean, at most '
         '2' % (max(deeper), sum(deeper) / n), max(deeper) <= 12.0 and sum(deeper) <= 2.0 * n)
    line('Z6', 'a sole gets %.1f mm below the ground at most, at most 5' % max(v['under'] for v in news),
         max(v['under'] for v in news) <= 5.0)
    rest = [(u, v) for u, v in zip(a, b) if not slow(u)]
    line('S1', 'the other %d runs of the fresh groups are as with the round before to the bit in %d' % (
        len(rest), sum(u == v for u, v in rest)), all(u == v for u, v in rest))
    a, b = runs(old, known), runs(new, known)
    assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
    line('S2', 'of %d known runs %d are as with the round before to the bit' % (len(b), sum(u == v for u, v in zip(a, b))),
         all(u == v for u, v in zip(a, b)))
    print('all held' if ok else 'NOT all held')


if __name__ == '__main__':
    main()
