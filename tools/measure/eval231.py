# eval231.py old new lib leave [leave...] -- known [known...] -- catch [catch...]: the rule of round 231,
# docs/Regeln/RULE231.txt, on states that check202.sh, also with PEAK=1, and check222.sh have measured: old, the round
# before, new, and lib, a round before the walk in the stance. A leave group steers the figure from its walk at another
# speed and back: slower than the stance walk speed of these groups, 1.1 m/s, it leaves its stance to the side, no
# slower it walks or runs off. A run is of the topic where the shin that jolts hardest in the second after the figure is
# steered off is that of a foot 0.1 to 0.4 along its swing, see PEAK in stance202.c, and jolts more than 45 mm. Over
# every run of the fresh leave groups: Z1 the runs of the topic are at most half as many as before, at least 4 before,
# and none of them jolts harder than the hardest before. Z2 walking and running off a shin jolts leaving the stance less
# than before in the mean and more than 50 mm in no more runs. Z3 leaving to the side it jolts no more than before in
# the mean. Z4 back in the stance a shin jolts no more than 0.1 mm more than before in the mean and more than 50 mm in
# no more than one more run; the pelvis leaving and back in no more than 0.1 mm more in the mean; a sole gets no more
# than 0.1 mm deeper below the ground leaving in the mean and the deepest no more than 1.0 mm deeper; and the figure
# goes as fast as it is steered no more than 0.005 s later in the mean. Z5 in no more than 1 of 100 runs a shin jolts
# leaving more than 5 mm more than before. S1 the legs of the figure of the library are those of lib to the bit wherever
# lib has run the group; S2 every walk without a change of speed in the known groups is as before to the bit; S3 in the
# known leave groups a shin jolts leaving the stance and back in it no more than 0.1 mm more than before in the mean,
# more than 50 mm in no more than 2 more runs each; S4 every hit of the catch groups ends as before, and in none a shin,
# the pelvis or a hand jolts more than 1.0 mm more.
import json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W

LIBRARY = ['strideRef', 'pelvisJoltRef', 'shinJoltRef', 'slideRef', 'restTimeRef', 'skewRef', 'underRef']
# The stance walk speed of the leave groups, STANCE=1.1 in check202.sh
STANCE_WALK = 1.1


def runs(state, group, tool='stance202'):
    path = os.path.join(W, 'res', state, '%s.%s.jsonl' % (tool, group))
    return [json.loads(l) for l in open(path)] if os.path.exists(path) else None


def mean(x):
    return sum(x) / len(x)


def pairs(old, new, group, tool='stance202'):
    a, b = runs(old, group, tool), runs(new, group, tool)
    assert a is not None and b is not None, (tool, group)
    if tool == 'catch222':
        key = lambda r: (r['clip'], r['bone'], r['dir'], r['impulse'], r['keep'])
    else:
        key = lambda r: (r['stance'], r['walk'])
    assert [key(r) for r in a] == [key(r) for r in b], (tool, group)
    return list(zip(a, b))


def change(r):
    w = r['walk'].split(':')
    return float(w[3]) if len(w) > 3 else None


def topic(r):
    return r['swings'] == [1, 1, 1] and 0.1 <= r['along'][0] < 0.4 and r['jolt'] > 45.0


