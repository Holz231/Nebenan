#!/usr/bin/env python3
"""eval244.py [--lines=F1,P2,...] [--swing=set] old new [group...]: the rule of round 244, docs/Regeln/RULE244.txt.

With --swing it reads out/res/<variant>/swing244.<set>.txt of both variants (check244.sh): a figure that walks or runs
straight ahead after clips the library makes itself, with the knees of a clip bent farther in the swing. The lines
there: F1 how far of the way from where the ankle of a swinging foot came up before to where the clip has it the figure
lifts it running, and the same for the bend of the knee, F2 the same walking, F3 whether it stands and how its ankle
jolts beside before, F4 whether the swing stays where the clips are the gait of the library as it records it.

With groups it reads out/res/<variant>/human202.<group>.jsonl and stance202.<group>.jsonl of both (check202.sh, with
and without HUMAN=1), as eval243.py does, a figure with clips of its gait (fig) beside the figure of the library (lib).
The lines there: P1 how the pelvis of fig jolts beside before, P2 its shins, P3 how far its feet slide, P4 how far a
sole gets under the ground, P5 in how many runs a joint of a leg lies more than a degree past its limits and how far,
P6 how deep bones get into each other, P7 in how many runs a joint of trunk, head and arms lies past its limits, L1
whether pelvis and shins jolt as before where the clips are the gait of the library, S1 whether lib is the same in
every table. With --lines only those lines are judged, the others are shown. It exits with 1 if a judged line fails.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from human234 import BONES  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.environ.get('NB_MEASURE_OUT', os.path.join(HERE, 'out'))
UPPER = range(BONES.index('belly'), BONES.index('thigh left'))
LEGS = range(BONES.index('thigh left'), len(BONES))
failed = []
judged = None


def line(name, holds, text):
    if judged is not None and name not in judged:
        print('%-3s %-5s %s' % (name, 'shown', text))
        return
    print('%-3s %-5s %s' % (name, 'holds' if holds else 'FAILS', text))
    if not holds:
        failed.append(name)


def mean(values):
    return sum(values) / len(values) if values else 0.0


def swing_runs(variant, name):
    """The runs of a set of check244.sh: for each the speed, the kicks, what the clip has and what the figure does"""
    runs = []
    for text in open(os.path.join(OUT, 'res', variant, 'swing244.%s.txt' % name), encoding='utf-8').read().split('RUN ')[1:]:
        lines = text.split('\n')
        speed, kick, walk = (float(x) for x in lines[0].split())
        clip = [l.split() for l in lines if l.startswith('CLIP')][0]
        rows = [[float(x) for x in l.split()[1:]] for l in lines if l.startswith('U ')]
        stands = any(l.startswith('END stands') for l in lines)
        # once the figure is up to speed
        rows = [r for r in rows if r[0] >= 30 + 180]
        lifts, knees = [], []
        for off in (1, 7):
            z = [r[off + 5] for r in rows]
            moving = [abs(b - a) * 60.0 > 0.3 for a, b in zip(z, z[1:])] + [False]
            i = 0
            while i < len(rows):
                if moving[i]:
                    j = i
                    while j < len(rows) and moving[j]:
                        j += 1
                    if i > 0 and j < len(rows) and j - i >= 6:
                        lifts.append(max(r[off + 1] for r in rows[i:j]))
                        knees.append(max(r[off + 4] for r in rows[i:j]))
                    i = j
                else:
                    i += 1
        y, z = [r[2] for r in rows], [r[6] for r in rows]
        jolts = [1000.0 * ((y[k + 1] - 2 * y[k] + y[k - 1]) ** 2 + (z[k + 1] - 2 * z[k] + z[k - 1]) ** 2) ** 0.5
                 for k in range(1, len(rows) - 1)]
        runs.append(dict(speed=speed, kick=kick, walk=walk, stands=stands, clipLift=float(clip[8]), clipKnee=float(clip[9]),
                         lift=mean(lifts), knee=mean(knees), jolt=mean(jolts), hardest=max(jolts, default=0.0)))
    return runs


def way(old, new, clip):
    """How far of the way from old to clip new has come"""
    return (new - old) / (clip - old) if clip - old > 0.0 else 1.0


def swing_lines(old, new, name):
    a, b = swing_runs(old, name), swing_runs(new, name)
    assert [(r['speed'], r['kick'], r['walk']) for r in a] == [(r['speed'], r['kick'], r['walk']) for r in b]
    print('%s against %s: %d runs of swing244.%s' % (new, old, len(a), name))
    for label, runs, least, text in (
            ('F1', [i for i, r in enumerate(a) if r['kick'] > 0.0], 0.5, 'running'),
            ('F2', [i for i, r in enumerate(a) if r['kick'] == 0.0 and r['walk'] > 0.0], 0.25, 'walking')):
        lifts = [way(a[i]['lift'], b[i]['lift'], a[i]['clipLift']) for i in runs]
        knees = [way(a[i]['knee'], b[i]['knee'], a[i]['clipKnee']) for i in runs]
        far = all(a[i]['clipLift'] - a[i]['lift'] >= 0.03 and a[i]['clipKnee'] - a[i]['knee'] >= 5.0 for i in runs)
        line(label, bool(runs) and far and min(lifts) >= least and min(knees) >= least,
             '%s, %d runs: of the way to the clip the ankle comes %.2f at least, the knee %.2f, at least %.2f; the ankle %s '
             'cm, before %s, the clip %s; the knee %s degrees, before %s, the clip %s' % (
                 text, len(runs), min(lifts, default=0.0), min(knees, default=0.0), least,
                 ' '.join('%.1f' % (100 * b[i]['lift']) for i in runs), ' '.join('%.1f' % (100 * a[i]['lift']) for i in runs),
                 ' '.join('%.1f' % (100 * a[i]['clipLift']) for i in runs), ' '.join('%.0f' % b[i]['knee'] for i in runs),
                 ' '.join('%.0f' % a[i]['knee'] for i in runs), ' '.join('%.0f' % a[i]['clipKnee'] for i in runs)))
    jolt = max(y['jolt'] - x['jolt'] for x, y in zip(a, b))
    hard = max(y['hardest'] - x['hardest'] for x, y in zip(a, b))
    line('F3', all(r['stands'] for r in b) and jolt <= 1.0 and hard <= 8.0,
         'it stands in %d of %d runs; an ankle jolts %.1f mm more in the mean than before at most, at most 1.0, and its '
         'hardest jolt is %.1f mm harder at most, at most 8.0; the hardest %.1f mm, before %.1f' % (
             sum(r['stands'] for r in b), len(b), jolt, hard, max(r['hardest'] for r in b), max(r['hardest'] for r in a)))
    plain = [i for i, r in enumerate(a) if r['kick'] == 0.0 and r['walk'] == 0.0]
    lift = max((abs(b[i]['lift'] - a[i]['lift']) for i in plain), default=0.0)
    knee = max((abs(b[i]['knee'] - a[i]['knee']) for i in plain), default=0.0)
    line('F4', bool(plain) and lift <= 0.02 and knee <= 4.0,
         'after the gait of the library as clips, %d runs: the ankle comes up %.1f cm other than before at most, at most '
         '2.0, the knee bends %.1f degrees other, at most 4.0' % (len(plain), 100 * lift, knee))


def load(variant, table, groups):
    runs = []
    for g in groups:
        for text in open(os.path.join(OUT, 'res', variant, '%s202.%s.jsonl' % (table, g)), encoding='utf-8'):
            r = json.loads(text)
            r['group'] = g
            runs.append(r)
    return runs


def past(figure, bones):
    """The most the bones lie past the limits of their joints, in degrees"""
    return max(figure['past'][i] for i in bones)


def group_lines(old, new, groups):
    a, b = load(old, 'human', groups), load(new, 'human', groups)
    ja, jb = load(old, 'stance', groups), load(new, 'stance', groups)
    assert len(a) == len(b) == len(ja) == len(jb), 'the variants have run other runs'
    for u, v, x, y in zip(a, b, ja, jb):
        assert (u['stance'], u['walk']) == (v['stance'], v['walk']) == (x['stance'], x['walk']) == (y['stance'], y['walk'])
    n = len(a)
    print('%s against %s: %d runs of %d groups' % (new, old, n, len(groups)))
    px, py = [r['pelvisJolt'] for r in ja], [r['pelvisJolt'] for r in jb]
    line('P1', mean(py) <= mean(px) + 0.5 and max(py) <= max(px) + 3.0,
         'the pelvis jolts %.2f mm in the mean, before %.2f, at most %.2f; the most %.1f, before %.1f, at most %.1f; that of '
         'the library figure %.2f' % (mean(py), mean(px), mean(px) + 0.5, max(py), max(px), max(px) + 3.0,
                                      mean([r['pelvisJoltRef'] for r in jb])))
    sx, sy = [r['shinJolt'] for r in ja], [r['shinJolt'] for r in jb]
    line('P2', mean(sy) <= 1.15 * mean(sx) and max(sy) <= max(sx) + 5.0,
         'a shin jolts %.2f mm in the mean, before %.2f, at most %.2f; the most %.1f, before %.1f, at most %.1f; that of the '
         'library figure %.2f' % (mean(sy), mean(sx), 1.15 * mean(sx), max(sy), max(sx), max(sx) + 5.0,
                                  mean([r['shinJoltRef'] for r in jb])))
    lx, ly = [r['slide'] for r in ja], [r['slide'] for r in jb]
    line('P3', mean(ly) <= 1.1 * mean(lx) + 5.0,
         'the feet slide %.0f mm in the mean, before %.0f, at most %.0f; those of the library figure %.0f' % (
             mean(ly), mean(lx), 1.1 * mean(lx) + 5.0, mean([r['slideRef'] for r in jb])))
    ux, uy = max(r['under'] for r in ja), max(r['under'] for r in jb)
    line('P4', uy <= max(ux, 3.0), 'a sole gets %.1f mm under the ground at most, before %.1f, at most %.1f' % (
        uy, ux, max(ux, 3.0)))
    before, now = sum(past(r['fig'], LEGS) > 1.0 for r in a), sum(past(r['fig'], LEGS) > 1.0 for r in b)
    most, mostBefore = max(past(r['fig'], LEGS) for r in b), max(past(r['fig'], LEGS) for r in a)
    line('P5', now <= before and most <= mostBefore + 1.0,
         'a joint of a leg more than a degree past its limits in %d of %d runs, before %d; the most %.1f degrees, before '
         '%.1f, at most %.1f' % (now, n, before, most, mostBefore, mostBefore + 1.0))
    rise = max(v['fig']['deep'] - u['fig']['deep'] for u, v in zip(a, b))
    dx, dy = max(r['fig']['deep'] for r in a), max(r['fig']['deep'] for r in b)
    line('P6', rise <= 10.0 and dy <= dx + 5.0,
         'bones get %.1f mm into each other at most, before %.1f, at most %.1f; in a run %.1f mm deeper than before at most, '
         'at most 10.0' % (dy, dx, dx + 5.0, rise))
    before, now = sum(past(r['fig'], UPPER) > 1.0 for r in a), sum(past(r['fig'], UPPER) > 1.0 for r in b)
    line('P7', now == 0, 'a joint of trunk, head and arms more than a degree past its limits in %d of %d runs, before %d' % (
        now, n, before))
    line('L1', abs(mean(py) - mean(px)) <= 0.3 and mean(sy) <= mean(sx) + 1.0,
         'the pelvis jolts %.2f mm in the mean, before %.2f, within 0.3; a shin %.2f, before %.2f, at most %.2f' % (
             mean(py), mean(px), mean(sy), mean(sx), mean(sx) + 1.0))
    same = sum(u['lib'] == v['lib'] for u, v in zip(a, b)) + sum(
        all(p[k] == q[k] for k in p if k.endswith('Ref')) for p, q in zip(ja, jb))
    line('S1', same == 2 * n, 'lib: the figure of the library is the same in %d of %d tables of runs' % (same, 2 * n))


def main():
    global judged
    args = sys.argv[1:]
    swing = None
    while args and args[0].startswith('--'):
        if args[0].startswith('--lines='):
            judged = args.pop(0)[len('--lines='):].split(',')
        elif args[0].startswith('--swing='):
            swing = args.pop(0)[len('--swing='):]
        else:
            sys.exit('unknown option ' + args[0])
    old, new, groups = args[0], args[1], args[2:]
    if swing:
        swing_lines(old, new, swing)
    if groups:
        group_lines(old, new, groups)
    print('every line holds' if not failed else 'FAILED: ' + ' '.join(failed))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
