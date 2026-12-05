# leave233.py old new group [group...]: two states over leave groups that check202.sh has measured, also with PEAK=1:
# the hardest shin jolt in the second after the figure leaves its stance by the way it walks in the stance, ahead up to
# 60 degrees from ahead, to the side up to 120, backward beyond; the runs over 50 mm by what the leg does whose shin
# jolts hardest, see PEAK in stance202.c: it stands, lifts, is in the first tenth of its swing, 0.1 to 0.4 or 0.4 to 0.7
# along it, late from 0.7 on, or lands; and how many runs jolt more than 5 and 10 mm more or less than before. Round
# 233 counted the hard runs by the way first: 145 of 173 left the stance backward. With the same state twice, its
# classes.
import json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W


def runs(state, group, tool):
    return [json.loads(l) for l in open(os.path.join(W, 'res', state, '%s.%s.jsonl' % (tool, group)))]


def kind(r):
    sw, along = r['swings'], r['along'][0]
    if sw == [0, 0, 0]:
        return 'stands'
    if sw[0] == 0:
        return 'lifts'
    if sw == [1, 1, 1]:
        return 'late' if along >= 0.7 else ('0.4 to 0.7' if along >= 0.4 else ('0.1 to 0.4' if along >= 0.1 else 'first tenth'))
    return 'lands' if sw[0] == 1 and sw[2] == 0 else 'other'


def way(r):
    angle = abs(float(r['walk'].split(':')[1]))
    return 'ahead' if angle < 60.0 else ('side' if angle <= 120.0 else 'back')


def main():
    old, new, groups = sys.argv[1], sys.argv[2], sys.argv[3:]
    P = []
    for g in groups:
        a, b = runs(old, g, 'peak202'), runs(new, g, 'peak202')
        assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b], g
        P += zip(a, b)
    mean = lambda x: sum(x) / len(x) if x else float('nan')
    print('%s -> %s, %d runs of %d groups' % (old, new, len(P), len(groups)))
    for w in ('all', 'ahead', 'side', 'back'):
        Q = [(u['jolt'], v['jolt']) for u, v in P if w == 'all' or way(u) == w]
        if Q:
            print('%-5s %4d runs  mean %.2f -> %.2f  over 50 mm %3d -> %3d  harder by 5 mm %3d, by 10 mm %3d  softer %3d, %3d' % (
                w, len(Q), mean([a for a, b in Q]), mean([b for a, b in Q]), sum(a > 50.0 for a, b in Q),
                sum(b > 50.0 for a, b in Q),
                sum(b > a + 5.0 for a, b in Q), sum(b > a + 10.0 for a, b in Q), sum(b < a - 5.0 for a, b in Q),
                sum(b < a - 10.0 for a, b in Q)))
    kinds = {}
    for u, v in P:
        if u['jolt'] > 50.0:
            k = kinds.setdefault(kind(u), [0, 0, [], [], 0])
            k[0] += 1
            k[2].append(u['jolt'])
            k[3].append(v['jolt'])
            k[4] += way(u) == 'back'
        if v['jolt'] > 50.0:
            kinds.setdefault(kind(v), [0, 0, [], [], 0])[1] += 1
    for name, (a, b, x, y, back) in sorted(kinds.items(), key=lambda kv: -kv[1][0]):
        text = '  %-11s over 50 mm %3d -> %3d' % (name, a, b)
        print(text + ('  backward %3d of them, these runs %.1f -> %.1f mm' % (back, mean(x), mean(y)) if a else ''))


main()
