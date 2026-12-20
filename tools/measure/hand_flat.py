"""hand_flat.py cmu_dir model.xml out_root way...: the hands of the recordings of CMU that lie lower than the rest of
the body where it touches its ground, and what laying them flat would take, for "Hände beim Aufstützen" in
docs/Roadmap.md. Run with the Python of ProtoMotions and -I from anywhere; reads the files only, writes into out_root.

The trials of export_cmu.py converted in each way into out_root/<way>, with the bank to get up as
out_root/<way>_getup.nbbank; the stretches are those of now in every way, and the first way is the one the others are
measured against:
  now      as export_cmu.py converts them, since 20 December 2026 with export_motion.hands_flat, which is the way
           within built in, with the limits as the library measures them
  before   without hands_flat, as until then; every way below is taken from this one
  tilted   the hands with the tilt to the side as the files have it, see hand_bend.py
  flat     every hand that lies more than 1 mm lower than every other bone in a frame with touch turned up about its
           wrist, in the upright plane it points in, until it lies no lower, or level, whichever comes first; past the
           limits of the wrist where that takes it
  within   the same, as far as the limits of the wrist let it
  point    every hand turned on the shortest way to where the hand of the file points against its forearm, with the
           tilt of the file; needs tilted before it
  pointin  the same, as far as the limits of the wrist let it
Per way: the hands more than 5 degrees past the limits of the wrist as counted here; the most where a hand points
against its forearm changes in a frame; over the frames in which the body is low (pelvis under 0.6 m in the first way)
and touches its ground, the share with a hand the lowest bone and how far the hands lift the body; then per hand and
frame with a hand more than 1 mm lower than every other bone: how much lower, the turn that lays it flat, the wrist
after it against its limits, what the file has there (the ends of its hand over its height 0, its wrist, where its
hand and forearm point down, with the tilt of the hand and without), and what stays within the limits; then the same
per stretch.

The limits are counted here as nbCheckJointRotation of src/figure_check.c takes them, with the tangent and arc tangent
of Python where the library has those of Box3D: the swing of a hand reads up to 0.4 degrees otherwise, and of the 2350
frames with the tilt of the file a hand lies more than 5 degrees past in 616 and 973 here, left and right, and in 605
and 964 by the library. For a count that holds, run nebenan_limit_check on a bank of out_root/<way>/*.npz. The
wrist of the figure bends 90 degrees back since the evening of 20 December 2026, see BACK; the numbers below were taken
with 70, and the ways within and pointin now turn as far as 90.

20 December 2026 at 5156a87: of 4700 hands and frames 472 have a hand more than 1 mm lower than every other bone, all
in the ten stretches of getting up, by 32 mm in the median and 125 at most. Laying it flat takes a turn of 15 degrees
in the median and 36 at most; the wrist then stands at 52 degrees in the median and 87 at most, past its limit of 70
in 95, by up to 17. There the forearm of the figure points down as that of the file, 75 degrees in the median, and its
hand by 42, as that of the file without its tilt; with its tilt the hand of the file points down by 12. Ways before flat
within point pointin, of the 1315 low frames: the hands lift the body by more than 1 mm in 24, 5, 6, 14 and 18 %, by
10.2, 1.2, 2.7, 3.8 and 6.3 mm in the mean, by more than 50 mm in 8, 0, 3, 2 and 5 %, at most by 125, 35, 81, 87 and
93 mm; nebenan_limit_check counts a left hand more than 5 degrees past in 0.00, 2.34, 0.00, 18.04 and 0.00 % of the
frames and a right one in 0.04, 0.60, 0.04, 31.28 and 0.04 %. Where the hand of the file points against its forearm
changes by up to 77.9 degrees in a frame, by more than 40 in 6 of 4670 hands and frames; as converted, by 23.0.

The same day with hands_flat built in, way now: 472 hands turned, 92 of them as far as the wrist bends; the hands lift
the body by more than 1 mm in 6 % of the low frames, by 2.7 mm in the mean, by more than 50 mm in 3 %, at most by 80 mm;
nebenan_limit_check counts the hands past as before, 0.00 and 0.04 %; way before writes the data of 5156a87 byte for
byte.

The same evening with the wrist at 90 degrees back, way now: 472 hands turned, 1 of them as far as the wrist bends; the
hands lift the body by more than 1 mm in 5 % of the low frames, by 1.3 mm in the mean, by more than 50 mm in none, at
most by 35 mm; nebenan_limit_check counts the hands past as before."""
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'protomotions'))
sys.path.insert(0, os.path.join(HERE, '..', 'mannequin'))
import asf_amc  # noqa: E402
import export_bank as eb  # noqa: E402
import export_cmu as ec  # noqa: E402
import export_motion as em  # noqa: E402
import make_clip as mc  # noqa: E402

