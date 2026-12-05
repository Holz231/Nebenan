# eval233.py old new lib leave [leave...] -- known [known...] -- catch [catch...]: the rule of round 233,
# docs/Regeln/RULE233.txt, on states that check202.sh, also with PEAK=1, and check222.sh have measured: old, the round
# before, new, and lib, a round before the walk in the stance. A leave group steers the figure from its walk in the
# stance at another speed and back. A run leaves backward where it walks in its stance more than 120 degrees from
# ahead. A run is of the topic where the shin that jolts hardest in the second after the figure is steered off is that
# of a foot 0.7 or more along its swing, see PEAK in stance202.c, and jolts more than 50 mm. Over every run of the fresh
# leave groups: Z1 the runs of the topic are at most half as many as before, at least 4 before, and none of them jolts
# harder than the hardest before. Z2 leaving backward a shin jolts less than before in the mean and more than 50 mm in
# at most three quarters as many runs, at least 8 before. Z3 leaving any other way it jolts no more than 0.1 mm more
# than before in the mean and more than 50 mm in no more than one more run. Z4 back in the stance a shin jolts no more
# than 0.1 mm more than before in the mean and more than 50 mm in no more than one more run; the pelvis leaving and back
# in no more than 0.1 mm more in the mean; a sole gets no more than 0.1 mm deeper below the ground leaving in the mean
# and the deepest no more than 1.0 mm deeper; and the figure goes as fast as it is steered no more than 0.005 s later in
# the mean. Z5 in no more than 3 of 100 runs a shin jolts leaving more than 5 mm more than before, in no more than 1 of
# 100 more than 10 mm more, and in at least twice as many it jolts more than 5 mm less. S1 the legs of the figure
# of the library are those of lib to the bit wherever lib has run the group; S2 in no walk without a change of speed of
# the known groups a shin jolts more than 2.0 mm more than before, the pelvis more than 1.0 mm more or a sole gets more
# than 1.0 mm deeper below the ground, and none of the three is more than 0.1 mm more in the mean; S3 in the known leave
# groups a shin jolts leaving the stance and back in it no more than 0.1 mm more than before in the mean, more than 50
# mm in no more than 2 more runs each; S4 every hit of the catch groups ends as before, and in none a shin, the pelvis
# or a hand jolts more than 1.0 mm more.
import json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W

LIBRARY = ['strideRef', 'pelvisJoltRef', 'shinJoltRef', 'slideRef', 'restTimeRef', 'skewRef', 'underRef']
# A run leaves backward where it walks in its stance more than this many degrees from ahead
BACK = 120.0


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


def back(r):
    return abs(float(r['walk'].split(':')[1])) > BACK


def topic(r):
    return r['swings'] == [1, 1, 1] and r['along'][0] >= 0.7 and r['jolt'] > 50.0


def main():
    cuts = [i for i, x in enumerate(sys.argv) if x == '--']
    old, new, lib = sys.argv[1], sys.argv[2], sys.argv[3]
    leave, known, catch = sys.argv[4:cuts[0]], sys.argv[cuts[0] + 1:cuts[1]], sys.argv[cuts[1] + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-124s %s' % (name, text, 'held' if passed else 'MISSED'))

    behind, other, peaks = [], [], []
    for g in leave:
        for u, v in pairs(old, new, g):
            assert change(u) is not None, g
            (behind if back(u) else other).append((u, v))
        peaks += pairs(old, new, g, 'peak202')
    P = behind + other
    if behind and other:
        t0, t1 = [u for u, v in peaks if topic(u)], [v for u, v in peaks if topic(v)]
        h0, h1 = max([r['jolt'] for r in t0] + [0.0]), max([r['jolt'] for r in t1] + [0.0])
        text = 'runs of the topic %d (before %d), the hardest %.1f (%.1f) mm, %d runs'
        line('Z1', text % (len(t1), len(t0), h1, h0, len(P)), len(t0) >= 4 and 2 * len(t1) <= len(t0) and h1 <= h0)
        o0, o1 = mean([u['outShin'] for u, v in behind]), mean([v['outShin'] for u, v in behind])
        n0, n1 = sum(u['outShin'] > 50.0 for u, v in behind), sum(v['outShin'] > 50.0 for u, v in behind)
        line('Z2', 'leaving backward %.2f (before %.2f) mm, over 50 mm %d (%d), %d runs' % (o1, o0, n1, n0, len(behind)),
             o1 < o0 and n0 >= 8 and 4 * n1 <= 3 * n0)
        s0, s1 = mean([u['outShin'] for u, v in other]), mean([v['outShin'] for u, v in other])
        m0, m1 = sum(u['outShin'] > 50.0 for u, v in other), sum(v['outShin'] > 50.0 for u, v in other)
        line('Z3', 'leaving another way %.2f (before %.2f) mm, over 50 mm %d (%d), %d runs' % (s1, s0, m1, m0, len(other)),
             s1 <= s0 + 0.1 and m1 <= m0 + 1)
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
        much = sum(v['outShin'] > u['outShin'] + 10.0 for u, v in P)
        softer = sum(v['outShin'] < u['outShin'] - 5.0 for u, v in P)
        text = ('a shin jolts leaving more than 5 mm more than before in %d, more than 10 mm more in %d, more than 5 mm less in '
                '%d of %d runs')
        line('Z5', text % (harder, much, softer, len(P)),
             100 * harder <= 3 * len(P) and 100 * much <= len(P) and softer >= 2 * harder)
    else:
        line('Z1', 'the fresh groups need runs that leave backward and runs that leave another way', False)

    libCount = libSame = steady = steadySame = 0
    rise = {'shinJolt': 0.0, 'pelvisJolt': 0.0, 'under': 0.0}
    sums = {k: [0.0, 0.0] for k in rise}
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
                for k in rise:
                    rise[k] = max(rise[k], v[k] - u[k])
                    sums[k][0] += u[k]
                    sums[k][1] += v[k]
            else:
                known0.append(u)
                known1.append(v)
    line('S1', 'the legs of the figure of the library as in %s in %d of %d runs' % (lib, libSame, libCount),
         libSame == libCount and libCount > 0)
    means = {k: (sums[k][1] - sums[k][0]) / max(steady, 1) for k in rise}
    text = ('walks without a change of speed: at most %.1f mm more of a shin, %.1f of the pelvis, a sole %.1f mm deeper; in the '
            'mean %+.2f, %+.2f and %+.2f mm; %d of %d as before to the bit')
    line('S2', text % (rise['shinJolt'], rise['pelvisJolt'], rise['under'], means['shinJolt'], means['pelvisJolt'],
                       means['under'], steadySame, steady),
         steady > 0 and rise['shinJolt'] <= 2.0 and rise['pelvisJolt'] <= 1.0 and rise['under'] <= 1.0 and
         all(means[k] <= 0.1 for k in rise))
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
    print('rule 233', 'held' if ok else 'MISSED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
