# eval224b.py old new lib fresh [fresh...] -- known [known...]: the rule of round 224b, docs/Regeln/RULE224b.txt, for
# a figure that walks in its own stance, nbFigureSteering::stanceWalkSpeed 1.1, changes to walking or running out of it
# at one of eight times a step apart and comes back to it 1.25 s later (check202.sh, walks with
# speed:angle:face:change:from:to), on states that check202.sh and check222.sh have measured: old, the round before,
# new, and lib, a round before the walk in the stance. Per fresh group, in the second after the figure comes back to its
# stance (fields in... of stance202.c) and in the second after it leaves it (out...): Z1 back in the stance a shin jolts
# at least 1.5 mm less than before in the mean, no more in the 90th percentile and no more at most; Z2 out of the stance
# at least 1.0 mm less in the mean, no more in the 90th percentile and no more than 2 mm more at most; Z3 no more than
# 15 % of the runs jolt more than 5 mm more than before, in either second; Z4 the pelvis jolts no more than 0.3 mm more
# than before in the mean and no more than 3 mm more at most; Z5 a sole gets no more than 1 mm deeper below the ground
# at most and no more than 0.2 mm in the mean. S1 in every run of the known groups the fields of the figure with the
# stance of its own are as before to the bit, S2 the legs of the figure of the library are those of lib to the bit
# wherever lib has run the group, and S3 every hit of check222.sh is as before to the bit.
import json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W

# The fields of stance202.c that compare the figure with the stance of its own with the figure of the library
COMPARED = {'name', 'stance', 'walk', 'skew', 'startDip', 'walkDip'}
# The fields of the legs of the figure of the library
LIBRARY = ['strideRef', 'pelvisJoltRef', 'shinJoltRef', 'slideRef', 'restTimeRef', 'skewRef', 'underRef']
CATCH = ['dev222', 'dev222k', 'fresh222', 'fresh222k']


def runs(state, group, tool='stance202'):
    path = os.path.join(W, 'res', state, '%s.%s.jsonl' % (tool, group))
    return [json.loads(l) for l in open(path)] if os.path.exists(path) else None


def mean(x):
    return sum(x) / len(x)


def p90(x):
    x = sorted(x)
    return x[min(len(x) - 1, int(0.9 * len(x)))]


def main():
    cut = sys.argv.index('--')
    old, new, lib, fresh, known = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:cut], sys.argv[cut + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-110s %s' % (name, text, 'held' if passed else 'MISSED'))

    for g in fresh:
        a, b = runs(old, g), runs(new, g)
        assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
        i0, i1 = [r['inShin'] for r in a], [r['inShin'] for r in b]
        o0, o1 = [r['outShin'] for r in a], [r['outShin'] for r in b]
        line('Z1', '%-11s back: mean %.2f (before %.2f), p90 %.1f (%.1f), at most %.1f (%.1f) mm' % (
            g, mean(i1), mean(i0), p90(i1), p90(i0), max(i1), max(i0)),
            mean(i1) <= mean(i0) - 1.5 and p90(i1) <= p90(i0) and max(i1) <= max(i0))
        line('Z2', '%-11s out: mean %.2f (before %.2f), p90 %.1f (%.1f), at most %.1f (%.1f) mm' % (
            g, mean(o1), mean(o0), p90(o1), p90(o0), max(o1), max(o0)),
            mean(o1) <= mean(o0) - 1.0 and p90(o1) <= p90(o0) and max(o1) <= max(o0) + 2.0)
        worseIn = sum(v - u > 5.0 for u, v in zip(i0, i1)) / len(a)
        worseOut = sum(v - u > 5.0 for u, v in zip(o0, o1)) / len(a)
        line('Z3', '%-11s runs more than 5 mm harder: back %.1f %%, out %.1f %%' % (g, 100 * worseIn, 100 * worseOut),
             worseIn <= 0.15 and worseOut <= 0.15)
        p0 = [r['inPelvis'] for r in a] + [r['outPelvis'] for r in a]
        p1 = [r['inPelvis'] for r in b] + [r['outPelvis'] for r in b]
        line('Z4', '%-11s pelvis: mean %.2f (before %.2f), at most %.1f (%.1f) mm' % (g, mean(p1), mean(p0), max(p1), max(p0)),
             mean(p1) <= mean(p0) + 0.3 and max(p1) <= max(p0) + 3.0)
        u0 = [max(r['inUnder'], r['outUnder']) for r in a]
        u1 = [max(r['inUnder'], r['outUnder']) for r in b]
        line('Z5', '%-11s sole below the ground: at most %.1f (before %.1f), mean %.2f (%.2f) mm' % (
            g, max(u1), max(u0), mean(u1), mean(u0)), max(u1) <= max(u0) + 1.0 and mean(u1) <= mean(u0) + 0.2)

    count = same = 0
    libCount = libSame = 0
    for g in known:
        a, b, c = runs(old, g), runs(new, g), runs(lib, g)
        assert a is not None and b is not None, g
        assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
        for u, v in zip(a, b):
            own = [k for k in u if not k.endswith('Ref') and k not in COMPARED]
            count += 1
            same += all(u[k] == v[k] for k in own) and set(u) == set(v)
        if c is not None and [(r['stance'], r['walk']) for r in c] == [(r['stance'], r['walk']) for r in b]:
            for u, v in zip(c, b):
                libCount += 1
                libSame += all(u[k] == v[k] for k in LIBRARY)
    line('S1', 'the figure with the stance of its own as before in %d of %d known runs' % (same, count), same == count)
    line('S2', 'the legs of the figure of the library as in %s in %d of %d known runs' % (lib, libSame, libCount),
         libSame == libCount and libCount > 0)
    hits = hitsSame = 0
    for g in CATCH:
        a, b = runs(old, g, 'catch222'), runs(new, g, 'catch222')
        if a is None or b is None:
            continue
        hits += len(a)
        hitsSame += sum(u == v for u, v in zip(a, b))
    line('S3', 'the hits of check222.sh as before in %d of %d' % (hitsSame, hits), hitsSame == hits and hits > 0)
    print('rule 224b', 'held' if ok else 'MISSED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
