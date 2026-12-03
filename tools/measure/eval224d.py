# eval224d.py old new lib fresh [fresh...] -- known [known...]: the rule of round 224d, docs/Regeln/RULE224d.txt, for
# a figure that walks in its own stance, nbFigureSteering::stanceWalkSpeed 1.1, changes to walking or running out of it
# at one of eight times a step apart and comes back to it (check202.sh, walks with speed:angle:face:change:from:to), on
# states that check202.sh and check222.sh have measured: old, the round before, new, and lib, a round before the walk in
# the stance. In the second after the figure comes back to its stance (fields in... of stance202.c) and in the second
# after it leaves it (out...): Z1 back in the stance a shin jolts at least 1.0 mm less than before in the mean and no
# more in the 90th percentile, per fresh group; Z2 over all fresh runs at most half as many runs as before jolt over
# 50 mm back in the stance; Z3 leaving forward, less than 60 degrees from ahead, a shin jolts at least 2.0 mm less than
# before in the mean over all fresh runs and no more than 1.0 mm more per group; Z4 leaving sideways or backward no
# more than 1.5 mm more in the mean and 3.0 mm more in the 90th percentile, per group; Z5 over all fresh runs no more
# runs than before jolt over 50 mm leaving; Z6 over all fresh runs at least three times as many runs jolt more than
# 5 mm less than before as jolt more than 5 mm more, in either second; Z7 the pelvis jolts no more than 0.3 mm more
# than before in the mean per group and no more than 3 mm more at most over all runs; Z8 a sole gets no more than
# 0.2 mm deeper below the ground in the mean per group, and over all fresh runs it gets more than 5 mm below the ground
# in no more runs than before. S1 in every run of the known groups the fields of the figure with the stance of its own
# are as before to the bit, S2 the legs of the figure of the library are those of lib to the bit wherever lib has run
# the group, and S3 every hit of check222.sh is as before to the bit.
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

    def forward(r):
        return abs(float(r['walk'].split(':')[1])) < 60.0

    allA, allB = [], []
    for g in fresh:
        a, b = runs(old, g), runs(new, g)
        assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
        allA += a
        allB += b
        i0, i1 = [r['inShin'] for r in a], [r['inShin'] for r in b]
        line('Z1', '%-12s back: mean %.2f (before %.2f), p90 %.1f (%.1f) mm' % (g, mean(i1), mean(i0), p90(i1), p90(i0)),
             mean(i1) <= mean(i0) - 1.0 and p90(i1) <= p90(i0))
        f0 = [u['outShin'] for u in a if forward(u)]
        f1 = [v['outShin'] for v in b if forward(v)]
        line('Z3', '%-12s leaving forward: mean %.2f (before %.2f) mm' % (g, mean(f1), mean(f0)), mean(f1) <= mean(f0) + 1.0)
        s0 = [u['outShin'] for u in a if not forward(u)]
        s1 = [v['outShin'] for v in b if not forward(v)]
        line('Z4', '%-12s leaving sideways and backward: mean %.2f (before %.2f), p90 %.1f (%.1f) mm' % (
            g, mean(s1), mean(s0), p90(s1), p90(s0)), mean(s1) <= mean(s0) + 1.5 and p90(s1) <= p90(s0) + 3.0)
        p0 = [r['inPelvis'] for r in a] + [r['outPelvis'] for r in a]
        p1 = [r['inPelvis'] for r in b] + [r['outPelvis'] for r in b]
        line('Z7', '%-12s pelvis: mean %.2f (before %.2f) mm' % (g, mean(p1), mean(p0)), mean(p1) <= mean(p0) + 0.3)
        u0 = [max(r['inUnder'], r['outUnder']) for r in a]
        u1 = [max(r['inUnder'], r['outUnder']) for r in b]
        line('Z8', '%-12s sole below the ground: mean %.2f (before %.2f) mm' % (g, mean(u1), mean(u0)),
             mean(u1) <= mean(u0) + 0.2)
    if fresh:
        big0, big1 = sum(r['inShin'] > 50.0 for r in allA), sum(r['inShin'] > 50.0 for r in allB)
        line('Z2', 'back in the stance over 50 mm: %d runs (before %d) of %d' % (big1, big0, len(allA)), 2 * big1 <= big0)
        f0 = [u['outShin'] for u in allA if forward(u)]
        f1 = [v['outShin'] for v in allB if forward(v)]
        line('Z3', 'leaving forward over all fresh runs: mean %.2f (before %.2f) mm' % (mean(f1), mean(f0)),
             mean(f1) <= mean(f0) - 2.0)
        big0, big1 = sum(r['outShin'] > 50.0 for r in allA), sum(r['outShin'] > 50.0 for r in allB)
        line('Z5', 'leaving over 50 mm: %d runs (before %d) of %d' % (big1, big0, len(allA)), big1 <= big0)
        for w, name in (('in', 'back'), ('out', 'leaving')):
            harder = sum(v[w + 'Shin'] - u[w + 'Shin'] > 5.0 for u, v in zip(allA, allB))
            softer = sum(v[w + 'Shin'] - u[w + 'Shin'] < -5.0 for u, v in zip(allA, allB))
            line('Z6', '%s: %d runs more than 5 mm softer than before, %d more than 5 mm harder, of %d' % (
                name, softer, harder, len(allA)), softer >= 3 * harder)
        deep0 = sum(max(r['inUnder'], r['outUnder']) > 5.0 for r in allA)
        deep1 = sum(max(r['inUnder'], r['outUnder']) > 5.0 for r in allB)
        line('Z8', 'a sole more than 5 mm below the ground in %d runs (before %d) of %d' % (deep1, deep0, len(allA)),
             deep1 <= deep0)
        p0 = max(max(r['inPelvis'], r['outPelvis']) for r in allA)
        p1 = max(max(r['inPelvis'], r['outPelvis']) for r in allB)
        line('Z7', 'pelvis at most %.1f (before %.1f) mm over all fresh runs' % (p1, p0), p1 <= p0 + 3.0)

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
    print('rule 224d', 'held' if ok else 'MISSED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