HANDS = (9, 12)
cmu_dir, model, out_root = sys.argv[1:4]
ways = sys.argv[4:]
bones = em.bones_of()
names = [b['name'] for b in bones]
others = [i for i in range(len(bones)) if i not in HANDS]
UP = np.array([0.0, 1.0, 0.0])
NEAR, FAR, RADIUS = bones[9]['start'][1], bones[9]['end'][1], bones[9]['radius']
# The frame of the joint of the hand, its twist about z, and the tangents of a quarter of its limits, as
# nbCheckJointRotation of src/figure_check.c takes them: toward +x and -x, +y and -y of the joint. The wrist bends BACK
# degrees back, toward -y on the left hand and +y on the right, 70 until 20 December 2026
J = np.array([-math.sin(math.pi / 4.0), 0.0, 0.0, math.cos(math.pi / 4.0)])
BACK = 90.0
TANS = {9: [math.tan(math.radians(a) / 4.0) for a in (30.0, 35.0, 70.0, BACK)],
        12: [math.tan(math.radians(a) / 4.0) for a in (30.0, 35.0, BACK, 70.0)]}
TWIST = math.radians(90.0)


def check(local, hand):
    """How far the swing and the twist of a hand, bone 9 or 12, lie past their limits, in radians, negative within, and
    the swing as the tangent of a quarter of its angle about x and y of the joint"""
    tans = TANS[hand]
    q = mc.unit(mc.qmul(mc.qmul(mc.qconj(J), np.array(local, float)), J))
    if q[3] < 0.0:
        q = -q
    twist = 2.0 * math.atan2(q[2], q[3])
    past_twist = max(twist - TWIST, -TWIST - twist)
    w = math.sqrt(q[2] * q[2] + q[3] * q[3])
    if w < 1.0e-9:
        return math.pi, past_twist, 0.0, 0.0
    t = np.array([0.0, 0.0, q[2] / w, q[3] / w])
    q = mc.qmul(mc.qmul(mc.qconj(t), q), t)
    inv = 1.0 / (w * (1.0 + w))
    tx = (q[3] * q[0] - q[2] * q[1]) * inv
    ty = (q[2] * q[0] + q[3] * q[1]) * inv
    length = math.hypot(tx, ty)
    if length < 1.0e-6:
        return -4.0 * math.atan2(min(tans), 1.0), past_twist, tx, ty
    ex = abs(tx) / (tans[0] if tx >= 0.0 else tans[1])
    ey = abs(ty) / (tans[2] if ty >= 0.0 else tans[3])
    scale = math.hypot(ex, ey)
    return 4.0 * math.atan2(length * (scale - 1.0), scale + length * length), past_twist, tx, ty


def lows_of(p, q):
    out = []
    for i, b in enumerate(bones):
        low = 1.0e9
        if b['shape'] == 0:
            for end in (b['start'], b['end']):
                low = min(low, (p[i] + mc.qrot(q[i], np.array(end, float)))[1] - b['radius'])
        else:
            center, half = np.array(b['center'], float), np.array(b['half'], float)
            for sx in (-1.0, 1.0):
                for sy in (-1.0, 1.0):
                    for sz in (-1.0, 1.0):
                        low = min(low, (p[i] + mc.qrot(q[i], center + half * np.array([sx, sy, sz])))[1])
        out.append(low)
    return np.array(out)


def axis_angle(axis, angle):
    return np.append(np.array(axis) * math.sin(0.5 * angle), math.cos(0.5 * angle))


