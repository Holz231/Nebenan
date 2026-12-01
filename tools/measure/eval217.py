# eval217.py old new fresh [fresh...] -- known [known...]: the rule of round 217, docs/Regeln/RULE217.txt, for a figure
# with a stance of its own that walks slowly ahead in that stance, on two states that check202.sh has measured. Of the
# runs of the fresh groups slower than 0.55 m/s and less than 60 degrees from ahead: Z1 in every one out of a stance
# whose feet stand 25 cm or more apart along it, the foot the clip has ahead stays ahead of the other after the first
# second (field behind of stance202.c), Z2 a shin jolts at most 10 mm more than before in a run and 5 mm in the mean, Z3
# starting to walk the pelvis gets at most 12 mm lower in a run and 2 mm in the mean (startDip), Z4 no sole gets more
# than 5 mm below the ground. S1 every other run of the fresh groups is as before to the bit, S2 in the known groups
# shins and pelvis jolt no more than 3 and 2 mm more, no sole gets more than 5 mm below the ground, the feet stand no
# more than 2 mm farther from their places in the end and the figure rests no more than 0.3 s later. The courses of
# check170.sh to check200.sh walk without a stance of their own and are checked to the bit apart from this.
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
    old, new, fresh, known = sys.argv[1], sys.argv[2], sys.argv[3:cut], sys.argv[cut + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-108s %s' % (name, text, 'held' if passed else 'MISSED'))

    a, b = runs(old, fresh), runs(new, fresh)
    assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
    pairs = [(u, v) for u, v in zip(a, b) if slow(u)]
    wide = [(u, v) for u, v in pairs if stagger(u) >= 0.25]
    line('Z1', 'of %d slow runs ahead out of stances 25 cm apart or more the foot ahead falls behind in %d, before in %d; '
         'it stays %.1f mm ahead at least' % (len(wide), sum(v['behind'] > 0 for _, v in wide),
                                              sum(u['behind'] > 0 for u, _ in wide), min(v['lead'] for _, v in wide)),
         all(v['behind'] == 0 for _, v in wide))
    more = [v['shinJolt'] - u['shinJolt'] for u, v in pairs]
    line('Z2', 'a shin jolts %.1f mm at most, before %.1f; %.1f mm more at most in a run, at most 10, %.1f in the mean, at '
         'most 5' % (max(v['shinJolt'] for _, v in pairs), max(u['shinJolt'] for u, _ in pairs), max(more),
                     sum(more) / len(more)), max(more) <= 10.0 and sum(more) <= 5.0 * len(more))
    more = [v['startDip'] - u['startDip'] for u, v in pairs]
    line('Z3', 'starting to walk the pelvis gets lower by %.1f mm more at most, at most 12, %.1f in the mean, at most 2' % (
        max(more), sum(more) / len(more)), max(more) <= 12.0 and sum(more) <= 2.0 * len(more))
    line('Z4', 'a sole gets %.1f mm below the ground at most, at most 5' % max(v['under'] for _, v in pairs),
         max(v['under'] for _, v in pairs) <= 5.0)
    rest = [(u, v) for u, v in zip(a, b) if not slow(u)]
    line('S1', 'the other %d runs of the fresh groups are as before to the bit in %d' % (
        len(rest), sum(u == v for u, v in rest)), all(u == v for u, v in rest))
    a, b = runs(old, known), runs(new, known)
    assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
    worst = lambda k: max(v[k] - u[k] for u, v in zip(a, b))
    line('S2', 'of %d known runs %d change; shins jolt %.1f mm more at most, the pelvis %.1f, a sole %.1f mm below the '
         'ground at most, the feet %.1f mm farther in the end, at rest %.2f s later' % (
             len(b), sum(u != v for u, v in zip(a, b)), worst('shinJolt'), worst('pelvisJolt'), max(v['under'] for v in b),
             worst('rest'), worst('restTime')),
         worst('shinJolt') <= 3.0 and worst('pelvisJolt') <= 2.0 and max(v['under'] for v in b) <= 5.0 and
         worst('rest') <= 2.0 and worst('restTime') <= 0.3)
    print('all held' if ok else 'NOT all held')


if __name__ == '__main__':
    main()
