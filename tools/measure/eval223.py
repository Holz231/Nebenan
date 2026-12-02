# eval223.py old new fresh [fresh...] -- known [known...]: the rule of round 223, docs/Regeln/RULE223.txt, for a figure
# with a stance of its own that walks in it faster than 0.55 m/s, nbFigureSteering::stanceWalkSpeed 1.1 (check202.sh
# with STANCE=1.1 for new), on two states that check202.sh has measured: old, the round before with the default, which
# walks that fast from the stance of its gait, and new. Of the runs of the fresh groups from 0.55 up to 1.1 m/s: Z1 out
# of stances whose feet stand 35 cm or more apart the foot ahead stays ahead in every one after the first second, Z2 a
# shin jolts at most 18 mm more than before in a run and Z3 at most 1 mm more in the mean, Z4 starting to walk the
# pelvis gets at most 15 mm lower than before in a run and 2 mm in the mean, Z5 no sole gets more than 5 mm below the
# ground, Z6 the feet stand at most 2 mm from their places in the end and still at most 0.5 s later than before. S1
# every other run of the fresh groups and S2 every run of the known groups is as before to the bit.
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
    return 0.55 <= speed < 1.1


def main():
    cut = sys.argv.index('--')
    old, new, fresh, known = sys.argv[1], sys.argv[2], sys.argv[3:cut], sys.argv[cut + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-108s %s' % (name, text, 'held' if passed else 'MISSED'))

    a, b = runs(old, fresh), runs(new, fresh)
    assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
    pairs = [(u, v) for u, v in zip(a, b) if slow(u)]
    n = len(pairs)
    wide = [(u, v) for u, v in pairs if stagger(u) >= 0.35]
    line('Z1', 'of %d runs from 0.55 to 1.1 m/s out of stances 35 cm apart or more the foot ahead falls behind in %d, '
         'before in %d; %.1f mm ahead at least' % (
             len(wide), sum(v['behind'] > 0 for _, v in wide), sum(u['behind'] > 0 for u, _ in wide),
             min(v['lead'] for _, v in wide)), all(v['behind'] == 0 for _, v in wide))
    more = [v['shinJolt'] - u['shinJolt'] for u, v in pairs]
    line('Z2', 'of %d runs from 0.55 to 1.1 m/s a shin jolts %.1f mm at most, before %.1f; %.1f mm more at most in a run, '
         'at most 18' % (
        n, max(v['shinJolt'] for _, v in pairs), max(u['shinJolt'] for u, _ in pairs), max(more)), max(more) <= 18.0)
    line('Z3', 'in the mean %.2f mm, before %.2f, at most 1 more' % (
        sum(v['shinJolt'] for _, v in pairs) / n, sum(u['shinJolt'] for u, _ in pairs) / n), sum(more) <= 1.0 * n)
    deeper = [v['startDip'] - u['startDip'] for u, v in pairs]
    line('Z4', 'starting to walk the pelvis gets %.1f mm lower than before at most, at most 15, %.1f in the mean, at most 2' % (
        max(deeper), sum(deeper) / n), max(deeper) <= 15.0 and sum(deeper) <= 2.0 * n)
    line('Z5', 'a sole gets %.1f mm below the ground at most, at most 5' % max(v['under'] for _, v in pairs),
         max(v['under'] for _, v in pairs) <= 5.0)
    later = max(v['restTime'] - u['restTime'] for u, v in pairs)
    line('Z6', 'in the end the feet stand %.1f mm from their places at most, at most 2; still %.2f s later than before at '
         'most, at most 0.5' % (max(v['rest'] for _, v in pairs), later), max(v['rest'] for _, v in pairs) <= 2.0 and
         later <= 0.5)
    rest = [(u, v) for u, v in zip(a, b) if not slow(u)]
    line('S1', 'the other %d runs of the fresh groups are as before to the bit in %d' % (
        len(rest), sum(u == v for u, v in rest)), all(u == v for u, v in rest))
    a, b = runs(old, known), runs(new, known)
    assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
    line('S2', 'of %d known runs %d are as before to the bit' % (len(b), sum(u == v for u, v in zip(a, b))),
         all(u == v for u, v in zip(a, b)))
    print('all held' if ok else 'NOT all held')


if __name__ == '__main__':
    main()
