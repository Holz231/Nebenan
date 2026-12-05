#!/usr/bin/env python3
"""human234.py variant [fig|lib] group...: where the poses of the figure leave what a person can do, round 234.

Reads out/res/<variant>/human202.<group>.jsonl, written by HUMAN=1 check202.sh, see human234.h, and counts over all
runs of the groups: for every joint in how many runs it lies more than 1, 5, 10 and 20 degrees past the limits of its
bone, the most, and what it is past then; the same while the figure still stands as it was made; how fast the joints
turn; the bones that lie in each other; and the zero moment point outside the soles. By the way the figure walks
(ahead up to 60 degrees, sideways up to 120, backward beyond), whether it faces where it walks, and whether its speed
changes on the way. fig is the figure in its stance, lib the one with the idle clip of the library. The joints and the
bones in each other are the pose check of the library, nbCheckJoint and nbFigure_CheckPose.
"""
import json
import os
import sys

BONES = ['belly', 'ribs', 'lower chest', 'chest', 'neck', 'head', 'upper arm left', 'forearm left', 'hand left',
         'upper arm right', 'forearm right', 'hand right', 'thigh left', 'shin left', 'foot left', 'thigh right',
         'shin right', 'foot right']
ALL = ['pelvis'] + BONES
KINDS = ['swing +x', 'swing -x', 'swing +y', 'swing -y', 'above', 'below', 'off its hinge', 'cone']
# What a kind of limit means on the joints of a leg, left and right: a swing about +y moves a bone toward -x, inward on
# the left and outward on the right, and the twist turns its front toward -x
LEG = {
    'thigh': ['forward', 'back', 'inward', 'outward', 'turned in', 'turned out', ''],
    'shin': ['', '', '', '', 'stretched', 'bent', 'off its hinge'],
    'foot': ['toes up', 'toes down', 'toes in', 'toes out', 'sole tilted in', 'sole tilted out', ''],
}


def meaning(bone, kind):
    part = bone.split()[0]
    if part not in LEG:
        return KINDS[kind]
    k = kind
    if bone.endswith('right') and kind in (2, 3, 4, 5) and part != 'shin':
        k = kind ^ 1
    return LEG[part][k]


def way(walk):
    a = abs(float(walk.split(':')[1]))
    return 'ahead' if a <= 60 else ('side' if a <= 120 else 'back')


def load(variant, groups):
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.environ.get('NB_MEASURE_OUT', os.path.join(here, 'out'))
    runs = []
    for g in groups:
        path = os.path.join(out, 'res', variant, 'human202.%s.jsonl' % g)
        for line in open(path, encoding='utf-8'):
            r = json.loads(line)
            r['group'] = g
            runs.append(r)
    return runs


def table(title, runs, who, key='past'):
    print('\n%s (%d runs)' % (title, len(runs)))
    print('  %-16s %6s %6s %6s %6s %7s  %s' % ('joint', '>1', '>5', '>10', '>20', 'most', 'what it is past at its worst'))
    for i, bone in enumerate(BONES):
        values = [r[who][key][i] for r in runs]
        if max(values) <= 1.0:
            continue
        kinds = {}
        for r in runs:
            if r[who]['past'][i] > 5.0 and key == 'past':
                m = meaning(bone, r[who]['kind'][i])
                kinds[m] = kinds.get(m, 0) + 1
        what = ', '.join('%s %d' % (k, n) for k, n in sorted(kinds.items(), key=lambda x: -x[1]))
        print('  %-16s %6d %6d %6d %6d %7.1f  %s' % (bone, sum(v > 1 for v in values), sum(v > 5 for v in values),
                                                   sum(v > 10 for v in values), sum(v > 20 for v in values), max(values), what))


def legs(title, runs, who):
    print('\n%s: the joints of the legs by the kind of limit, runs more than 5 degrees past and the most' % title)
    for j, bone in enumerate(BONES[12:]):
        cells = []
        for k in range(7):
            values = [r[who]['legs'][7 * j + k] for r in runs]
            if max(values) > 5.0:
                cells.append('%s %d (%.0f)' % (meaning(bone, k), sum(v > 5 for v in values), max(values)))
        if cells:
            print('  %-12s %s' % (bone, ', '.join(cells)))


