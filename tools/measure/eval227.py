# eval227.py old new lib fresh [fresh...] -- known [known...] -- leave [leave...]: the rule of round 227,
# docs/Regeln/RULE227.txt, for a figure that walks in a stance of its own (check202.sh, walks speed:angle:face with
# STANCE=1.1) on states that check202.sh and check222.sh have measured: old, the round before, new, and lib, a round
# before the walk in the stance. Over all fresh runs and per group: Z1 out of the aggressive stance of the demo a shin
# jolts at least 3.0 mm less than before in the mean, and in no run more than 2.0 mm more; Z2 per group no more than
# before in the mean; Z3 the pelvis jolts no more than 0.3 mm more in the mean, the root goes down no more than 1 mm
# more in the mean, and a sole gets no more than 0.2 mm deeper below the ground in the mean; Z4 the feet slide over the
# ground (field slide of stance202.c) no more than 1.5 times as far as before in the mean. S1 the legs of the figure of
# the library are those of lib to the bit wherever lib has run the known group; S2 in the known groups a shin jolts no
# more than before in the mean of the figure with the stance of its own per group; S3 every hit of check222.sh ends as
# before and a shin jolts in none more than 0.1 mm more; S4 leaving the stance and back in it (the leave groups, fields
# out... and in... of stance202.c) a shin jolts no more than 0.2 mm more in the mean and the pelvis no more than 3 mm
# more at most.
import json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W

LIBRARY = ['strideRef', 'pelvisJoltRef', 'shinJoltRef', 'slideRef', 'restTimeRef', 'skewRef', 'underRef']
CATCH = ['dev222', 'dev222k', 'fresh222', 'fresh222k']


def runs(state, group, tool='stance202'):
    path = os.path.join(W, 'res', state, '%s.%s.jsonl' % (tool, group))
    return [json.loads(l) for l in open(path)] if os.path.exists(path) else None


def mean(x):
    return sum(x) / len(x)


def aggro(r):
    return all(float(p) == 0.0 for p in r['stance'].split(':'))


def pairs(old, new, group):
    a, b = runs(old, group), runs(new, group)
    assert a is not None and b is not None, group
    assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
    return list(zip(a, b))


def main():
    cuts = [i for i, x in enumerate(sys.argv) if x == '--']
    old, new, lib = sys.argv[1], sys.argv[2], sys.argv[3]
    fresh, known, leave = sys.argv[4:cuts[0]], sys.argv[cuts[0] + 1:cuts[1]], sys.argv[cuts[1] + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-110s %s' % (name, text, 'held' if passed else 'MISSED'))

    P = []
    for g in fresh:
        G = pairs(old, new, g)
        P += G
        s0, s1 = mean([u['shinJolt'] for u, v in G]), mean([v['shinJolt'] for u, v in G])
        line('Z2', '%-12s a shin jolts %.2f (before %.2f) mm in the mean' % (g, s1, s0), s1 <= s0)
    if P:
        A = [(u, v) for u, v in P if aggro(u)]
        s0, s1 = mean([u['shinJolt'] for u, v in A]), mean([v['shinJolt'] for u, v in A])
        worst = max(v['shinJolt'] - u['shinJolt'] for u, v in A)
        line('Z1', 'out of the aggressive stance a shin jolts %.2f (before %.2f) mm, %.1f mm more at most, %d runs' % (
            s1, s0, worst, len(A)), s1 <= s0 - 3.0 and worst <= 2.0)
        p0, p1 = mean([u['pelvisJolt'] for u, v in P]), mean([v['pelvisJolt'] for u, v in P])
        d0, d1 = mean([u['rootDrop'] for u, v in P]), mean([v['rootDrop'] for u, v in P])
        u0, u1 = mean([u['under'] for u, v in P]), mean([v['under'] for u, v in P])
        line('Z3', 'pelvis %.2f (before %.2f), root down %.1f (%.1f), sole below the ground %.2f (%.2f) mm in the mean' % (
            p1, p0, d1, d0, u1, u0), p1 <= p0 + 0.3 and d1 <= d0 + 1.0 and u1 <= u0 + 0.2)
        l0, l1 = mean([u['slide'] for u, v in P]), mean([v['slide'] for u, v in P])
        line('Z4', 'the feet slide %.1f (before %.1f) mm in the mean' % (l1, l0), l1 <= 1.5 * l0)

    libCount = libSame = 0
    worse = []
    for g in known:
        G = pairs(old, new, g)
        c = runs(lib, g)
        if c is not None and [(r['stance'], r['walk']) for r in c] == [(r['stance'], r['walk']) for u, r in G]:
            for x, (u, v) in zip(c, G):
                libCount += 1
                libSame += all(x[k] == v[k] for k in LIBRARY)
        s0, s1 = mean([u['shinJolt'] for u, v in G]), mean([v['shinJolt'] for u, v in G])
        if s1 > s0:
            worse.append('%s %.2f (%.2f)' % (g, s1, s0))
    line('S1', 'the legs of the figure of the library as in %s in %d of %d known runs' % (lib, libSame, libCount),
         libSame == libCount and libCount > 0)
    line('S2', 'known groups where a shin jolts more in the mean: %s' % (', '.join(worse) if worse else 'none'),
         not worse)
    hits = same = harder = 0
    for g in CATCH:
        a, b = runs(old, g, 'catch222'), runs(new, g, 'catch222')
        if a is None or b is None:
            continue
        for u, v in zip(a, b):
            hits += 1
            same += u['outcome'] == v['outcome']
            harder += v['shinJolt'] > u['shinJolt'] + 0.1
    line('S3', 'the hits of check222.sh end as before in %d of %d, a shin jolts more in %d' % (same, hits, harder),
         hits > 0 and same == hits and harder == 0)
    L = []
    for g in leave:
        L += pairs(old, new, g)
    if L:
        o0, o1 = mean([u['outShin'] for u, v in L]), mean([v['outShin'] for u, v in L])
        i0, i1 = mean([u['inShin'] for u, v in L]), mean([v['inShin'] for u, v in L])
        q0 = max(max(u['outPelvis'], u['inPelvis']) for u, v in L)
        q1 = max(max(v['outPelvis'], v['inPelvis']) for u, v in L)
        line('S4', 'leaving %.2f (before %.2f), back in %.2f (%.2f) mm in the mean, the pelvis %.1f (%.1f) at most, %d runs' % (
            o1, o0, i1, i0, q1, q0, len(L)), o1 <= o0 + 0.2 and i1 <= i0 + 0.2 and q1 <= q0 + 3.0)
    print('rule 227', 'held' if ok else 'MISSED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
