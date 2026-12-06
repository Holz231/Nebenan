#!/usr/bin/env python3
"""eval245.py [--lines=F1,P2,...] [--swing=set] [--same=group,...] old new [group...]: the rule of round 245,
docs/Regeln/RULE245.txt.

With --swing it reads out/res/<variant>/swing245.<set>.txt of both variants (check245.sh): a figure that walks or runs
straight ahead after clips the library makes itself, changed as style245.h says. What the left leg does in a swing is
set against what the changed clip has it do more than the clip as the library made it, see OWN in swing245.c, in the
mean over the updates that have the ankle more than 5 cm over where it stands, the foot in the air: the bend of the
knee, how far the thigh points ahead, how far the toes point down and how high the ankle is. Of each the leg should do
about as much more than before as the clip does more. A measure counts where the clip differs by at least 3 degrees
at the knee and the toes, 2 degrees at the thigh or 1.5 cm at the ankle. The lines there: V1 whether the changed
clips keep their own soles over their ground, F1 how much of what the clips do more the leg does running, with the
marks of the clips where the library has them, F2 the same walking, F3 whether the figure stands and how its ankle jolts
beside before and beside what the ankle of the clip itself jolts more, with the marks moved too, F4 whether every line
of a run is the same as before where the clips are the gait of the library as it records it, F5 how much of what the
clips do more the leg does where their marks are moved, F6 how far it leaves what it did before where the marks are
moved and nothing else.

With groups it reads out/res/<variant>/human202.<group>.jsonl and stance202.<group>.jsonl of both (check202.sh, with
and without HUMAN=1), as eval244.py does, a figure with clips of its gait (fig) beside the figure of the library (lib).
The lines there: V2 whether the changed clips keep their soles over their ground, P1 how the pelvis of fig jolts beside
before, P2 its shins, beside before and what the knees of the clips themselves jolt more, P3 how far its feet slide, P4
how far a sole gets under the ground, P5 in how many runs a joint of a leg lies more than a degree past its limits and
how far, P6 how deep bones get into each other, P7 in how many runs a joint of trunk, head and arms lies past its
limits, S1 whether lib is the same in every table. With --same the tables of those groups, whose clips are the gait of
the library as it records it, are compared byte for byte: T1. With --lines only those lines are judged, the others are
shown. It exits with 1 if a judged line fails.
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


# what a leg does in a swing: its name, its place in OWN, its unit, how to print it and the least the clip must differ
MEASURES = (('knee', 7, 'degrees', 1.0, '%.1f', 3.0), ('thigh', 8, 'degrees', 1.0, '%.1f', 2.0),
            ('toes', 9, 'degrees', 1.0, '%.1f', 3.0), ('ankle', 10, 'cm', 100.0, '%.1f', 0.015))
AIR = 0.05


def swing_runs(variant, name):
    """The runs of a set of check245.sh: the run, what the clips have and what the left leg of the figure does"""
    runs = []
    for text in open(os.path.join(OUT, 'res', variant, 'swing245.%s.txt' % name), encoding='utf-8').read().split('RUN ')[1:]:
        lines = text.split('\n')
        speed, kick, lift, toe, shift, walk = (float(x) for x in lines[0].split())
        own = {l.split()[1]: [float(x) for x in l.split()[2:]] for l in lines if l.startswith('OWN')}
        used = [l for l in lines if l.startswith('U ')]
        rows = [[float(x) for x in l.split()[1:]] for l in used]
        stands = any(l.startswith('END stands') for l in lines)
        # once the figure is up to speed
        rows = [r for r in rows if r[0] >= 30 + 180]
        z = [r[6] for r in rows]
        moving = [abs(b - a) * 60.0 > 0.3 for a, b in zip(z, z[1:])] + [False]
        knees, ankles = [], []
        i = 0
        while i < len(rows):
            if moving[i]:
                j = i
                while j < len(rows) and moving[j]:
                    j += 1
                if i > 0 and j < len(rows) and j - i >= 6:
                    knees.append(max(r[5] for r in rows[i:j]))
                    ankles.append(max(r[2] for r in rows[i:j]))
                i = j
            else:
                i += 1
        y = [r[2] for r in rows]
        jolts = [1000.0 * ((y[k + 1] - 2 * y[k] + y[k - 1]) ** 2 + (z[k + 1] - 2 * z[k] + z[k - 1]) ** 2) ** 0.5
                 for k in range(1, len(rows) - 1)]
        clip = own['run' if speed > 3.2 else 'walk']
        air = [r for r in rows if r[2] > AIR]
        runs.append(dict(speed=speed, style=(kick, lift, toe), shift=shift, walk=walk, stands=stands, lines=used,
                         plain=clip[:11], styled=clip[11:], under=max(c[11] for c in own.values()),
                         kneeTop=mean(knees), ankleTop=mean(ankles), knee=mean([r[5] for r in air]),
                         thigh=mean([r[7] for r in air]), toes=mean([r[4] for r in air]), ankle=mean([r[2] for r in air]),
                         jolt=mean(jolts), hardest=max(jolts, default=0.0)))
    return runs


def shares(x, y):
    """Of what the clip of a run does more than the clip as the library made it, how much the leg does more than before:
    for each measure the clip differs in enough, its name, the share and how to say it"""
    out = []
    for name, at, unit, scale, form, least in MEASURES:
        more = y['styled'][at] - y['plain'][at]
        if abs(more) >= least:
            said = ('%s ' + form + ' %s, before ' + form + ', the clip ' + form + ' more') % (
                name, scale * y[name], unit, scale * x[name], scale * more)
            out.append((name, (y[name] - x[name]) / more, said))
    return out


def follow(name, a, b, runs, low, high, what):
    got = [(s, said, y) for x, y in zip(a, b) if y in runs for _, s, said in shares(x, y)]
    least = min(got, default=(0.0, 'no run', None), key=lambda g: g[0])
    most = max(got, default=(0.0, 'no run', None), key=lambda g: g[0])
    line(name, bool(got) and least[0] >= low and most[0] <= high,
         '%s, %d runs, %d measures: of what the clips do more the leg does %.2f at least and %.2f at most, at least %.2f and '
         'at most %.2f; the least: %s; the most: %s' % (what, len(runs), len(got), least[0], most[0], low, high, least[1],
                                                       most[1]))


def swing_lines(old, new, name):
    a, b = swing_runs(old, name), swing_runs(new, name)
    assert [(r['speed'], r['style'], r['shift']) for r in a] == [(r['speed'], r['style'], r['shift']) for r in b]
    print('%s against %s: %d runs of swing245.%s' % (new, old, len(b), name))
    under = max(r['under'] for r in b)
    line('V1', under <= 1.0, 'the soles of the changed clips get %.2f mm under their own ground at most, at most 1.0' % under)
    styled = [r for r in b if any(r['style'])]
    follow('F1', a, b, [r for r in styled if r['shift'] == 0.0 and r['speed'] > 3.2], 0.75, 1.25, 'running')
    follow('F2', a, b, [r for r in styled if r['shift'] == 0.0 and r['speed'] <= 3.2], 0.75, 1.25, 'walking')
    over = max(y['jolt'] - x['jolt'] - max(y['styled'][3] - y['plain'][3], 0.0) for x, y in zip(a, b))
    hard = max(y['hardest'] - x['hardest'] for x, y in zip(a, b) if y['shift'] == 0.0)
    off = max((y['hardest'] - x['hardest'] for x, y in zip(a, b) if y['shift'] != 0.0), default=0.0)
    line('F3', all(r['stands'] for r in b) and over <= 0.5 and hard <= 8.0 and off <= 12.0,
         'it stands in %d of %d runs; beyond what the ankle of the clip itself jolts more, an ankle jolts %.2f mm more in the '
         'mean than before at most, at most 0.5; its hardest jolt is %.1f mm harder at most, at most 8.0, and with the marks '
         'of the clips moved %.1f mm harder, at most 12.0; the hardest %.1f mm, before %.1f' % (
             sum(r['stands'] for r in b), len(b), over, hard, off, max(r['hardest'] for r in b),
             max(r['hardest'] for r in a)))
    plain = [(x, y) for x, y in zip(a, b) if not any(y['style']) and y['shift'] == 0.0]
    same = sum(x['lines'] == y['lines'] for x, y in plain)
    line('F4', bool(plain) and same == len(plain),
         'after the gait of the library as clips every line of a run is the same as before in %d of %d runs' % (
             same, len(plain)))
    follow('F5', a, b, [r for r in styled if r['shift'] != 0.0], 0.4, 1.6, 'with the marks of the clips moved')
    moved = [(x, y) for x, y in zip(a, b) if not any(y['style']) and y['shift'] != 0.0]
    knee = max((abs(y['kneeTop'] - x['kneeTop']) for x, y in moved), default=0.0)
    lift = max((abs(y['ankleTop'] - x['ankleTop']) for x, y in moved), default=0.0)
    line('F6', bool(moved) and knee <= 6.0 and lift <= 0.03,
         'after the gait of the library as clips with their marks moved, %d runs: the knee bends %.1f degrees other than '
         'before at most, at most 6.0, the ankle comes up %.1f cm other, at most 3.0' % (len(moved), knee, 100 * lift))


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
    under = max(r.get('clipUnder', 0.0) for r in jb)
    line('V2', under <= 1.0, 'the soles of the changed clips get %.2f mm under their own ground at most, at most 1.0' % under)
    sx, sy = [r['shinJolt'] for r in ja], [r['shinJolt'] for r in jb]
    more = max(r.get('clipKneeRise', 0.0) for r in jb)
    line('P2', mean(sy) <= 1.15 * mean(sx) + more and max(sy) <= max(sx) + 5.0 + more,
         'a shin jolts %.2f mm in the mean, before %.2f, at most %.2f; the most %.1f, before %.1f, at most %.1f; the knees of '
         'the clips jolt %.2f mm more than as the library made them; that of the library figure %.2f' % (
             mean(sy), mean(sx), 1.15 * mean(sx) + more, max(sy), max(sx), max(sx) + 5.0 + more, more,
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
    same = sum(u['lib'] == v['lib'] for u, v in zip(a, b)) + sum(
        all(p[k] == q[k] for k in p if k.endswith('Ref')) for p, q in zip(ja, jb))
    line('S1', same == 2 * n, 'lib: the figure of the library is the same in %d of %d tables of runs' % (same, 2 * n))


def same_lines(old, new, groups):
    same = 0
    for g in groups:
        for table in ('stance', 'human'):
            p = [open(os.path.join(OUT, 'res', v, '%s202.%s.jsonl' % (table, g)), 'rb').read() for v in (old, new)]
            same += p[0] == p[1]
    line('T1', bool(groups) and same == 2 * len(groups),
         'after the gait of the library as clips %d of %d tables are the same byte for byte' % (same, 2 * len(groups)))


def main():
    global judged
    args = sys.argv[1:]
    swing, same = None, None
    while args and args[0].startswith('--'):
        if args[0].startswith('--lines='):
            judged = args.pop(0)[len('--lines='):].split(',')
        elif args[0].startswith('--swing='):
            swing = args.pop(0)[len('--swing='):]
        elif args[0].startswith('--same='):
            same = args.pop(0)[len('--same='):].split(',')
        else:
            sys.exit('unknown option ' + args[0])
    old, new, groups = args[0], args[1], args[2:]
    if swing:
        swing_lines(old, new, swing)
    if groups:
        group_lines(old, new, groups)
    if same:
        same_lines(old, new, same)
    print('every line holds' if not failed else 'FAILED: ' + ' '.join(failed))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
