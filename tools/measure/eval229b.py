# eval229b.py old new lib fresh [fresh...] -- known [known...] -- leave [leave...] -- knownleave [knownleave...] --
# catch [catch...]: the second rule of round 229, docs/Regeln/RULE229b.txt, written as eval229.py was for the first, for
# a figure that walks to the side in a stance of its own faster than the 0.3 m/s it was held to, on states that
# check202.sh (with SPEED=1 for the speeds of the fresh groups) and check222.sh have measured: old, the round before,
# new, and lib, a round before the walk in the stance. A walk goes to the side where its angle is 60 to 120 degrees, its
# speed across more than 0.3 m/s and backward no more than 0.3 m/s, the speed the figure stays held to backward; under
# the first rule a walk at 116 degrees and 0.94 m/s went to the side and 0.72 of its speed. Over the side walks of the
# fresh groups: Z1 the figure goes at least 0.98 of the speed it is steered at in the mean and 0.95 in every run; Z2 a
# shin jolts in the mean no more than 1.5 mm more than the figure of the library on the same walks, the pelvis no more
# than 6.0 mm in the mean and 15 mm in any run, and a sole gets no deeper below the ground than before in the mean plus
# 0.2 mm; Z3 the pelvis gets no more than 10 mm lower than before in the mean and 50 mm in any run, the lowest of each
# walk against the figure of the library (field walkDip). Over the slanted walks of the fresh groups, the other walks
# more than 0.3 m/s across: Z4 a shin jolts no more than 3.0 mm more than before in the mean, the price of a harder
# first step the user accepted, and more than 50 mm in no more than 2 more runs, and those ahead, below 60 degrees, go
# at least 0.98 of the speed they are steered at in the mean. Over the runs of the fresh leave groups whose walk goes
# more than 0.3 m/s across before the change: P1 a shin jolts leaving the stance no more than 1.5 mm more than before in
# the mean, more than 50 mm in no more than 1.1 times as many runs plus 2, back in the stance no more than 0.2 mm more,
# and the figure goes as fast as it is steered no later in the mean. S1 the legs of the figure of the library are those
# of lib to the bit wherever lib has run the group; S2 every walk without a change of speed that goes no more than 0.3
# m/s across, fresh or known, is as before to the bit or jolts no more, a shin and the pelvis no more than 0.1 mm more,
# the pelvis no more than 1 mm lower and a sole no more than 0.1 mm deeper; S3 in the side walks of each known group a
# shin jolts no more than before or no more than 3.0 mm more than the figure of the library in the mean; S4 leaving the
# stance in the known leave groups out of walks no more than 0.3 m/s across, a shin jolts no more than 0.2 mm more in
# the mean, more than 50 mm in no more than 2 more runs; S5 out of walks more than 0.3 m/s across in the known leave
# groups as P1 says; S6 every hit of the catch groups ends as before, and in none a shin, the pelvis or a hand jolts
# more than 1.0 mm more.
import json, math, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W

LIBRARY = ['strideRef', 'pelvisJoltRef', 'shinJoltRef', 'slideRef', 'restTimeRef', 'skewRef', 'underRef']


def runs(state, group, tool='stance202'):
    path = os.path.join(W, 'res', state, '%s.%s.jsonl' % (tool, group))
    return [json.loads(l) for l in open(path)] if os.path.exists(path) else None


def mean(x):
    return sum(x) / len(x)


def across(r):
    w = r['walk'].split(':')
    return float(w[0]) * abs(math.sin(math.radians(float(w[1]))))


def back(r):
    w = r['walk'].split(':')
    return float(w[0]) * max(-math.cos(math.radians(float(w[1]))), 0.0)


def side(r):
    w = r['walk'].split(':')
    return len(w) == 3 and 60.0 <= abs(float(w[1])) <= 120.0 and across(r) > 0.3 and back(r) <= 0.3


def slant(r):
    w = r['walk'].split(':')
    return len(w) == 3 and across(r) > 0.3 and not side(r)


