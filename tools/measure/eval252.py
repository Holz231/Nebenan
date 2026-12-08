#!/usr/bin/env python3
"""eval252.py [--lines=O1,...] [--corpus=old.json,new.json] [--cost=count.txt] old new group...: the rule of round
252, docs/Regeln/RULE252.txt, over the runs of the groups.

Reads out/res/<variant>/human202.<group>.jsonl (HUMAN=1 check202.sh, the pose check of the library every update) and
out/res/<variant>/stance202.<group>.jsonl (check202.sh) of both variants. A group runs two figures, fig and beside it
lib, the figure of the library; in fresh252k fig walks after clips. A walk speed:angle:face holds its heading where face
is 0. The lines: O1 in how many runs with the heading held a joint of the spine (belly to chest) of a figure without
clips lies more than a degree past its twist limits, O2 the same for its swing, N1 for neck and head, G1 whether
pelvis, legs and feet are the same in every run, A1 how far the joints come apart, J1 how hard the turn of a joint of
trunk, neck or head changes from one update to the next, D1 how deep bones get into each other, K1 whether the trunk,
head and arms of a figure with clips stay within their limits, Z1 the random program of limits252.c corpus, C1 the
instructions of cost110.c in its modes (cost252.sh). With --lines only those lines are judged, the others are shown.
It exits with 1 if a judged line fails.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from human234 import BONES  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.environ.get('NB_MEASURE_OUT', os.path.join(HERE, 'out'))
SPINE = range(BONES.index('belly'), BONES.index('neck'))
TOP = range(BONES.index('neck'), BONES.index('upper arm left'))
TRUNK = range(BONES.index('belly'), BONES.index('upper arm left'))
UPPER = range(BONES.index('belly'), BONES.index('thigh left'))
LEGS = range(BONES.index('thigh left'), len(BONES))
# The kinds of limits in the table trunk of human234.h, k = limit - 1: 4 and 5 the twist, the others the swing
TWIST = (4, 5)
SWING = (0, 1, 2, 3, 6, 7)
# what the trunk moves: the hands and the head
MOVED = ('hand', 'head')
failed = []
judged = None


def load(variant, table, groups):
    runs = []
    for g in groups:
        for line in open(os.path.join(OUT, 'res', variant, '%s202.%s.jsonl' % (table, g)), encoding='utf-8'):
            r = json.loads(line)
            r['group'] = g
            runs.append(r)
    return runs


def line(name, holds, text):
    if judged is not None and name not in judged:
        print('%-3s %-5s %s' % (name, 'shown', text))
        return
    print('%-3s %-5s %s' % (name, 'holds' if holds else 'FAILS', text))
    if not holds:
        failed.append(name)


def mean(values):
    return sum(values) / len(values) if values else 0.0


def past(figure, bones):
    """The most the bones lie past the limits of their joints, in degrees"""
    return max(figure['past'][i] for i in bones)


def pastOf(figure, bones, kinds):
    """The most the joints of the trunk lie past the limits of the kinds, in degrees; without the kinds in the table, as
    in tables written before round 252, the most past any of them"""
    if 'trunk' not in figure:
        return past(figure, bones)
    return max(figure['trunk'][8 * i + k] for i in bones for k in kinds)


def held(r):
    """Whether the walk of a run holds its heading, in any of its parts"""
    return r['walk'].split(':')[2] == '0'


def clipped(r):
    return r['group'] == 'fresh252k'


def figures(r):
    """The figures of a run without clips: lib always, fig where it walks after none"""
    return [r['lib']] + ([] if clipped(r) else [r['fig']])


def same_below(p, q):
    """Whether pelvis, legs and feet of a run are the same in both tables of it: every column of the table of jolts but
    those of hands and head, and the legs of both figures in the table of the pose check; how far the joints come
    apart, which the trunk changes, is A1"""
    (u, x), (v, y) = p, q
    jolts = all(x[k] == y[k] for k in x if not k.startswith(MOVED))
    keys = ('legs', 'grounded', 'airborne', 'goes')
    legs = all(u[f][k] == v[f][k] for f in ('fig', 'lib') for k in keys)
    return jolts and legs and all(u[f][k][i] == v[f][k][i] for f in ('fig', 'lib') for k in ('past', 'stand') for i in LEGS)


def corpus(paths):
    old, new = (json.loads(open(p, encoding='utf-8').read()) for p in paths.split(','))
    line('Z1', new['spineOver'] <= 10 and old['spineOver'] >= 1000 and new['legOver'] == old['legOver'] and
         new['topOver'] <= old['topOver'] + 10,
         'random program of %d motions of %g s, seed %d: a joint of the spine more than a degree past in %d of %d '
         'updates, before %d; at most 10, before at least 1000; neck or head in %d, before %d, at most 10 more; the legs '
         'in %d, before %d, the same' % (new['corpus'], new['seconds'], new['seed'], new['spineOver'], new['steps'],
                                         old['spineOver'], new['topOver'], old['topOver'], new['legOver'],
                                         old['legOver']))


def cost(path):
    d = {}
    for text in open(path, encoding='utf-8'):
        q = text.split()
        if 'Collected' in text:
            d.setdefault(q[0], {}).setdefault(q[1], {})[q[2]] = int(q[-1])
    rise = {}
    for m, v in d.items():
        old, new = v['old']['2400'] - v['old']['1200'], v['new']['2400'] - v['new']['1200']
        rise[m] = 100.0 * (new - old) / old
    # The user allowed more than 0.5 % where it matters, see RULE252.txt
    limits = {'1': 2.0, '3': 2.0, '2': 2.0, '4': 2.0, '5': 1.0, '6': 1.0, '7': 1.0, '8': 1.0}
    holds = all(m in rise and rise[m] <= limits[m] for m in limits)
    line('C1', holds, 'instructions of the update of a figure, the second 1200 of 2400 updates: ' + ', '.join(
        'mode %s %+.2f %% (at most %+.1f)' % (m, rise.get(m, float('nan')), limits[m]) for m in sorted(limits)))


def main():
    global judged
    args = sys.argv[1:]
    corpusPaths, costPath = None, None
    while args and args[0].startswith('--'):
        a = args.pop(0)
        if a.startswith('--lines='):
            judged = a[len('--lines='):].split(',')
        elif a.startswith('--corpus='):
            corpusPaths = a[len('--corpus='):]
        elif a.startswith('--cost='):
            costPath = a[len('--cost='):]
    old, new, groups = args[0], args[1], args[2:]
    a, b = load(old, 'human', groups), load(new, 'human', groups)
    ja, jb = load(old, 'stance', groups), load(new, 'stance', groups)
    assert len(a) == len(b) == len(ja) == len(jb), 'the variants have run other runs'
    for u, v, x, y in zip(a, b, ja, jb):
        assert (u['stance'], u['walk']) == (v['stance'], v['walk']) == (x['stance'], x['walk']) == (y['stance'], y['walk'])
    n = len(a)
    print('%s against %s: %d runs of %d groups' % (new, old, n, len(groups)))

    hb = [(u, v) for u, v in zip(a, b) if held(u)]
    before = sum(any(past(f, SPINE) > 1.0 for f in figures(u)) for u, v in hb)
    now = sum(any(pastOf(f, SPINE, TWIST) > 1.0 for f in figures(v)) for u, v in hb)
    most = max([pastOf(f, SPINE, TWIST) for u, v in hb for f in figures(v)] or [0.0])
    mostBefore = max([past(f, SPINE) for u, v in hb for f in figures(u)] or [0.0])
    line('O1', now == 0 and most <= 1.0 and before >= 10,
         'with the heading held, a joint of the spine of a figure without clips more than a degree past its twist limits '
         'in %d of %d runs, past any limit before in %d; the most %.1f degrees, before %.1f; in no run and a degree at '
         'most, before in at least 10' % (now, len(hb), before, most, mostBefore))
    sn = sum(any(pastOf(f, SPINE, SWING) > 1.0 for f in figures(v)) for u, v in hb)
    sm = max([pastOf(f, SPINE, SWING) for u, v in hb for f in figures(v)] or [0.0])
    known = bool(a) and 'trunk' in a[0]['fig']
    sb = sum(any(pastOf(f, SPINE, SWING) > 1.0 for f in figures(u)) for u, v in hb) if known else None
    share = 100.0 * sn / max(len(hb), 1)
    line('O2', share <= 1.0 and sm <= 2.5,
         'with the heading held, a joint of the spine more than a degree past its swing limits in %d runs (%.2f %%)%s, '
         'the most %.1f degrees; in at most 1 %% of the runs, by 2.5 degrees at most' % (
             sn, share, ', before %d' % sb if sb is not None else '', sm))
    tb = sum(any(past(f, TOP) > 1.0 for f in figures(u)) for u, v in hb)
    tn = sum(any(past(f, TOP) > 1.0 for f in figures(v)) for u, v in hb)
    tm = max([past(f, TOP) for u, v in hb for f in figures(v)] or [0.0])
    tmb = max([past(f, TOP) for u, v in hb for f in figures(u)] or [0.0])
    line('N1', tn <= tb + 2 and tm <= tmb + 0.5,
         'neck or head more than a degree past in %d runs, before %d, at most 2 more; the most %.1f degrees, before %.1f, '
         'at most 0.5 more' % (tn, tb, tm, tmb))
    same = sum(same_below(p, q) for p, q in zip(zip(a, ja), zip(b, jb)))
    line('G1', same == n, 'pelvis, legs and feet are the same in %d of %d runs' % (same, n))
    ax = [r[f]['apart'] for r in a for f in ('fig', 'lib')]
    ay = [r[f]['apart'] for r in b for f in ('fig', 'lib')]
    line('A1', max(ay) <= max(ax) + 0.5 and mean(ay) <= mean(ax) + 0.05,
         'the joints come %.2f mm apart at most, before %.2f, at most 0.5 more; %.3f in the mean, before %.3f, at most '
         '0.05 more; in a run %.2f mm more at most' % (max(ay), max(ax), mean(ay), mean(ax),
                                                      max(y - x for x, y in zip(ax, ay))))
    jx = [max(r[f]['accel'][i] for i in TRUNK) for r in a for f in ('fig', 'lib')]
    jy = [max(r[f]['accel'][i] for i in TRUNK) for r in b for f in ('fig', 'lib')]
    over = sum(j > 60.0 for j in jy)
    overBefore = sum(j > 60.0 for j in jx)
    line('J1', mean(jy) <= mean(jx) + 1.0 and max(jy) <= max(jx) + 10.0 and over <= overBefore + len(jx) // 100,
         'the turn of a joint of trunk, neck or head changes by %.1f radians per second squared in an update at most, in '
         'the mean over the figures, before %.1f, at most 1 more; by %.0f at most, before %.0f, at most 10 more; by more '
         'than 60 in %d figures, before %d, at most 1 %% of them more' % (mean(jy), mean(jx), max(jy), max(jx), over,
                                                                         overBefore))
    dx = [r[f]['deep'] for r in a for f in ('fig', 'lib')]
    dy = [r[f]['deep'] for r in b for f in ('fig', 'lib')]
    line('D1', max(dy) <= 110.0 and mean(dy) <= mean(dx) + 5.0,
         'bones get %.1f mm into each other at most, before %.1f, at most 110; %.1f mm in the mean, before %.1f, at most '
         '5 more; in a run %.1f mm deeper than before at most' % (max(dy), max(dx), mean(dy), mean(dx),
                                                                 max(y - x for x, y in zip(dx, dy))))
    kb = [(u, v) for u, v in zip(a, b) if clipped(u)]
    if kb:
        kn = sum(past(v['fig'], UPPER) > 1.0 for u, v in kb)
        kx = sum(past(u['fig'], UPPER) > 1.0 for u, v in kb)
        km = max(past(v['fig'], UPPER) for u, v in kb)
        line('K1', kn == 0, 'after clips, a joint of trunk, head and arms more than a degree past in %d of %d runs, '
             'before %d; the most %.1f degrees; in none' % (kn, len(kb), kx, km))
    if corpusPaths:
        corpus(corpusPaths)
    if costPath:
        cost(costPath)

    # What stays open, to see
    legs = [past(f, LEGS) for u, v in hb for f in figures(v)]
    print('    with the heading held, a joint of a leg more than a degree past in %d runs, the most %.1f degrees' % (
        sum(any(past(f, LEGS) > 1.0 for f in figures(v)) for u, v in hb), max(legs or [0.0])))
    tw = [v[f]['twist'] for u, v in hb for f in ('fig', 'lib')]
    twb = [u[f]['twist'] for u, v in hb for f in ('fig', 'lib')]
    print('    the pelvis turned against the chest %.1f degrees at most, before %.1f' % (max(tw or [0.0]), max(twb or [0.0])))
    facing = [(u, v) for u, v in zip(a, b) if not held(u)]
    fb = sum(any(past(f, SPINE) > 1.0 for f in figures(u)) for u, v in facing)
    fn = sum(any(past(f, SPINE) > 1.0 for f in figures(v)) for u, v in facing)
    print('    facing where they go, a joint of the spine more than a degree past in %d of %d runs, before %d' % (
        fn, len(facing), fb))

    print('every line holds' if not failed else 'FAILED: ' + ' '.join(failed))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
