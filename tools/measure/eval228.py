# eval228.py old new lib fresh [fresh...] -- known [known...] -- leave [leave...] -- catch [catch...]: the rule of round
# 228, docs/Regeln/RULE228.txt, for a figure whose idle clip loops with a seam, the aggressive stance of the demo
# (check202.sh with CLIP=1 and clip 1 of check222.sh), on states that check202.sh and check222.sh have measured: old,
# the round before, new, and lib, a round before the walk in the stance. Over all fresh runs out of the aggressive
# stance: Z1 the pelvis jolts at least 3.0 mm less than before in the mean, and in no run more than 0.5 mm more; Z2 a
# hand jolts at least 2.0 mm less in the mean, and in no run more than 1.0 mm more; Z3 per group a shin jolts no more
# than 0.2 mm more in the mean, and in no run more than 2.0 mm more; Z4 the feet slide no more than 2 % farther in the
# mean, a sole gets no more than 0.1 mm deeper below the ground and the root goes down no more than 1 mm more in the
# mean. S1 the legs of the figure of the library are those of lib to the bit wherever lib has run the group; S2 every
# run out of a made stance, fresh or known, is as before to the bit, and in the known groups out of the aggressive
# stance a shin jolts no more than 0.2 mm more in the mean per group; S3 every hit of the catch groups ends as before,
# every hit in the fighting stance of the demo (clip 2) is as before to the bit, and in none a shin, the pelvis or a
# hand jolts more than 1.0 mm more; S4 leaving the stance and back in it (the leave groups, fields out... and in... of
# stance202.c) a shin jolts no more than 0.2 mm more in the mean, the pelvis no more than 3 mm more at most, and no more
# than 2 more runs leave with a shin over 50 mm than before.
import json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W

LIBRARY = ['strideRef', 'pelvisJoltRef', 'shinJoltRef', 'slideRef', 'restTimeRef', 'skewRef', 'underRef']


def runs(state, group, tool='stance202'):
    path = os.path.join(W, 'res', state, '%s.%s.jsonl' % (tool, group))
    return [json.loads(l) for l in open(path)] if os.path.exists(path) else None


def mean(x):
    return sum(x) / len(x)


def aggro(r):
    return all(float(p) == 0.0 for p in r['stance'].split(':'))


def pairs(old, new, group, tool='stance202'):
    a, b = runs(old, group, tool), runs(new, group, tool)
    assert a is not None and b is not None, group
    if tool == 'stance202':
        assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
    else:
        key = lambda r: (r['clip'], r['bone'], r['dir'], r['impulse'], r['keep'])
        assert [key(r) for r in a] == [key(r) for r in b]
    return list(zip(a, b))


