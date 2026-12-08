#!/usr/bin/env python3
"""eval253.py [--lines=A1,...] [--corpus=old.json,new.json] [--cost=count.txt] [--costown=count.txt] old new group...:
the rule of round 253, docs/Regeln/RULE253.txt, over the runs of the groups.

Reads out/res/<variant>/human202.<group>.jsonl (HUMAN=1 check202.sh) and out/res/<variant>/stance202.<group>.jsonl
(check202.sh) of both variants. A group runs two figures, fig and beside it lib, the figure of the library; in the
groups of CLIPPED fig walks after clips. fig has a stance of its own in every group, an idle clip that is not the one of
the library, and lib has none. A walk speed:angle:face holds its heading where face is 0. armDeep is how deep a hand or
a forearm lies in a thigh, the pelvis or the belly, from the capsules of the bones (human234.h, round 253). The lines:
A1 in how many figures with the heading held a hand or a forearm lies more than 20 mm in a thigh or the trunk, A2 how
deep at most and in the mean, U1 whether the upper arms stay within their limits, J1 how hard the turn of an upper arm
changes from one update to the next, G1 whether everything but the arms is the same in every run, F1 whether the figure
of the library is the same in the runs facing where they go, F2 how the arms of the figure with a stance of its own do
there, D1 how deep any bones get into each other, K1 the upper body after clips, Z1 the random program of limits252.c
corpus, C1 the instructions of cost110.c, C2 those of cost110.c with OWN=1 for figures with a stance of their own. With
--lines only those lines are judged, the others are shown. It exits with 1 if a judged line fails.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from human234 import BONES  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.environ.get('NB_MEASURE_OUT', os.path.join(HERE, 'out'))
UPPER_ARMS = (BONES.index('upper arm left'), BONES.index('upper arm right'))
ARMS = range(BONES.index('upper arm left'), BONES.index('thigh left'))
UPPER = range(BONES.index('belly'), BONES.index('thigh left'))
NOT_ARMS = [i for i in range(len(BONES)) if i not in ARMS]
# what the arms move: the hands
MOVED = ('hand',)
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


def held(r):
    """Whether the walk of a run holds its heading, in any of its parts"""
    return r['walk'].split(':')[2] == '0'


# The groups whose fig walks after clips, see check202.sh
CLIPPED = ('dev244k', 'dev245s', 'fresh252k', 'fresh253k')


def clipped(r):
    return r['group'] in CLIPPED


def figures(r):
    """The figures of a run without clips: lib always, fig where it walks after none"""
    return ['lib'] + ([] if clipped(r) else ['fig'])


def same_but_arms(p, q):
    """Whether everything but the arms is the same in both tables of a run: every column of the table of jolts but
    those of the hands, and in the table of the pose check every joint but those of the arms, the legs and the trunk
    and how far the pelvis turns"""
    (u, x), (v, y) = p, q
    jolts = all(x[k] == y[k] for k in x if not k.startswith(MOVED))
    keys = ('legs', 'trunk', 'grounded', 'airborne', 'goes', 'twist', 'twistMean')
    rest = all(u[f][k] == v[f][k] for f in ('fig', 'lib') for k in keys if k in u[f])
    joints = all(u[f][k][i] == v[f][k][i] for f in ('fig', 'lib') for k in ('past', 'stand', 'speed', 'accel')
                 for i in NOT_ARMS)
    return jolts and rest and joints


def corpus(paths):
    old, new = (json.loads(open(p, encoding='utf-8').read()) for p in paths.split(','))
    line('Z1', new['handSteps'] * 5 <= old['handSteps'] and new['handDeep'] <= 0.5 * old['handDeep'] and
         old['handSteps'] >= 20 and
         new['spineOver'] == old['spineOver'] and new['legOver'] == old['legOver'] and new['topOver'] == old['topOver'],
         'random program of %d motions of %g s, seed %d: a hand or a forearm more than 20 mm in another bone in %d of %d '
         'updates, before %d; at most a fifth of before, before at least 20; at most %.1f mm, before %.1f, at most half '
         'of it; the joints of spine, neck and head and of the legs past their limits in %d, %d and %d updates, before %d, '
         '%d and %d, the same' % (new['corpus'], new['seconds'], new['seed'], new['handSteps'], new['steps'],
                                  old['handSteps'], new['handDeep'], old['handDeep'], new['spineOver'],
                                  new['topOver'], new['legOver'], old['spineOver'], old['topOver'], old['legOver']))


def cost(path, name='C1', modes='12345678', who='a figure'):
    d = {}
    for text in open(path, encoding='utf-8'):
        q = text.split()
        if 'Collected' in text:
            d.setdefault(q[0], {}).setdefault(q[1], {})[q[2]] = int(q[-1])
    rise = {}
    for m, v in d.items():
        old, new = v['old']['2400'] - v['old']['1200'], v['new']['2400'] - v['new']['1200']
        rise[m] = 100.0 * (new - old) / old
    # The user allowed more than 0.5 % where it matters, see RULE253.txt
    limits = {'1': 1.0, '3': 1.0, '2': LIMIT_ASIDE, '4': LIMIT_ASIDE, '5': 1.0, '6': LIMIT_ASIDE, '7': 1.0,
              '8': LIMIT_ASIDE}
    if name == 'C2':
        limits = {'1': LIMIT_OWN, '2': LIMIT_ASIDE, '3': LIMIT_OWN, '4': LIMIT_ASIDE}
    limits = {m: limits[m] for m in modes}
    holds = all(m in rise and rise[m] <= limits[m] for m in limits)
    line(name, holds, 'instructions of the update of %s, the second 1200 of 2400 updates: ' % who + ', '.join(
        'mode %s %+.2f %% (at most %+.1f)' % (m, rise.get(m, float('nan')), limits[m]) for m in sorted(limits)))


LIMIT_ASIDE = 14.0
LIMIT_OWN = 14.0


def main():
    global judged
    args = sys.argv[1:]
    corpusPaths, costPath, costOwnPath = None, None, None
    while args and args[0].startswith('--'):
        a = args.pop(0)
        if a.startswith('--lines='):
            judged = a[len('--lines='):].split(',')
        elif a.startswith('--corpus='):
            corpusPaths = a[len('--corpus='):]
        elif a.startswith('--cost='):
            costPath = a[len('--cost='):]
        elif a.startswith('--costown='):
            costOwnPath = a[len('--costown='):]
    old, new, groups = args[0], args[1], args[2:]
    a, b = load(old, 'human', groups), load(new, 'human', groups)
    ja, jb = load(old, 'stance', groups), load(new, 'stance', groups)
    assert len(a) == len(b) == len(ja) == len(jb), 'the variants have run other runs'
    for u, v, x, y in zip(a, b, ja, jb):
        assert (u['stance'], u['walk']) == (v['stance'], v['walk']) == (x['stance'], x['walk']) == (y['stance'], y['walk'])
    n = len(a)
    print('%s against %s: %d runs of %d groups' % (new, old, n, len(groups)))

    hb = [(u, v) for u, v in zip(a, b) if held(u)]
    figs = [(u[f], v[f]) for u, v in hb for f in figures(u)]
    before = sum(x['armDeep'] > 20.0 for x, y in figs)
    now = sum(y['armDeep'] > 20.0 for x, y in figs)
    line('A1', now * 20 <= before and before >= 20 and now * 50 <= len(figs),
         'with the heading held, a hand or a forearm more than 20 mm in a thigh or the trunk in %d of %d figures, before '
         '%d; at most a twentieth of before and at most 2 %% of them, before at least 20' % (now, len(figs), before))
    dy = [y['armDeep'] for x, y in figs]
    dx = [x['armDeep'] for x, y in figs]
    line('A2', max(dy) <= 0.75 * max(dx) and mean([max(d, 0.0) for d in dy]) <= 0.25 * mean([max(d, 0.0) for d in dx]),
         'that deep %.1f mm at most, before %.1f, at most three quarters of it; %.2f mm in the mean where they meet, '
         'before %.2f, at most a quarter of it' % (max(dy), max(dx), mean([max(d, 0.0) for d in dy]),
                                                   mean([max(d, 0.0) for d in dx])))
    ub = max(max(u[f]['past'][i] for i in UPPER_ARMS) for u, v in zip(a, b) for f in ('fig', 'lib'))
    un = max(max(v[f]['past'][i] for i in UPPER_ARMS) for u, v in zip(a, b) for f in ('fig', 'lib'))
    line('U1', un <= max(ub, 1.0), 'an upper arm lies %.1f degrees past its limits at most, before %.1f; no farther than '
         'before or a degree' % (un, ub))
    jx = [max(u[f]['accel'][i] for i in UPPER_ARMS) for u, v in zip(a, b) for f in ('fig', 'lib')]
    jy = [max(v[f]['accel'][i] for i in UPPER_ARMS) for u, v in zip(a, b) for f in ('fig', 'lib')]
    line('J1', mean(jy) <= mean(jx) + 40.0 and max(jy) <= max(jx) + 30.0,
         'the turn of an upper arm changes by %.1f radians per second squared in an update at most, in the mean over '
         'the figures, before %.1f, at most 40 more; by %.0f at most, before %.0f, at most 30 more' % (
             mean(jy), mean(jx), max(jy), max(jx)))
    same = sum(same_but_arms(p, q) for p, q in zip(zip(a, ja), zip(b, jb)))
    line('G1', same == n, 'all but the arms the same in %d of %d runs' % (same, n))
    facing = [(u, v, x, y) for u, v, x, y in zip(a, b, ja, jb) if not held(u)]
    fsame = sum(u['lib'] == v['lib'] and all(x[k] == y[k] for k in x if k.endswith('Ref')) for u, v, x, y in facing)
    line('F1', fsame == len(facing), 'runs facing where they go: the figure of the library the same in %d of %d' % (
        fsame, len(facing)))
    fx = [u['fig']['armDeep'] for u, v, x, y in facing if not clipped(u)]
    fy = [v['fig']['armDeep'] for u, v, x, y in facing if not clipped(u)]
    line('F2', sum(d > 20.0 for d in fy) <= sum(d > 20.0 for d in fx) and max(fy + [0.0]) <= max(fx + [0.0]),
         'there, the figure with a stance of its own has a hand or a forearm more than 20 mm in a thigh or the trunk in '
         '%d of %d runs, before %d, no more; %.1f mm at most, before %.1f, no deeper' % (
             sum(d > 20.0 for d in fy), len(fy), sum(d > 20.0 for d in fx), max(fy + [0.0]), max(fx + [0.0])))
    ex = [u[f]['deep'] for u, v in zip(a, b) for f in ('fig', 'lib')]
    ey = [v[f]['deep'] for u, v in zip(a, b) for f in ('fig', 'lib')]
    line('D1', max(ey) <= max(ex) and mean(ey) <= mean(ex),
         'any two bones %.1f mm in each other at most, before %.1f; %.1f mm in the mean, before %.1f; no deeper' % (
             max(ey), max(ex), mean(ey), mean(ex)))
    kb = [(u, v) for u, v in zip(a, b) if clipped(u)]
    if kb:
        kn = sum(max(v['fig']['past'][i] for i in UPPER) > 1.0 for u, v in kb)
        km = max(max(v['fig']['past'][i] for i in UPPER) for u, v in kb)
        line('K1', kn == 0, 'after clips, a joint of trunk, head and arms more than a degree past in %d of %d runs, the '
             'most %.1f degrees; in none' % (kn, len(kb), km))
    if corpusPaths:
        corpus(corpusPaths)
    if costPath:
        cost(costPath)
    if costOwnPath:
        cost(costOwnPath, 'C2', '1234', 'a figure with a stance of its own')
    print('every line holds' if not failed else 'FAILED: ' + ' '.join(failed))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