def of_file(scene, time, hand):
    """The hand of the file at a time of the stretch, as the file has it: its lowest end, of hand, fingers and thumb,
    the lowest end of every bone that is of no hand, and the joint of the hand, all over the height 0 in meters, and
    how steeply the bone of the hand points down, in degrees"""
    whole = scene if hasattr(scene, 'asf') else scene.scene
    start = 0.0 if hasattr(scene, 'asf') else scene.start
    asf = whole.asf
    p, q = whole.world(start + min(time, scene.duration), as_file=True)
    ends = [p[i] + mc.qrot(q[i], asf.direction[i] * asf.length[i]) for i in range(len(asf.names))]
    group = lambda side: [asf.names.index(side + n) for n in ('hand', 'fingers', 'thumb')]  # noqa: E731
    mine, both = group('l' if hand == 9 else 'r'), group('l') + group('r')
    d = mc.qrot(q[mine[0]], asf.direction[mine[0]])
    down = lambda v: math.degrees(math.asin(min(max(-v[1], -1.0), 1.0)))  # noqa: E731
    between = lambda a, b: math.degrees(math.acos(min(max(float(np.dot(a, b)), -1.0), 1.0)))  # noqa: E731
    arm = asf.names.index(('l' if hand == 9 else 'r') + 'radius')
    fore = mc.qrot(q[arm], asf.direction[arm])
    # the same without the tilt of the hand, as the conversion takes it
    _, q2 = whole.world(start + min(time, scene.duration))
    d2 = mc.qrot(q2[mine[0]], asf.direction[mine[0]])
    return (min(ends[i][1] for i in mine), min(ends[i][1] for i in range(len(asf.names)) if i not in both),
            p[mine[0]][1], down(d), down(fore), down(d2), between(fore, d), between(fore, d2))


def flatten(frames, support, apply, within, scene):
    """Per hand that lies lower than every other bone in a frame with touch: what laying it flat takes. With apply the
    rotation of the hand in the frame changes, with within only as far as the limits of the wrist let it."""
    rows = []
    for k, f in enumerate(frames):
        if support is not None and not support[k]:
            continue
        p, q = mc.pose(bones, f['rotations'], f['root_p'], f['root_q'])
        lows = lows_of(p, q)
        rest = lows[others].min()
        for i in HANDS:
            need = rest - lows[i]
            d = mc.qrot(q[i], UP)
            if need <= 0.001 or d[1] >= 0.0:
                continue
            local = np.array(f['rotations'][i], float)
            level = (rest + RADIUS - p[i][1]) / FAR
            to = min(max(level, -1.0), 0.0)
            angle = math.asin(to) - math.asin(max(d[1], -1.0))
            flat = np.cross(d, UP)
            if np.linalg.norm(flat) < 1.0e-6:
                flat = np.cross(mc.qrot(q[i], np.array([0.0, 0.0, 1.0])), UP)
            axis = mc.unit(flat)
            frame = mc.qmul(q[i], mc.qconj(local))

            def turned(share):
                r = axis_angle(axis, share * angle)
                return mc.unit(mc.qmul(mc.qconj(frame), mc.qmul(r, q[i])))

            def left(share):
                dy = math.sin(math.asin(max(d[1], -1.0)) + share * angle)
                return max(rest - (p[i][1] + min(NEAR * dy, FAR * dy) - RADIUS), 0.0)
            swing0, twist0, tx0, ty0 = check(local, i)
            swing1, twist1, tx1, ty1 = check(turned(1.0), i)
            share = 1.0
            if max(swing1, twist1) > 0.0:
                if max(swing0, twist0) > 0.0:
                    share = 0.0
                else:
                    low, high = 0.0, 1.0
                    for _ in range(24):
                        share = 0.5 * (low + high)
                        s, t, _, _ = check(turned(share), i)
                        if max(s, t) > 0.0:
                            high = share
                        else:
                            low = share
                    share = low
            file_hand, file_rest, file_wrist, file_down, fore, plain, bent, bent_plain = of_file(scene, f['time'], i)
            arm = mc.qrot(q[i - 1], UP)
            rows.append({'frame': k, 'hand': i, 'need': need, 'angle': angle, 'left': left(1.0), 'share': share,
                         'file_hand': file_hand, 'file_rest': file_rest, 'file_wrist': file_wrist,
                         'file_down': file_down, 'down0': math.degrees(math.asin(min(-d[1], 1.0))),
                         'file_fore': fore, 'file_plain': plain, 'file_bent': bent, 'file_bent_plain': bent_plain,
                         'fore0': math.degrees(math.asin(min(max(-arm[1], -1.0), 1.0))),
                         'bent0': math.degrees(math.acos(min(max(float(np.dot(arm, d)), -1.0), 1.0))),
                         'wrist_over': p[i][1] - rest,
                         'left_within': left(share), 'wrist0': 4.0 * math.atan(math.hypot(tx0, ty0)),
                         'wrist1': 4.0 * math.atan(math.hypot(tx1, ty1)), 'past1': max(swing1, twist1),
                         'bend1': 4.0 * math.atan(abs(ty1)), 'tilt1': 4.0 * math.atan(abs(tx1)),
                         'past0': max(swing0, twist0)})
            if apply:
                f['rotations'][i] = turned(share if within else 1.0)
    return rows