def main():
    cuts = [i for i, x in enumerate(sys.argv) if x == '--']
    old, new, lib = sys.argv[1], sys.argv[2], sys.argv[3]
    fresh, known = sys.argv[4:cuts[0]], sys.argv[cuts[0] + 1:cuts[1]]
    leave, catch = sys.argv[cuts[1] + 1:cuts[2]], sys.argv[cuts[2] + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-110s %s' % (name, text, 'held' if passed else 'MISSED'))

    A = []
    made = madeSame = 0
    libCount = libSame = 0

    def library(g, G):
        nonlocal libCount, libSame
        c = runs(lib, g)
        if c is not None and [(r['stance'], r['walk']) for r in c] == [(r['stance'], r['walk']) for u, r in G]:
            for x, (u, v) in zip(c, G):
                libCount += 1
                libSame += all(x[k] == v[k] for k in LIBRARY)

    group = []
    for g in fresh:
        G = pairs(old, new, g)
        library(g, G)
        for u, v in G:
            if not aggro(u):
                made += 1
                madeSame += u == v
        F = [(u, v) for u, v in G if aggro(u)]
        if F:
            A += F
            s0, s1 = mean([u['shinJolt'] for u, v in F]), mean([v['shinJolt'] for u, v in F])
            group.append((g, s0, s1, len(F)))
    if A:
        p0, p1 = mean([u['pelvisJolt'] for u, v in A]), mean([v['pelvisJolt'] for u, v in A])
        worst = max(v['pelvisJolt'] - u['pelvisJolt'] for u, v in A)
        line('Z1', 'out of the aggressive stance the pelvis jolts %.2f (before %.2f) mm, %.1f mm more at most, %d runs' % (
            p1, p0, worst, len(A)), p1 <= p0 - 3.0 and worst <= 0.5)
        h0, h1 = mean([u['handJolt'] for u, v in A]), mean([v['handJolt'] for u, v in A])
        worst = max(v['handJolt'] - u['handJolt'] for u, v in A)
        line('Z2', 'a hand jolts %.2f (before %.2f) mm in the mean, %.1f mm more at most' % (h1, h0, worst),
             h1 <= h0 - 2.0 and worst <= 1.0)
        worst = max(v['shinJolt'] - u['shinJolt'] for u, v in A)
        text = ', '.join('%s %.2f (%.2f)' % (g, s1, s0) for g, s0, s1, n in group)
        line('Z3', 'a shin jolts %s mm in the mean, %.1f mm more at most' % (text, worst),
             all(s1 <= s0 + 0.2 for g, s0, s1, n in group) and worst <= 2.0)
        l0, l1 = mean([u['slide'] for u, v in A]), mean([v['slide'] for u, v in A])
        u0, u1 = mean([u['under'] for u, v in A]), mean([v['under'] for u, v in A])
        d0, d1 = mean([u['rootDrop'] for u, v in A]), mean([v['rootDrop'] for u, v in A])
        text = 'the feet slide %.1f (before %.1f), sole below the ground %.2f (%.2f), root down %.1f (%.1f) mm in the mean'
        line('Z4', text % (l1, l0, u1, u0, d1, d0), l1 <= 1.02 * l0 and u1 <= u0 + 0.1 and d1 <= d0 + 1.0)
    else:
        line('Z1', 'no fresh run out of the aggressive stance', False)

    worse = []
    for g in known:
        G = pairs(old, new, g)
        library(g, G)
        for u, v in G:
            if not aggro(u):
                made += 1
                madeSame += u == v
        K = [(u, v) for u, v in G if aggro(u)]
        if K:
            s0, s1 = mean([u['shinJolt'] for u, v in K]), mean([v['shinJolt'] for u, v in K])
            if s1 > s0 + 0.2:
                worse.append('%s %.2f (%.2f)' % (g, s1, s0))
    line('S1', 'the legs of the figure of the library as in %s in %d of %d runs' % (lib, libSame, libCount),
         libSame == libCount and libCount > 0)
    line('S2', 'runs out of made stances as before to the bit in %d of %d; known groups where a shin jolts more: %s' % (
        madeSame, made, ', '.join(worse) if worse else 'none'), madeSame == made and made > 0 and not worse)

    hits = same = fight = fightSame = 0
    most = 0.0
    for g in catch:
        for u, v in pairs(old, new, g, 'catch222'):
            hits += 1
            same += u['outcome'] == v['outcome']
            if u['clip'] == 2:
                fight += 1
                fightSame += u == v
            most = max(most, max(v[k] - u[k] for k in ('shinJolt', 'pelvisJolt', 'handJolt')))
    line('S3', 'the hits end as before in %d of %d, in the fighting stance to the bit in %d of %d, %.1f mm harder at most' % (
        same, hits, fightSame, fight, most), hits > 0 and same == hits and fightSame == fight and most <= 1.0)

    L = []
    for g in leave:
        L += pairs(old, new, g)
    if L:
        o0, o1 = mean([u['outShin'] for u, v in L]), mean([v['outShin'] for u, v in L])
        i0, i1 = mean([u['inShin'] for u, v in L]), mean([v['inShin'] for u, v in L])
        q0 = max(max(u['outPelvis'], u['inPelvis']) for u, v in L)
        q1 = max(max(v['outPelvis'], v['inPelvis']) for u, v in L)
        n0, n1 = sum(u['outShin'] > 50.0 for u, v in L), sum(v['outShin'] > 50.0 for u, v in L)
        text = 'leaving %.2f (before %.2f), back in %.2f (%.2f) mm, the pelvis %.1f (%.1f) at most, over 50 mm %d (%d), %d runs'
        line('S4', text % (o1, o0, i1, i0, q1, q0, n1, n0, len(L)),
             o1 <= o0 + 0.2 and i1 <= i0 + 0.2 and q1 <= q0 + 3.0 and n1 <= n0 + 2)
    else:
        line('S4', 'no leave group', False)
    print('rule 228', 'held' if ok else 'MISSED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
