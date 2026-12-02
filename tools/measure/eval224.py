# eval224.py old new fresh [fresh...] -- known [known...]: the rule of round 224, docs/Regeln/RULE224.txt, for a figure
# that walks in its own stance, nbFigureSteering::stanceWalkSpeed 1.1, changes to walking or running out of it and back
# (check202.sh with CHANGE), on two states that check202.sh has measured: old, the round before, and new. In the second
# after each change (fields shift... of stance202.c): Z1 of the runs backward or sideways, 60 degrees or more from
# ahead, a shin jolts less than before in the mean and no more than before at most, Z2 in no run a shin jolts more than
# 2 mm more than before, Z3 in no run the pelvis jolts more than 3 mm more than before and no more than 0.5 mm more in
# the mean, Z4 in no run a sole gets more than 1 mm deeper below the ground than before, Z5 over all runs the foot ahead
# is behind in no more than 1.05 times as many updates as before. S1 every run ahead, less than 60 degrees from it, is
# as before to the bit, and S2 every run of the known groups.
import json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W


def runs(state, groups):
    rows = []
    for g in groups:
        rows += [json.loads(l) for l in open(os.path.join(W, 'res', state, 'stance202.%s.jsonl' % g))]
    return rows


def aside(r):
    return abs(float(r['walk'].split(':')[1])) >= 60.0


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
    side = [(u, v) for u, v in zip(a, b) if aside(u)]
    mean = lambda rows, k: sum(r[k] for r in rows) / len(rows)
    olds, news = [u for u, _ in side], [v for _, v in side]
    line('Z1', 'of %d runs backward or sideways a shin jolts %.2f mm in the mean after a change, before %.2f; %.1f at most, '
         'before %.1f' % (len(side), mean(news, 'shiftShin'), mean(olds, 'shiftShin'), max(v['shiftShin'] for v in news),
                          max(u['shiftShin'] for u in olds)),
         mean(news, 'shiftShin') < mean(olds, 'shiftShin') and max(v['shiftShin'] for v in news) <= max(
             u['shiftShin'] for u in olds))
    more = max(v['shiftShin'] - u['shiftShin'] for u, v in zip(a, b))
    line('Z2', 'of all %d runs a shin jolts %.1f mm more than before at most, at most 2' % (len(b), more), more <= 2.0)
    more = max(v['shiftPelvis'] - u['shiftPelvis'] for u, v in zip(a, b))
    line('Z3', 'the pelvis jolts %.1f mm more at most, at most 3, %.2f in the mean, before %.2f, at most 0.5 more' % (
        more, mean(b, 'shiftPelvis'), mean(a, 'shiftPelvis')),
         more <= 3.0 and mean(b, 'shiftPelvis') <= mean(a, 'shiftPelvis') + 0.5)
    more = max(v['shiftUnder'] - u['shiftUnder'] for u, v in zip(a, b))
    line('Z4', 'a sole gets %.1f mm deeper below the ground than before at most, at most 1' % more, more <= 1.0)
    hb, ha = sum(v['behind'] for v in b), sum(u['behind'] for u in a)
    line('Z5', 'the foot ahead is behind in %d updates, before %d, at most 1.05 times' % (hb, ha), hb <= 1.05 * ha)
    rest = [(u, v) for u, v in zip(a, b) if not aside(u)]
    line('S1', 'the other %d runs of the fresh groups are as before to the bit in %d' % (
        len(rest), sum(u == v for u, v in rest)), all(u == v for u, v in rest))
    a, b = runs(old, known), runs(new, known)
    assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
    line('S2', 'of %d known runs %d are as before to the bit' % (len(b), sum(u == v for u, v in zip(a, b))),
         all(u == v for u, v in zip(a, b)))
    print('all held' if ok else 'NOT all held')


if __name__ == '__main__':
    main()