def point(frames, targets, within):
    """Turns each hand on the shortest way to where the hand of targets points against its forearm, with within as far
    as the limits of the wrist let it. Returns per hand and frame the angle asked for and the share of it taken."""
    arcs = []
    for f, target in zip(frames, targets):
        for i in HANDS:
            local = np.array(f['rotations'][i], float)
            a, b = mc.qrot(local, UP), mc.qrot(target[i], UP)
            axis = np.cross(a, b)
            n = float(np.linalg.norm(axis))
            if n < 1.0e-9:
                arcs.append((0.0, 1.0))
                continue
            angle, axis = math.atan2(n, float(np.dot(a, b))), axis / n

            def turned(share):
                return mc.unit(mc.qmul(axis_angle(axis, share * angle), local))
            share = 1.0
            if within and max(check(turned(1.0), i)[:2]) > 0.0:
                if max(check(local, i)[:2]) > 0.0:
                    share = 0.0
                else:
                    low, high = 0.0, 1.0
                    for _ in range(24):
                        share = 0.5 * (low + high)
                        if max(check(turned(share), i)[:2]) > 0.0:
                            high = share
                        else:
                            low = share
                    share = low
            f['rotations'][i] = turned(share)
            arcs.append((angle, share))
    return arcs


taken = asf_amc.AmcScene.hands
found, orig_floor, orig_write = ec.stretches, mc.floor, ec.write
state = {'targets': {}}


def floor(frames, bones_, span=0.2, support=None):
    way = state['way']
    sup = None if support is None else np.array(support)
    if way == 'tilted':
        state['targets'][state['name']] = [{i: np.array(f['rotations'][i], float) for i in HANDS} for f in frames]
    state['arcs'] = point(frames, state['targets'][state['name']], way == 'pointin') if way.startswith('point') else []
    state['rows'] = flatten(frames, sup, way in ('flat', 'within'), way == 'within', state['scene'])
    state['per'] = np.array([lows_of(*mc.pose(bones, f['rotations'], f['root_p'], f['root_q'])) for f in frames])
    state['support'] = sup
    return orig_floor(frames, bones_, span, support)


def write(scene, model_, out_dir, name, start, end, fastest):
    state['scene'], state['name'] = scene, name
    line, frames = orig_write(scene, model_, out_dir, name, start, end, fastest)
    steps = []
    for a, b in zip(frames[:-1], frames[1:]):
        for i in HANDS:
            d = float(np.dot(mc.qrot(np.array(a['rotations'][i], float), UP),
                             mc.qrot(np.array(b['rotations'][i], float), UP)))
            steps.append(math.degrees(math.acos(min(max(d, -1.0), 1.0))))
    turn, past = 0.0, {i: 0 for i in HANDS}
    swing, twist = {i: 0 for i in HANDS}, {i: 0 for i in HANDS}
    for a, b in zip(frames[:-1], frames[1:]):
        for i in HANDS:
            d = min(1.0, abs(float(np.dot(a['rotations'][i], b['rotations'][i]))))
            turn = max(turn, float(np.degrees(2.0 * np.arccos(d))))
    for f in frames:
        for i in HANDS:
            s, t, _, _ = check(f['rotations'][i], i)
            past[i] += max(s, t) > math.radians(5.0)
            swing[i] += s > math.radians(5.0)
            twist[i] += t > math.radians(5.0)
    state['runs'][name] = {'per': state['per'], 'support': state['support'], 'turn': turn, 'rows': state['rows'],
                           'swing': swing, 'twist': twist, 'steps': steps, 'arcs': state['arcs'],
                           'pelvis': np.array([f['root_p'][1] for f in frames]), 'past': past, 'frames': len(frames)}
    return line, frames


