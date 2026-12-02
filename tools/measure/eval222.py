# eval222.py old new fresh keep -- known [known...]: the rule of round 222, docs/Regeln/RULE222.txt, for a steered
# humanoid with an idle clip of its own that catches itself after a hit, on two states that check222.sh and check202.sh
# have measured: old, the round before, which catches itself in its own stance, and new. In the group fresh, steered
# without nbSteer::keepStance, of the runs that catch themselves: Z1 its hands are in the mean at most 0.75 times as far
# from those of the figure of the library as before, Z2 its head at most 0.6 times as far, Z3 it falls no more often
# than before, Z4 a hand jolts at most 50 mm more than one of the figure of the library in the same run and no more in
# the mean, Z5 shins and pelvis jolt at most 1 mm more than before in the mean, Z6 a hand jolts at most 40 mm in the
# second after it stands animated again. S1 every run of the group keep, steered with nbSteer::keepStance, is as before
# to the bit, and S2 every run of the known groups of check202.sh.
import json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W


def runs(state, group, tool='catch222'):
    return [json.loads(l) for l in open(os.path.join(W, 'res', state, '%s.%s.jsonl' % (tool, group)))]


def main():
    cut = sys.argv.index('--')
    old, new, fresh, keep, known = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[cut + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-108s %s' % (name, text, 'held' if passed else 'MISSED'))

    a, b = runs(old, fresh), runs(new, fresh)
    key = lambda r: (r['clip'], r['bone'], r['dir'], r['impulse'])
    assert [key(r) for r in a] == [key(r) for r in b]
    ca, cb = [r for r in a if r['outcome'] == 'caught'], [r for r in b if r['outcome'] == 'caught']
    mean = lambda rows, k: sum(r[k] for r in rows) / len(rows)
    line('Z1', 'of %d runs that catch themselves the hands are %.0f mm from those of the library in the mean, before %.0f, '
         'at most 0.75 times' % (len(cb), mean(cb, 'handOff'), mean(ca, 'handOff')),
         mean(cb, 'handOff') <= 0.75 * mean(ca, 'handOff'))
    line('Z2', 'the head %.0f mm, before %.0f, at most 0.6 times' % (mean(cb, 'headOff'), mean(ca, 'headOff')),
         mean(cb, 'headOff') <= 0.6 * mean(ca, 'headOff'))
    fa, fb = sum(r['outcome'] == 'fell' for r in a), sum(r['outcome'] == 'fell' for r in b)
    line('Z3', 'of %d hits %d fall, before %d, no more' % (len(b), fb, fa), fb <= fa)
    over = max(r['handJolt'] - r['handJoltRef'] for r in cb)
    line('Z4', 'a hand jolts %.1f mm more than one of the library at most, at most 50; %.1f in the mean, the library %.1f' % (
        over, mean(cb, 'handJolt'), mean(cb, 'handJoltRef')), over <= 50.0 and mean(cb, 'handJolt') <= mean(cb, 'handJoltRef'))
    line('Z5', 'shins jolt %.2f mm in the mean, before %.2f, the pelvis %.2f, before %.2f, at most 1 more' % (
        mean(cb, 'shinJolt'), mean(ca, 'shinJolt'), mean(cb, 'pelvisJolt'), mean(ca, 'pelvisJolt')),
         mean(cb, 'shinJolt') <= mean(ca, 'shinJolt') + 1.0 and mean(cb, 'pelvisJolt') <= mean(ca, 'pelvisJolt') + 1.0)
    settle = max(r['settleJolt'] for r in cb)
    line('Z6', 'in the second after it stands again a hand jolts %.1f mm at most, at most 40' % settle, settle <= 40.0)
    a, b = runs(old, keep), runs(new, keep)
    drop = lambda r: {k: v for k, v in r.items() if k not in ('keep', 'name')}
    line('S1', 'of %d runs that keep the stance %d are as before to the bit' % (len(b), sum(drop(u) == drop(v) for u, v in zip(a, b))),
         all(drop(u) == drop(v) for u, v in zip(a, b)))
    a = sum((runs(old, g, 'stance202') for g in known), [])
    b = sum((runs(new, g, 'stance202') for g in known), [])
    line('S2', 'of %d known runs of check202.sh %d are as before to the bit' % (len(b), sum(u == v for u, v in zip(a, b))),
         all(u == v for u, v in zip(a, b)))
    print('all held' if ok else 'NOT all held')


if __name__ == '__main__':
    main()