def pairs(old, new, group, tool='stance202'):
    a, b = runs(old, group, tool), runs(new, group, tool)
    assert a is not None and b is not None, group
    if tool == 'catch222':
        key = lambda r: (r['clip'], r['bone'], r['dir'], r['impulse'], r['keep'])
    else:
        key = lambda r: (r['stance'], r['walk'])
    assert [key(r) for r in a] == [key(r) for r in b], group
    return list(zip(a, b))


def main():
    cuts = [i for i, x in enumerate(sys.argv) if x == '--']
    old, new, lib = sys.argv[1], sys.argv[2], sys.argv[3]
    fresh, known = sys.argv[4:cuts[0]], sys.argv[cuts[0] + 1:cuts[1]]
    leave, knownLeave = sys.argv[cuts[1] + 1:cuts[2]], sys.argv[cuts[2] + 1:cuts[3]]
    catch = sys.argv[cuts[3] + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-110s %s' % (name, text, 'held' if passed else 'MISSED'))

    libCount = libSame = steady = steadySame = steadyWorse = 0

    def common(g, G):
        nonlocal libCount, libSame, steady, steadySame, steadyWorse
        c = runs(lib, g)
        if c is not None and [(r['stance'], r['walk']) for r in c] == [(r['stance'], r['walk']) for u, r in G]:
            for x, (u, v) in zip(c, G):
                libCount += 1
                libSame += all(x[k] == v[k] for k in LIBRARY)
        for u, v in G:
            if len(u['walk'].split(':')) == 3 and across(u) <= 0.3:
                steady += 1
                steadySame += u == v
                steadyWorse += u != v and ( v['shinJolt'] > u['shinJolt'] + 0.1 or v['pelvisJolt'] > u['pelvisJolt'] + 0.1 or
                                            v['walkDip'] > u['walkDip'] + 1.0 or v['under'] > u['under'] + 0.1 )

    A, shares, D, ahead = [], [], [], []
    for g in fresh:
        G = pairs(old, new, g)
        common(g, G)
        A += [(u, v) for u, v in G if side(u)]
        D += [(u, v) for u, v in G if slant(u)]
        for u, v in pairs(old, new, g, 'speed202'):
            w = u['walk'].split(':')
            if side(u):
                shares.append(v['along'] / float(w[0]))
            elif slant(u) and abs(float(w[1])) < 60.0:
                ahead.append(v['along'] / float(w[0]))
    if A and shares:
        line('Z1', 'to the side the figure goes %.3f of the speed it is steered at in the mean, %.3f at least, %d runs' % (
            mean(shares), min(shares), len(shares)), mean(shares) >= 0.98 and min(shares) >= 0.95)
        s1, sl = mean([v['shinJolt'] for u, v in A]), mean([v['shinJoltRef'] for u, v in A])
        p1, pm = mean([v['pelvisJolt'] for u, v in A]), max(v['pelvisJolt'] for u, v in A)
        u0, u1 = mean([u['under'] for u, v in A]), mean([v['under'] for u, v in A])
        text = 'a shin jolts %.2f (the library %.2f, before %.2f), the pelvis %.2f (%.1f at most), a sole %.2f (%.2f) mm below'
        line('Z2', text % (s1, sl, mean([u['shinJolt'] for u, v in A]), p1, pm, u1, u0),
             s1 <= sl + 1.5 and p1 <= 6.0 and pm <= 15.0 and u1 <= u0 + 0.2)
        d0, d1 = mean([u['walkDip'] for u, v in A]), mean([v['walkDip'] for u, v in A])
        deeper = max(v['walkDip'] - u['walkDip'] for u, v in A)
        line('Z3', 'the pelvis gets %.1f (before %.1f) mm lower than that of the library in the mean, %.1f mm more at most' % (
            d1, d0, deeper), d1 <= d0 + 10.0 and deeper <= 50.0)
    else:
        line('Z1', 'no fresh side walk', False)
    if D and ahead:
        d0, d1 = mean([u['shinJolt'] for u, v in D]), mean([v['shinJolt'] for u, v in D])
        h0, h1 = sum(u['shinJolt'] > 50.0 for u, v in D), sum(v['shinJolt'] > 50.0 for u, v in D)
        text = 'slanted a shin jolts %.2f (before %.2f) mm, over 50 mm in %d (%d) of %d runs, ahead %.3f of the speed, %d runs'
        line('Z4', text % (d1, d0, h1, h0, len(D), mean(ahead), len(ahead)),
             d1 <= d0 + 3.0 and h1 <= h0 + 2 and mean(ahead) >= 0.98)
    else:
        line('Z4', 'no fresh slanted walk', False)

    worse = []
    for g in known:
        G = pairs(old, new, g)
        common(g, G)
        K = [(u, v) for u, v in G if side(u)]
        if K:
            s0, s1 = mean([u['shinJolt'] for u, v in K]), mean([v['shinJolt'] for u, v in K])
            sl = mean([v['shinJoltRef'] for u, v in K])
            if s1 > max(sl + 3.0, s0):
                worse.append('%s %.2f (library %.2f)' % (g, s1, sl))

    def leaves(groups):
        fast, slow = [], []
        for g in groups:
            for u, v in pairs(old, new, g):
                if len(u['walk'].split(':')) > 3:
                    (fast if across(u) > 0.3 else slow).append((u, v))
        return fast, slow

    def harder(name, fast, what):
        if not fast:
            line(name, 'no leave run out of a side step in the %s groups' % what, False)
            return
        o0, o1 = mean([u['outShin'] for u, v in fast]), mean([v['outShin'] for u, v in fast])
        n0, n1 = sum(u['outShin'] > 50.0 for u, v in fast), sum(v['outShin'] > 50.0 for u, v in fast)
        i0, i1 = mean([u['inShin'] for u, v in fast]), mean([v['inShin'] for u, v in fast])
        r0, r1 = mean([u['outReach'] for u, v in fast]), mean([v['outReach'] for u, v in fast])
        text = '%s out of side steps %.2f (before %.2f) mm, over 50 mm %d (%d), back in %.2f (%.2f), at speed %.3f (%.3f) s, %d'
        line(name, text % (what, o1, o0, n1, n0, i1, i0, r1, r0, len(fast)),
             o1 <= o0 + 1.5 and n1 <= 1.1 * n0 + 2 and i1 <= i0 + 0.2 and r1 <= r0)

    harder('P1', leaves(leave)[0], 'fresh')
    fast, slow = leaves(knownLeave)
    line('S1', 'the legs of the figure of the library as in %s in %d of %d runs' % (lib, libSame, libCount),
         libSame == libCount and libCount > 0)
    line('S2', 'walks no more than 0.3 m/s across as before to the bit in %d of %d, the others jolting more in %d' % (
        steadySame, steady, steadyWorse), steady > 0 and steadyWorse == 0)
    line('S3', 'known groups where a shin jolts to the side more than before and 3.0 mm more than the library: %s' % (
        ', '.join(worse) if worse else 'none'), not worse)
    if slow:
        o0, o1 = mean([u['outShin'] for u, v in slow]), mean([v['outShin'] for u, v in slow])
        n0, n1 = sum(u['outShin'] > 50.0 for u, v in slow), sum(v['outShin'] > 50.0 for u, v in slow)
        line('S4', 'known out of walks no more than 0.3 m/s across %.2f (before %.2f) mm, over 50 mm %d (%d), %d runs' % (
            o1, o0, n1, n0, len(slow)), o1 <= o0 + 0.2 and n1 <= n0 + 2)
    else:
        line('S4', 'no leave run out of a slow walk', False)
    harder('S5', fast, 'known')
    hits = same = 0
    most = 0.0
    for g in catch:
        for u, v in pairs(old, new, g, 'catch222'):
            hits += 1
            same += u['outcome'] == v['outcome']
            most = max(most, max(v[k] - u[k] for k in ('shinJolt', 'pelvisJolt', 'handJolt')))
    line('S6', 'the hits end as before in %d of %d, %.1f mm harder at most' % (same, hits, most),
         hits > 0 and same == hits and most <= 1.0)
    print('rule 229b', 'held' if ok else 'MISSED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