mc.floor, ec.write = floor, write
laid = em.hands_flat
runs = {}
for way in ways:
    asf_amc.AmcScene.hands = () if way == 'tilted' else taken
    em.hands_flat = laid if way == 'now' else (lambda frames, bones_, support=None: [])
    state['way'], state['runs'] = way, {}
    out_dir = os.path.join(out_root, way)
    os.makedirs(out_dir, exist_ok=True)
    getting_up = []
    with open(os.path.join(out_root, way + '.log'), 'w') as log:
        for trial in ec.TRIALS:
            if way == 'tilted':
                # the stretches of now: with the tilt the search would cut where a hand flips
                asf_amc.AmcScene.hands = taken
                parts = found(em.scene_of(os.path.join(cmu_dir, trial + '.amc')))
                asf_amc.AmcScene.hands = ()
                ec.stretches = lambda s, parts=parts: parts
            else:
                ec.stretches = found
            line, motions = ec.one((cmu_dir, model, out_dir, trial))
            log.write(line + '\n')
            getting_up += motions
        motions = []
        for name, frames in getting_up:
            for label, those in ((name, frames), (name + '_mirror', mc.mirror(frames, bones))):
                motions.append((label, those, eb.stands(those, bones)))
        log.write(eb.write(os.path.join(out_root, way + '_getup.nbbank'), motions, bones) + '\n')
    runs[way] = state['runs']


def deg(x):
    return float(np.degrees(x))


