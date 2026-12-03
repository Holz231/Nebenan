# eval226.py old new lib fresh [fresh...] -- known [known...]: the rule of round 226, docs/Regeln/RULE226.txt, for a
# figure that walks in its own stance, nbFigureSteering::stanceWalkSpeed 1.1, changes to walking or running out of it at
# one of eight times a step apart and comes back to it (check202.sh, walks with speed:angle:face:change:from:to), on
# states that check202.sh and check222.sh have measured: old, the round before, new, and lib, a round before the walk in
# the stance. Turned stances are the aggressive stance of the demo and made stances whose foot behind turns out more
# than 45 degrees; a made stance whose foot behind turns out less than 43 degrees is a stance to guard. Running means to
# 3 m/s or faster out of the stance. In the second after the figure leaves its stance (fields out... of stance202.c) and
# in the second after it comes back (in...), over all fresh runs and per group, out of the turned stances at a run: Z1
# leaving sideways or backward, 60 degrees or more from ahead, a shin jolts at least 0.75 mm less than before in the
# mean and 1.0 mm less in the 90th percentile over all runs, and no more than 1.0 mm more in the mean per group; Z2
# leaving, no more than 0.8 times as many runs as before jolt over 50 mm, and at least 1.5 times as many runs jolt more
# than 5 mm less than before as more than 5 mm more. Out of all stances at a run: Z3 leaving forward, less than 60
# degrees from ahead, no more than 0.5 mm more in the mean over all runs and 2.0 mm per group; Z4 back in the stance no
# more than 0.5 mm more in the mean over all runs and 2.0 mm per group, and no more than 4 runs more over 50 mm; Z5 the
# pelvis jolts no more than 0.3 mm more in the mean over all runs and 1.0 mm per group, no more than 3 mm more at most,
# and over 40 mm in no more runs than before; Z6 a sole gets no more than 0.1 mm deeper below the ground in the mean
# over all runs and 0.4 mm per group, and more than 5 mm below it in no more than 2 runs more; Z7 out of the turned
# stances the figure goes 95 % as fast as it is steered out of the stance (outReach) no more than 0.17 s later than
# before in every run; Z8 walking out of the stance, slower than 3 m/s, a shin jolts no more than 0.5 mm more in the
# mean over all runs leaving and back in the stance. S1 in every run of the known groups the fields of the figure with
# the stance of its own are as before to the bit, S2 the legs of the figure of the library are those of lib to the bit
# wherever lib has run the group, S3 every hit of check222.sh is as before to the bit, and S4 out of the stances to
# guard no fresh run jolts more than 5 mm more leaving.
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


def turnOut(r):
    # how far the foot behind turns out in a made stance, back:ahead:wide:out:..., and the aggressive stance as 90
    parts = r['stance'].split(':')
    return 90.0 if all(float(p) == 0.0 for p in parts) else float(parts[3])


def turned(r):
    return turnOut(r) > 45.0


def guarded(r):
    return turnOut(r) < 43.0


def forward(r):
    return abs(float(r['walk'].split(':')[1])) < 60.0


def running(r):
    return float(r['walk'].split(':')[3]) >= 3.0


def own(r):
    return [k for k in r if not k.endswith('Ref') and k not in COMPARED]


def same(u, v):
    return all(u[k] == v[k] for k in own(u)) and set(u) == set(v)