def percentile(values, p):
    s = sorted(values)
    return s[min(len(s) - 1, int(p * len(s)))]


def main():
    variant = sys.argv[1]
    who = 'fig'
    groups = sys.argv[2:]
    if groups and groups[0] in ('fig', 'lib'):
        who = groups[0]
        groups = groups[1:]
    runs = load(variant, groups)
    print('%s, %s: %d runs of %d groups' % (variant, who, len(runs), len(groups)))

    any5 = sum(max(r[who]['past']) > 5 for r in runs)
    any10 = sum(max(r[who]['past']) > 10 for r in runs)
    any20 = sum(max(r[who]['past']) > 20 for r in runs)
    print('runs with a joint more than 5 degrees past its limits: %d, more than 10: %d, more than 20: %d' % (any5, any10, any20))
    table('every joint, the whole run', runs, who)
    table('while it stands as it was made, before it is steered', runs, who, 'stand')
    legs('all runs', runs, who)
    for name in ('ahead', 'side', 'back'):
        part = [r for r in runs if way(r['walk']) == name]
        if part:
            faces = [r for r in part if r['walk'].split(':')[2] == '1']
            keeps = [r for r in part if r['walk'].split(':')[2] != '1']
            for label, some in (('facing where it walks', faces), ('keeping its heading', keeps)):
                if some:
                    table('walking %s, %s' % (name, label), some, who)
                    legs('walking %s, %s' % (name, label), some, who)

    print('\nhow fast the joints turn, rad/s: median of the runs, 99 of 100, most; and how hard that changes, rad/s^2')
    for i, bone in enumerate(BONES):
        speed = [r[who]['speed'][i] for r in runs]
        accel = [r[who]['accel'][i] for r in runs]
        print('  %-16s %6.1f %6.1f %6.1f   %7.0f %7.0f %7.0f' % (
            bone, percentile(speed, 0.5), percentile(speed, 0.99), max(speed), percentile(accel, 0.5), percentile(accel, 0.99),
            max(accel)))

    deep = [r[who]['deep'] for r in runs]
    print('\nbones in each other: runs deeper than 5 mm %d, 20 mm %d, 50 mm %d, 100 mm %d, the most %.0f mm' % (
        sum(v > 5 for v in deep), sum(v > 20 for v in deep), sum(v > 50 for v in deep), sum(v > 100 for v in deep), max(deep)))
    pairs = {}
    for r in runs:
        if r[who]['deep'] > 20:
            a, b = r[who]['deepPair']
            key = '%s, %s' % (ALL[a], ALL[b])
            n, most = pairs.get(key, (0, 0.0))
            pairs[key] = (n + 1, max(most, r[who]['deep']))
    for key, (n, most) in sorted(pairs.items(), key=lambda x: -x[1][0]):
        print('  %-36s deepest pair of %5d runs, up to %.0f mm' % (key, n, most))
    for name in ('ahead', 'side', 'back'):
        part = [r[who]['deep'] for r in runs if way(r['walk']) == name]
        if part:
            print('  walking %-6s %5d runs, deeper than 20 mm %5d, 50 mm %5d' % (name, len(part), sum(v > 20 for v in part),
                                                                              sum(v > 50 for v in part)))

    apart = [r[who]['apart'] for r in runs]
    print('\na pivot away from its bone: at most %.2f mm' % max(apart))
    zmp = [r[who]['zmp'] for r in runs]
    share = [r[who]['zmpN'] / max(r[who]['grounded'], 1) for r in runs]
    print('zero moment point outside the soles: median of the runs %.0f mm at most, 99 of 100 %.0f mm; updates more than '
          '30 mm outside, median %.0f %%, 99 of 100 %.0f %%; updates with no sole on the ground: %d of %d' % (
              percentile(zmp, 0.5), percentile(zmp, 0.99), 100 * percentile(share, 0.5), 100 * percentile(share, 0.99),
              sum(r[who]['airborne'] for r in runs), sum(r[who]['airborne'] + r[who]['grounded'] for r in runs)))


if __name__ == '__main__':
    main()
