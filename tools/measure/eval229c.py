# eval229c.py old new lib fresh [fresh...] -- known [known...] -- side:off [side:off...] -- leave [leave...] --
# knownside:knownoff [...] -- knownleave [knownleave...] -- catch [catch...]: the third rule of round 229,
# docs/Regeln/RULE229c.txt, written as eval229b.py was for the second, for a figure that walks to the side in a stance
# of its own up to 0.6 m/s across and faster from the stance of its gait, on states that check202.sh (with SPEED=1 for
# the speeds of the fresh groups) and check222.sh have measured: old, the round before, new, and lib, a round before the
# walk in the stance. Z1 to Z4 are those of eval229b.py over the fresh walk groups. A leave group steers the figure from
# its walk at another speed and back, see the groups of check202.sh: it leaves its stance for its gait where that speed
# is no slower than the stance walk speed of these groups, 1.1 m/s, and to the side where it is slower. Over the runs of
# the fresh leave groups whose walk goes more than 0.3 m/s across before the change and whose speed then is no slower
# than 1.1 m/s: P1 as in eval229b.py. Each pair side:off names a group that leaves to the side and one that walks off
# from the same walks at the same times: P2 leaving to the side in new, a shin jolts in the mean no more than walking
# off in old, more than 50 mm in no more than 1.1 times as many runs plus 2, back in the stance and the pelvis as it
# leaves no more in the mean, and the figure goes as fast as it is steered no later in the mean. S1 to S6 as in
# eval229b.py, S4 and S5 over the runs of the known leave groups no slower than 1.1 m/s; S7 the known pairs as P2 says.
import json, math, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W

# The stance walk speed of the leave groups, STANCE=1.1 in check202.sh: steered no slower, the figure leaves its stance
# for its gait as it always did
STANCE_WALK = 1.1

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
    offSide, leave = sys.argv[cuts[1] + 1:cuts[2]], sys.argv[cuts[2] + 1:cuts[3]]
    knownOffSide, knownLeave = sys.argv[cuts[3] + 1:cuts[4]], sys.argv[cuts[4] + 1:cuts[5]]
    catch = sys.argv[cuts[5] + 1:]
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
                w = u['walk'].split(':')
                if len(w) > 3 and float(w[3]) >= STANCE_WALK:
                    (fast if across(u) > 0.3 else slow).append((u, v))
        return fast, slow

    def sides(name, couples, what):
        # Leaving to the side in new against walking off from the same walks at the same times in old
        P = []
        for c in couples:
            g, h = c.split(':')
            a, b = runs(new, g), runs(old, h)
            assert a is not None and b is not None, c
            key = lambda r: (r['stance'],) + tuple(r['walk'].split(':')[i] for i in (0, 1, 2, 4, 5))
            off = {key(r): r for r in b}
            for r in a:
                w = r['walk'].split(':')
                assert len(w) > 3 and float(w[3]) < STANCE_WALK and key(r) in off, c
                P.append((off[key(r)], r))
        if not P:
            line(name, 'no run that leaves the stance to the side in the %s groups' % what, False)
            return
        o0, o1 = mean([u['outShin'] for u, v in P]), mean([v['outShin'] for u, v in P])
        n0, n1 = sum(u['outShin'] > 50.0 for u, v in P), sum(v['outShin'] > 50.0 for u, v in P)
        i0, i1 = mean([u['inShin'] for u, v in P]), mean([v['inShin'] for u, v in P])
        p0, p1 = mean([u['outPelvis'] for u, v in P]), mean([v['outPelvis'] for u, v in P])
        r0, r1 = mean([u['outReach'] for u, v in P]), mean([v['outReach'] for u, v in P])
        text = ('%s to the side %.2f (walking off %.2f) mm, over 50 mm %d (%d), back in %.2f (%.2f), pelvis %.2f (%.2f), '
                '%.3f (%.3f) s, %d')
        line(name, text % (what, o1, o0, n1, n0, i1, i0, p1, p0, r1, r0, len(P)),
             o1 <= o0 and n1 <= 1.1 * n0 + 2 and i1 <= i0 and p1 <= p0 and r1 <= r0)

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
    sides('P2', offSide, 'fresh')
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
    sides('S7', knownOffSide, 'known')
    print('rule 229c', 'held' if ok else 'MISSED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