def main():
    cut = sys.argv.index('--')
    old, new, lib, fresh, known = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:cut], sys.argv[cut + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-110s %s' % (name, text, 'held' if passed else 'MISSED'))

    pairs, walks = [], []
    guardCount = guardHarder = 0
    for g in fresh:
        a, b = runs(old, g), runs(new, g)
        assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
        for u, v in zip(a, b):
            if guarded(u):
                guardCount += 1
                guardHarder += v['outShin'] - u['outShin'] > 5.0
            if not running(u):
                walks.append((u, v))
        P = [(u, v) for u, v in zip(a, b) if running(u)]
        pairs += P
        if not P:
            continue
        s0 = [u['outShin'] for u, v in P if not forward(u) and turned(u)]
        s1 = [v['outShin'] for u, v in P if not forward(u) and turned(u)]
        if s0:
            line('Z1', '%-12s leaving sideways and backward: mean %.2f (before %.2f) mm' % (g, mean(s1), mean(s0)),
                 mean(s1) <= mean(s0) + 1.0)
        f0 = [u['outShin'] for u, v in P if forward(u)]
        f1 = [v['outShin'] for u, v in P if forward(u)]
        line('Z3', '%-12s leaving forward: mean %.2f (before %.2f) mm' % (g, mean(f1), mean(f0)),
             mean(f1) <= mean(f0) + 2.0)
        i0, i1 = [u['inShin'] for u, v in P], [v['inShin'] for u, v in P]
        line('Z4', '%-12s back in the stance: mean %.2f (before %.2f) mm' % (g, mean(i1), mean(i0)),
             mean(i1) <= mean(i0) + 2.0)
        p0 = [u['inPelvis'] for u, v in P] + [u['outPelvis'] for u, v in P]
        p1 = [v['inPelvis'] for u, v in P] + [v['outPelvis'] for u, v in P]
        line('Z5', '%-12s pelvis: mean %.2f (before %.2f) mm' % (g, mean(p1), mean(p0)), mean(p1) <= mean(p0) + 1.0)
        u0 = [max(u['inUnder'], u['outUnder']) for u, v in P]
        u1 = [max(v['inUnder'], v['outUnder']) for u, v in P]
        line('Z6', '%-12s sole below the ground: mean %.2f (before %.2f) mm' % (g, mean(u1), mean(u0)),
             mean(u1) <= mean(u0) + 0.4)
    if pairs:
        n = len(pairs)
        T = [(u, v) for u, v in pairs if turned(u)]
        s0 = [u['outShin'] for u, v in T if not forward(u)]
        s1 = [v['outShin'] for u, v in T if not forward(u)]
        line('Z1', 'out of the turned stances sideways and backward: mean %.2f (before %.2f), p90 %.1f (%.1f) mm, %d runs' % (
            mean(s1), mean(s0), p90(s1), p90(s0), len(s0)), mean(s1) <= mean(s0) - 0.75 and p90(s1) <= p90(s0) - 1.0)
        big0 = sum(u['outShin'] > 50.0 for u, v in T)
        big1 = sum(v['outShin'] > 50.0 for u, v in T)
        line('Z2', 'out of the turned stances over 50 mm: %d runs (before %d) of %d' % (big1, big0, len(T)),
             5 * big1 <= 4 * big0)
        harder = sum(v['outShin'] - u['outShin'] > 5.0 for u, v in T)
        softer = sum(v['outShin'] - u['outShin'] < -5.0 for u, v in T)
        line('Z2', 'out of the turned stances %d runs more than 5 mm softer than before, %d more than 5 mm harder, of %d' % (
            softer, harder, len(T)), 2 * softer >= 3 * harder)
        f0 = [u['outShin'] for u, v in pairs if forward(u)]
        f1 = [v['outShin'] for u, v in pairs if forward(u)]
        line('Z3', 'leaving forward over all fresh runs: mean %.2f (before %.2f) mm, %d runs' % (mean(f1), mean(f0), len(f0)),
             mean(f1) <= mean(f0) + 0.5)
        i0, i1 = [u['inShin'] for u, v in pairs], [v['inShin'] for u, v in pairs]
        big0 = sum(x > 50.0 for x in i0)
        big1 = sum(x > 50.0 for x in i1)
        line('Z4', 'back in the stance: mean %.2f (before %.2f) mm, over 50 mm in %d runs (before %d) of %d' % (
            mean(i1), mean(i0), big1, big0, n), mean(i1) <= mean(i0) + 0.5 and big1 <= big0 + 4)
        p0 = [u['inPelvis'] for u, v in pairs] + [u['outPelvis'] for u, v in pairs]
        p1 = [v['inPelvis'] for u, v in pairs] + [v['outPelvis'] for u, v in pairs]
        line('Z5', 'pelvis over all fresh runs: mean %.2f (before %.2f), at most %.1f (%.1f) mm' % (
            mean(p1), mean(p0), max(p1), max(p0)), mean(p1) <= mean(p0) + 0.3 and max(p1) <= max(p0) + 3.0)
        big0 = sum(max(u['inPelvis'], u['outPelvis']) > 40.0 for u, v in pairs)
        big1 = sum(max(v['inPelvis'], v['outPelvis']) > 40.0 for u, v in pairs)
        line('Z5', 'pelvis over 40 mm in %d runs (before %d) of %d' % (big1, big0, n), big1 <= big0)
        u0 = [max(u['inUnder'], u['outUnder']) for u, v in pairs]
        u1 = [max(v['inUnder'], v['outUnder']) for u, v in pairs]
        deep0, deep1 = sum(x > 5.0 for x in u0), sum(x > 5.0 for x in u1)
        line('Z6', 'sole below the ground: mean %.2f (before %.2f) mm, more than 5 mm in %d runs (before %d) of %d' % (
            mean(u1), mean(u0), deep1, deep0, n), mean(u1) <= mean(u0) + 0.1 and deep1 <= deep0 + 2)
        late = [v['outReach'] - u['outReach'] for u, v in pairs if turned(u)]
        line('Z7', 'out of the turned stances as fast as steered at most %.3f s later than before, %d runs later, of %d' % (
            max(late), sum(d > 0.0 for d in late), len(late)), max(late) <= 0.17)
    if walks:
        o0, o1 = mean([u['outShin'] for u, v in walks]), mean([v['outShin'] for u, v in walks])
        i0, i1 = mean([u['inShin'] for u, v in walks]), mean([v['inShin'] for u, v in walks])
        line('Z8', 'walking out: leaving mean %.2f (before %.2f), back in the stance %.2f (%.2f) mm, %d runs' % (
            o1, o0, i1, i0, len(walks)), o1 <= o0 + 0.5 and i1 <= i0 + 0.5)

    count = sameCount = 0
    libCount = libSame = 0
    for g in known:
        a, b, c = runs(old, g), runs(new, g), runs(lib, g)
        assert a is not None and b is not None, g
        assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
        for u, v in zip(a, b):
            count += 1
            sameCount += same(u, v)
        if c is not None and [(r['stance'], r['walk']) for r in c] == [(r['stance'], r['walk']) for r in b]:
            for u, v in zip(c, b):
                libCount += 1
                libSame += all(u[k] == v[k] for k in LIBRARY)
    line('S1', 'the figure with the stance of its own as before in %d of %d known runs' % (sameCount, count),
         sameCount == count)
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
    if fresh:
        line('S4', 'out of the stances to guard %d of %d fresh runs jolt more than 5 mm more leaving' % (guardHarder, guardCount),
             guardHarder == 0 and guardCount > 0)
    print('rule 226', 'held' if ok else 'MISSED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