def main():
    cuts = [i for i, x in enumerate(sys.argv) if x == '--']
    old, new, lib = sys.argv[1], sys.argv[2], sys.argv[3]
    leave, known, catch = sys.argv[4:cuts[0]], sys.argv[cuts[0] + 1:cuts[1]], sys.argv[cuts[1] + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-116s %s' % (name, text, 'held' if passed else 'MISSED'))

    side, off, peaks = [], [], []
    for g in leave:
        for u, v in pairs(old, new, g):
            to = change(u)
            assert to is not None, g
            (side if to < STANCE_WALK else off).append((u, v))
        peaks += pairs(old, new, g, 'peak202')
    P = side + off
    if side and off:
        t0, t1 = [u for u, v in peaks if topic(u)], [v for u, v in peaks if topic(v)]
        h0, h1 = max([r['jolt'] for r in t0] + [0.0]), max([r['jolt'] for r in t1] + [0.0])
        text = 'runs of the topic %d (before %d), the hardest %.1f (%.1f) mm, %d runs'
        line('Z1', text % (len(t1), len(t0), h1, h0, len(P)), len(t0) >= 4 and 2 * len(t1) <= len(t0) and h1 <= h0)
        o0, o1 = mean([u['outShin'] for u, v in off]), mean([v['outShin'] for u, v in off])
        n0, n1 = sum(u['outShin'] > 50.0 for u, v in off), sum(v['outShin'] > 50.0 for u, v in off)
        line('Z2', 'walking and running off %.2f (before %.2f) mm, over 50 mm %d (%d), %d runs' % (o1, o0, n1, n0, len(off)),
             o1 < o0 and n1 <= n0)
        s0, s1 = mean([u['outShin'] for u, v in side]), mean([v['outShin'] for u, v in side])
        line('Z3', 'leaving to the side %.2f (before %.2f) mm, %d runs' % (s1, s0, len(side)), s1 <= s0)
        i0, i1 = mean([u['inShin'] for u, v in P]), mean([v['inShin'] for u, v in P])
        k0, k1 = sum(u['inShin'] > 50.0 for u, v in P), sum(v['inShin'] > 50.0 for u, v in P)
        p0, p1 = mean([u['outPelvis'] for u, v in P]), mean([v['outPelvis'] for u, v in P])
        q0, q1 = mean([u['inPelvis'] for u, v in P]), mean([v['inPelvis'] for u, v in P])
        d0, d1 = mean([u['outUnder'] for u, v in P]), mean([v['outUnder'] for u, v in P])
        e0, e1 = max(u['outUnder'] for u, v in P), max(v['outUnder'] for u, v in P)
        r0, r1 = mean([u['outReach'] for u, v in P]), mean([v['outReach'] for u, v in P])
        text = ('back in %.2f (before %.2f) mm, over 50 mm %d (%d); the pelvis %.2f (%.2f) and %.2f (%.2f) mm; a sole %.2f '
                '(%.2f), at most %.1f (%.1f) mm; as fast after %.3f (%.3f) s')
        line('Z4', text % (i1, i0, k1, k0, p1, p0, q1, q0, d1, d0, e1, e0, r1, r0),
             i1 <= i0 + 0.1 and k1 <= k0 + 1 and p1 <= p0 + 0.1 and q1 <= q0 + 0.1 and d1 <= d0 + 0.1 and e1 <= e0 + 1.0 and
             r1 <= r0 + 0.005)
        harder = sum(v['outShin'] > u['outShin'] + 5.0 for u, v in P)
        line('Z5', 'a shin jolts leaving more than 5 mm more than before in %d of %d runs' % (harder, len(P)),
             100 * harder <= len(P))
    else:
        line('Z1', 'the fresh groups need side leaves and walking or running off', False)

    libCount = libSame = steady = steadySame = 0
    known0, known1 = [], []
    for g in known:
        G = pairs(old, new, g)
        c = runs(lib, g)
        if c is not None and [(r['stance'], r['walk']) for r in c] == [(r['stance'], r['walk']) for u, r in G]:
            for x, (u, v) in zip(c, G):
                libCount += 1
                libSame += all(x[k] == v[k] for k in LIBRARY)
        for u, v in G:
            if change(u) is None:
                steady += 1
                steadySame += u == v
            else:
                known0.append(u)
                known1.append(v)
    line('S1', 'the legs of the figure of the library as in %s in %d of %d runs' % (lib, libSame, libCount),
         libSame == libCount and libCount > 0)
    line('S2', 'walks without a change of speed as before to the bit in %d of %d' % (steadySame, steady),
         steady > 0 and steadySame == steady)
    if known0:
        o0, o1 = mean([r['outShin'] for r in known0]), mean([r['outShin'] for r in known1])
        i0, i1 = mean([r['inShin'] for r in known0]), mean([r['inShin'] for r in known1])
        n0, n1 = sum(r['outShin'] > 50.0 for r in known0), sum(r['outShin'] > 50.0 for r in known1)
        k0, k1 = sum(r['inShin'] > 50.0 for r in known0), sum(r['inShin'] > 50.0 for r in known1)
        text = 'known leaving %.2f (before %.2f), over 50 mm %d (%d), back in %.2f (%.2f), over 50 mm %d (%d), %d runs'
        line('S3', text % (o1, o0, n1, n0, i1, i0, k1, k0, len(known0)),
             o1 <= o0 + 0.1 and i1 <= i0 + 0.1 and n1 <= n0 + 2 and k1 <= k0 + 2)
    else:
        line('S3', 'no known leave run', False)
    hits = same = 0
    most = 0.0
    for g in catch:
        for u, v in pairs(old, new, g, 'catch222'):
            hits += 1
            same += u['outcome'] == v['outcome']
            most = max(most, max(v[k] - u[k] for k in ('shinJolt', 'pelvisJolt', 'handJolt')))
    line('S4', 'the hits end as before in %d of %d, %.1f mm harder at most' % (same, hits, most),
         hits > 0 and same == hits and most <= 1.0)
    print('rule 231', 'held' if ok else 'MISSED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