base = runs[ways[0]]
for way, r in runs.items():
    total = sum(a['frames'] for a in r.values())
    print('== %s: %d frames; a hand more than 5 degrees past its limits, counted here: left %.2f %%, right %.2f %%; '
          'the swing alone %.2f and %.2f %%, the twist alone %.2f and %.2f %%' % (
              way, total, 100.0 * sum(a['past'][9] for a in r.values()) / total,
              100.0 * sum(a['past'][12] for a in r.values()) / total,
              100.0 * sum(a['swing'][9] for a in r.values()) / total,
              100.0 * sum(a['swing'][12] for a in r.values()) / total,
              100.0 * sum(a['twist'][9] for a in r.values()) / total,
              100.0 * sum(a['twist'][12] for a in r.values()) / total))
    steps = np.array([x for a in r.values() for x in a['steps']])
    print('   where a hand points against its forearm changes by %.1f degrees in a frame at most (%s), by more than 20 '
          'degrees in %d of %d hands and frames, more than 40 in %d' % (
              steps.max(), max(r, key=lambda n: max(r[n]['steps'])), int(np.sum(steps > 20.0)), len(steps),
              int(np.sum(steps > 40.0))))
    arcs = np.array([x for a in r.values() for x in a['arcs']])
    if len(arcs):
        ang = np.degrees(arcs[:, 0])
        print('   to point as the hand of the file a hand turns by %.0f degrees in the median, %.0f at 9 of 10, %.0f '
              'at most, by more than 5 in %d of %d hands and frames (%.0f %%); the whole of it taken in %d, a part in '
              '%d, none in %d' % (np.median(ang), np.percentile(ang, 90), ang.max(), int(np.sum(ang > 5.0)), len(ang),
                              100.0 * np.mean(ang > 5.0), int(np.sum(arcs[:, 1] >= 1.0)),
                              int(np.sum((arcs[:, 1] > 0.0) & (arcs[:, 1] < 1.0))), int(np.sum(arcs[:, 1] <= 0.0))))
    if way == 'tilted':
        continue
    tot_low = tot_hand = 0
    lifts, overs = [], []
    for name, a in r.items():
        low = (base[name]['pelvis'] < 0.6) & (base[name]['support'] if base[name]['support'] is not None else True)
        hand_low = np.isin(a['per'].argmin(axis=1), HANDS)
        lift = np.maximum(a['per'][:, others].min(axis=1) - a['per'].min(axis=1), 0.0)
        tot_low += int(low.sum())
        tot_hand += int((hand_low & low).sum())
        lifts += list(lift[low])
        overs += list((a['pelvis'] - base[name]['pelvis'])[low])
    lifts, overs = np.array(lifts), np.array(overs)
    print('   %d frames low, a hand the lowest bone in %.0f %%; the hands lift the body %.1f mm in the mean of all low '
          'frames, over 1 mm in %.0f %%, over 20 mm in %.0f %%, over 50 mm in %.0f %%, at most %.0f mm; pelvis against '
          '%s %+.0f mm in the mean, at the least %+.0f; fastest turn of a hand in a frame %.1f degrees (%s)' % (
              tot_low, 100.0 * tot_hand / max(tot_low, 1), 1000.0 * lifts.mean(), 100.0 * np.mean(lifts > 0.001),
              100.0 * np.mean(lifts > 0.02), 100.0 * np.mean(lifts > 0.05), 1000.0 * lifts.max(), ways[0],
              1000.0 * overs.mean(), 1000.0 * overs.min(), max(a['turn'] for a in r.values()),
              max(r, key=lambda n: r[n]['turn'])))
    rows = [dict(x, name=name) for name, a in r.items() for x in a['rows']]
    if not rows:
        continue
    g = lambda key: np.array([x[key] for x in rows])  # noqa: E731
    print('   hands lower than every other bone by more than 1 mm, in frames with touch: %d of %d hands and frames' % (
        len(rows), 2 * total))
    print('   they lie lower by %.0f mm in the median, %.0f at 9 of 10, %.0f at most' % (
        1000 * np.median(g('need')), 1000 * np.percentile(g('need'), 90), 1000 * g('need').max()))
    print('   to lie no lower, or level, the hand turns up by %.0f degrees in the median, %.0f at 9 of 10, %.0f at '
          'most; level is not enough for %d of them, which stay lower by up to %.0f mm' % (
              deg(np.median(g('angle'))), deg(np.percentile(g('angle'), 90)), deg(g('angle').max()),
              int(np.sum(g('left') > 0.001)), 1000 * g('left').max()))
    print('   the wrist stands at %.0f degrees in the median before (at most %.0f) and at %.0f after (9 of 10: %.0f, '
          'at most %.0f): bend %.0f in the median and at most %.0f, tilt %.0f and at most %.0f' % (
              deg(np.median(g('wrist0'))), deg(g('wrist0').max()), deg(np.median(g('wrist1'))),
              deg(np.percentile(g('wrist1'), 90)), deg(g('wrist1').max()), deg(np.median(g('bend1'))),
              deg(g('bend1').max()), deg(np.median(g('tilt1'))), deg(g('tilt1').max())))
    under = g('file_hand') < 0.0
    lowest = g('file_hand') < g('file_rest')
    print('   the file at these: its hand, fingers or thumb end %+.0f mm over its height 0 in the median, %+.0f at the '
          'least, under it in %d of %d (%.0f %%); lower than every end of the rest of its body in %d (%.0f %%), by '
          '%.0f mm in the median and %.0f at most; its wrist %.0f mm over the height 0 in the median (%.0f to %.0f); '
          'its hand points down by %.0f degrees in the median (%.0f to %.0f), that of the figure by %.0f (%.0f to '
          '%.0f); the wrist of the figure lies %.0f mm over the rest of its body in the median (%.0f to %.0f)' % (
              1000 * np.median(g('file_hand')), 1000 * g('file_hand').min(), int(under.sum()), len(rows),
              100.0 * under.mean(), int(lowest.sum()), 100.0 * lowest.mean(),
              1000 * np.median((g('file_rest') - g('file_hand'))[lowest]) if lowest.any() else 0.0,
              1000 * (g('file_rest') - g('file_hand')).max(), 1000 * np.median(g('file_wrist')),
              1000 * g('file_wrist').min(), 1000 * g('file_wrist').max(), np.median(g('file_down')),
              g('file_down').min(), g('file_down').max(), np.median(g('down0')), g('down0').min(), g('down0').max(),
              1000 * np.median(g('wrist_over')), 1000 * g('wrist_over').min(), 1000 * g('wrist_over').max()))
    q3 = lambda key: tuple(np.percentile(g(key), (10, 50, 90)))  # noqa: E731
    print('   pointing down, in degrees, at 1 of 10, the median and 9 of 10: the forearm of the file %.0f %.0f %.0f, '
          'of the figure %.0f %.0f %.0f; the hand of the file with its tilt %.0f %.0f %.0f, without %.0f %.0f %.0f, of '
          'the figure %.0f %.0f %.0f; the hand against the forearm: file with its tilt %.0f %.0f %.0f, without %.0f '
          '%.0f %.0f, figure %.0f %.0f %.0f; the forearm of the figure steeper than that of the file by %.0f in the '
          'median, the hand of the figure steeper than that of the file with its tilt by %.0f, than without by %.0f' % (
              q3('file_fore') + q3('fore0') + q3('file_down') + q3('file_plain') + q3('down0') + q3('file_bent') +
              q3('file_bent_plain') + q3('bent0') + (np.median(g('fore0') - g('file_fore')),
                                                    np.median(g('down0') - g('file_down')),
                                                    np.median(g('down0') - g('file_plain')))))
    over = g('past1') > 0.0
    print('   past the limits of the wrist after that: %d of %d (%.0f %%), by %.0f degrees in the median and %.0f at '
          'most; past before: %d' % (int(over.sum()), len(rows), 100.0 * over.mean(),
                                     deg(np.median(g('past1')[over])) if over.any() else 0.0,
                                     deg(g('past1').max()), int(np.sum(g('past0') > 0.0))))
    print('   within the limits: the whole turn for %d, a part for %d, none for %d; they stay lower by more than 1 mm '
          'in %d, more than 20 mm in %d, more than 50 mm in %d, at most %.0f mm' % (
              int(np.sum(g('share') >= 1.0)), int(np.sum((g('share') > 0.0) & (g('share') < 1.0))),
              int(np.sum(g('share') <= 0.0)), int(np.sum(g('left_within') > 0.001)),
              int(np.sum(g('left_within') > 0.02)), int(np.sum(g('left_within') > 0.05)),
              1000 * g('left_within').max()))
    for name, a in r.items():
        x = [y for y in a['rows']]
        if not x:
            continue
        h = lambda key: np.array([y[key] for y in x])  # noqa: E731
        print('   %-9s file: hand ends %+4.0f mm over 0 in the median, %+4.0f at the least, wrist %3.0f; pointing down '
              'in the median: forearm file %3.0f figure %3.0f, hand file with tilt %3.0f without %3.0f figure %3.0f' % (
                  name, 1000 * np.median(h('file_hand')), 1000 * h('file_hand').min(),
                  1000 * np.median(h('file_wrist')), np.median(h('file_fore')), np.median(h('fore0')),
                  np.median(h('file_down')), np.median(h('file_plain')), np.median(h('down0'))))
        print('   %-9s %3d hands and frames; lower by %3.0f mm in the median, %3.0f at most; turn up %3.0f degrees in '
              'the median, %3.0f at most; wrist after %3.0f in the median, %3.0f at most; past its limits %3d, by up '
              'to %2.0f; within the limits lower by more than 1 mm in %3d, at most %3.0f mm' % (
                  name, len(x), 1000 * np.median(h('need')), 1000 * h('need').max(), deg(np.median(h('angle'))),
                  deg(h('angle').max()), deg(np.median(h('wrist1'))), deg(h('wrist1').max()),
                  int(np.sum(h('past1') > 0.0)), deg(max(h('past1').max(), 0.0)),
                  int(np.sum(h('left_within') > 0.001)), 1000 * h('left_within').max()))
