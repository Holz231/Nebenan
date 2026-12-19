"""markers.py: the joints of a body from the markers on its skin, for make_clip.retarget: a C3D file of the CrowdDNA
push recovery dataset (Inria, Zenodo 10512652, CC BY 4.0) as a scene with the joints of the 100STYLE skeleton, so that
the motion goes onto the bones of the library as a BVH file of 100STYLE does. Reads the files only, runs nothing from
them. Needs numpy.

The markers, 40 on the body as the dataset places them: on the pelvis the front and back of the iliac crests (LFWT RFWT
LBWT RBWT), on the trunk the vertebrae C7 and T10, the top and the bottom of the sternum (CLAV STRN), four on the head
(LFHD RFHD LBHD RBHD), on each side the acromion (SHO), both epicondyles of the elbow (HUM inside, RAD outside),
both sides of the wrist (WRA at the thumb, WRB at the little finger), one on the back of the hand (CAR), both sides of
the knee (KNE outside, KNI inside) and of the ankle (ANE ANI), the heel (HEE), the toes (TOE) and the heads of the first
and the fifth metatarsal (TARI TAR). Three more lie along the pole that pushes: they say where the push goes, see
pole_of in tools/protomotions/export_crowddna.py.

The joints: the hips where the regression of Harrington and others (2007) puts them from the width and the depth of the
pelvis; the shoulders below the acromion by 17 % of the width between both, as Rab and others (2002) found; elbows,
wrists, knees and ankles in the middle of their two markers. The four bones of the spine of the library share the turn
from the pelvis to the thorax evenly, the neck half that from the thorax to the head.

Upright: the markers sit on the skin, and the frames they give pelvis, thorax, head and feet of a person who stands
still lie 1 to 17 degrees from upright and flat (5 to 95 % of the 1260 trials; the head 3 to 25, as people hold it).
Every trial of the dataset begins with the person standing still before the push, so a series of trials, one person in
one block, the folder above the trial, says how its markers sit: each of these frames is turned in its own axes by the
mean over the series of what makes it upright and flat in the first CALM seconds of a trial, facing where it faces; the
hand by what makes it lie as the forearm does. Within a series these turns agree within 2.6 degrees in 95 % of the
trials for pelvis, thorax and feet, and the series takes the mean of those within OUTLIER of the first mean, so that a
trial in which the person holds the head down (up to 61 degrees off the mean) or the hand bent (up to 40) moves it by
little.

Mixed up: in two of the 1260 trials the cameras gave the front markers of the pelvis and of the head each other's names,
left for right, over the whole trial. Markers of a pair on the trunk and the head whose left one lies right of the other
across the thorax, whose frame comes from the markers on the middle of the trunk alone, in most frames get their names
back. The two markers of a wrist had each other's names in 433 of the 2520 forearms of the dataset, 432 of them right
ones, in 15 of the 42 series most of them: the turn of the forearm, see turn, then lies where no forearm turns, beyond
full supination, 180 degrees from where it lies in all the others, and the hand of the library came out turned past its
range in each of them. Where the median turn of a trial lies more than 90 degrees from TURN, the two get their names
back.

Knees: the line between the two markers of a knee lies 2 to 54 degrees from the axis the knee bends about (per series,
in the frames bent by 30 degrees or more), and that axis turns further the more the knee bends. A leg takes the plane of
its knee from its foot up to 45 degrees of bend, as CMU and 100STYLE do, see legs_by_foot and make_clip.limb_aheads.
Turned to the axis of the bend instead, the thigh of a person who stands still came out turned, and 720 of the 1182
motions took a hinge past its range instead of 448. Until 19 December 2026 a straight leg took the line of its markers
(keep_knees): the toes turned about the shin as the line lay against the foot, and against the limits of the ankle
that follow the knee since then (23 degrees out and 10 in straight, see nbMakeHumanoidBones) a foot lay more than 5
degrees past in 0.50 % of the 21 393 frames of four series (S0, S4, S14, S19, the 106 motions of their 120 trials that
convert), 0.14 % from the foot; a joint more than 5 degrees past its limits in 0.5 and 0.2 %. Standing still in the
first 0.2 s a thigh turned about itself against the pelvis by 13.4 and 10.9 degrees in the median and a foot about the
shin by 7.1 and 6.5, from the foot by 5.4 and 3.1 and 0.1 and 0.3; 43 hinges past the range of the model instead of
47, by 20.0 degrees at most instead of 27.8.

Wrong frames: in 77 trials the cameras got some frames wrong, see faults: a marker jumps, two markers on one bone come
apart, the names of a pair change within a frame. A caller keeps the frames around them, see MarkerScene."""
import glob
import os

import numpy as np

import make_clip as mc
from c3dfile import C3d

# The first seconds of a trial, in which the person stands still, see the top of the file
CALM = 0.2
# Where the forearm of a person who stands still turns, in degrees from full supination toward pronation, see turn: the
# middle of where the trials of the dataset turn it on average, from 81 to 143 once the names are right
TURN = 112.0
# A frame is wrong where a marker moves faster than this, in m/s, where two markers on one bone (RIGID) lie farther than
# STRAY in meters from their median distance in the trial, where a pair of PAIRS lies on the wrong side, and where the
# turn of a forearm jumps by more than 90 degrees within a frame. The two frames of a jump count as wrong, and so do all
# frames from one jump to the next, or to the start or the end of the trial, whose median turn lies more than 90 degrees
# from TURN: there the two markers of the wrist had each other's names
FAST = 10.0
STRAY = 0.03
# A trial whose turn to upright lies more than this many degrees from the mean of its series does not count for it
OUTLIER = 15.0
# The axes of the library from those of the lab: x to the left, y up, z ahead of a person facing -x in the lab, as the
# people of CrowdDNA do; z of the lab is up
LAB = np.array([[0.0, -1.0, 0.0], [0.0, 0.0, 1.0], [-1.0, 0.0, 0.0]])
MARKERS = ('LFWT', 'RFWT', 'LBWT', 'RBWT', 'C7', 'T10', 'CLAV', 'STRN', 'LFHD', 'RFHD', 'LBHD', 'RBHD', 'LSHO', 'RSHO',
           'LHUM', 'LRAD', 'RHUM', 'RRAD', 'LWRA', 'LWRB', 'RWRA', 'RWRB', 'LCAR', 'RCAR', 'LKNE', 'LKNI', 'RKNE',
           'RKNI', 'LANE', 'LANI', 'RANE', 'RANI', 'LHEE', 'RHEE', 'LTOE', 'RTOE', 'LTAR', 'LTARI', 'RTAR', 'RTARI')
POLE = ('P1', 'P2', 'P3')
# Pairs whose left marker always lies left of the right one across the thorax: on the pelvis, the head and the shoulders
PAIRS = ('FWT', 'BWT', 'FHD', 'BHD', 'SHO')
# Markers on one bone, whose distance stays within STRAY: on the head, the pelvis, the forefoot against the heel, and
# both sides of elbow, wrist, knee and ankle. Heel and toes are not, they bend
RIGID = [('LFHD', 'RFHD'), ('LBHD', 'RBHD'), ('LFHD', 'LBHD'), ('RFHD', 'RBHD'), ('LFHD', 'RBHD'), ('RFHD', 'LBHD'),
         ('LFWT', 'RFWT'), ('LBWT', 'RBWT'), ('LFWT', 'LBWT'), ('RFWT', 'RBWT'), ('LFWT', 'RBWT'), ('RFWT', 'LBWT')]
for _s in 'LR':
    RIGID += [(_s + 'HEE', _s + 'TAR'), (_s + 'HEE', _s + 'TARI'), (_s + 'TAR', _s + 'TARI'), (_s + 'HUM', _s + 'RAD'),
              (_s + 'WRA', _s + 'WRB'), (_s + 'KNE', _s + 'KNI'), (_s + 'ANE', _s + 'ANI')]
# The frames made upright and flat, and the hands, which turn to lie as the forearms do
UPRIGHT = ('pelvis', 'thorax', 'head', 'left foot', 'right foot')
HANDS = ('left hand', 'right hand')
# The joints of the scene, those of 100STYLE that make_clip.MAP_100STYLE takes, each with its parent
JOINTS = [('Hips', None), ('Chest', 'Hips'), ('Chest2', 'Chest'), ('Chest3', 'Chest2'), ('Chest4', 'Chest3'),
          ('Neck', 'Chest4'), ('Head', 'Neck'),
          ('LeftShoulder', 'Chest4'), ('LeftElbow', 'LeftShoulder'), ('LeftWrist', 'LeftElbow'),
          ('RightShoulder', 'Chest4'), ('RightElbow', 'RightShoulder'), ('RightWrist', 'RightElbow'),
          ('LeftHip', 'Hips'), ('LeftKnee', 'LeftHip'), ('LeftAnkle', 'LeftKnee'), ('LeftToe', 'LeftAnkle'),
          ('RightHip', 'Hips'), ('RightKnee', 'RightHip'), ('RightAnkle', 'RightKnee'), ('RightToe', 'RightAnkle')]


def units(v):
    return v / np.linalg.norm(v, axis=-1, keepdims=True)


def across(v, axis):
    """v without its part along axis, as a unit vector"""
    return units(v - np.sum(v * axis, axis=-1, keepdims=True) * axis)


def frames(x, y, z):
    """Rotation matrices per frame with the axes x, y, z as columns"""
    return np.stack([x, y, z], axis=-1)


def by_y(y, x):
    """The frame of a bone along y, with x across it as near as it lies to x"""
    y = units(y)
    x = across(x, y)
    return frames(x, y, np.cross(x, y))


def by_y_z(y, z):
    y = units(y)
    z = across(z, y)
    return frames(np.cross(y, z), y, z)


def by_x_z(x, z):
    x = units(x)
    z = across(z, x)
    return frames(x, np.cross(z, x), z)


def by_z_x(z, x):
    z = units(z)
    x = across(x, z)
    return frames(x, np.cross(z, x), z)


def mean_rotation(m):
    """The rotation nearest to the mean of rotation matrices"""
    u, _, vt = np.linalg.svd(np.mean(m, axis=0))
    if np.linalg.det(u @ vt) < 0.0:
        u[:, -1] = -u[:, -1]
    return u @ vt


def angle(a, b):
    """How far apart two rotations are, in degrees"""
    return float(np.degrees(np.arccos(np.clip((np.trace(a.T @ b) - 1.0) / 2.0, -1.0, 1.0))))


def level(r):
    """The rotation that stands upright along y and faces where r faces on the ground"""
    ahead = r[:, 2] - r[1, 2] * np.array([0.0, 1.0, 0.0])
    z = ahead / np.linalg.norm(ahead)
    return np.stack([np.cross([0.0, 1.0, 0.0], z), [0.0, 1.0, 0.0], z], axis=-1)


def thorax_of(m):
    return by_y_z(0.5 * (m['C7'] + m['CLAV']) - 0.5 * (m['T10'] + m['STRN']),
                  0.5 * (m['CLAV'] + m['STRN']) - 0.5 * (m['C7'] + m['T10']))


def circular_median(degrees):
    """Where angles in degrees lie on average, as the direction of the mean of their unit vectors"""
    return float(np.degrees(np.angle(np.mean(np.exp(1j * np.radians(degrees))))))


def turn(m, side):
    """How far the forearm of a side ('L' or 'R') is turned in every frame, in degrees from full supination toward
    pronation: about the forearm, from the inner side of the elbow (HUM against RAD) to the little finger side of the
    wrist (WRB against WRA). The ulna hangs at the elbow by a hinge and does not turn, so this is the turn of the radius
    about it, 0 with the palm ahead and the arm down, about 90 with the thumb ahead"""
    elbow, wrist = 0.5 * (m[side + 'HUM'] + m[side + 'RAD']), 0.5 * (m[side + 'WRA'] + m[side + 'WRB'])
    y = units(wrist - elbow)
    inner = across(m[side + 'HUM'] - m[side + 'RAD'], y)
    little = across(m[side + 'WRB'] - m[side + 'WRA'], y)
    sign = 1.0 if side == 'L' else -1.0
    return sign * np.degrees(np.arctan2(np.sum(np.cross(inner, little) * y, axis=1), np.sum(inner * little, axis=1)))


def sides(m):
    """Per frame and pair of PAIRS whether the left marker lies left of the right one across the thorax"""
    left = thorax_of(m)[:, :, 0]
    return {pair: np.sum((m['L' + pair] - m['R' + pair]) * left, axis=1) > 0.0 for pair in PAIRS}


def faults(m, rate):
    """Per frame whether the cameras got it wrong, see FAST"""
    count = len(m['C7'])
    bad = np.zeros(count, bool)
    def around(steps):
        bad[steps] = True
        bad[steps + 1] = True
    for name in MARKERS:
        around(np.where(np.linalg.norm(np.diff(m[name], axis=0), axis=1) * rate > FAST)[0])
    for a, b in RIGID:
        d = np.linalg.norm(m[a] - m[b], axis=1)
        bad |= np.abs(d - np.median(d)) > STRAY
    for side in 'LR':
        phi = turn(m, side)
        jumps = np.where(np.abs((np.diff(phi) + 180.0) % 360.0 - 180.0) > 90.0)[0]
        around(jumps)
        for a, b in zip(np.concatenate(([0], jumps + 1)), np.concatenate((jumps + 1, [count]))):
            if np.cos(np.radians(circular_median(phi[a:b]) - TURN)) < 0.0:
                bad[a:b] = True
    for left in sides(m).values():
        bad |= ~left
    return bad


def load(path):
    """The markers of a trial in meters and in the axes of the library, with the names of mixed up pairs set right, the
    frames per second, and the pairs that were mixed up"""
    c3d = C3d(path)
    if c3d.units != 'mm':
        raise ValueError('the points of %s are in %s, not mm' % (path, c3d.units))
    missing = [n for n in MARKERS + POLE if n not in c3d.labels]
    if missing:
        raise ValueError('%s has no marker %s' % (path, ', '.join(missing)))
    m = {n: c3d.points[:, c3d.labels.index(n)] @ LAB.T / 1000.0 for n in MARKERS + POLE}
    if any(np.isnan(m[n]).any() for n in MARKERS):
        raise ValueError('the cameras lost markers of %s' % path)
    if np.mean(m['LFHD'][:, 1] - m['LHEE'][:, 1]) < 1.0:
        raise ValueError('z of the lab of %s is not up' % path)
    swapped = []
    for pair, left in sides(m).items():
        if np.mean(left) < 0.5:
            m['L' + pair], m['R' + pair] = m['R' + pair], m['L' + pair]
            swapped.append(pair)
    for side in 'LR':
        if np.cos(np.radians(circular_median(turn(m, side)) - TURN)) < 0.0:
            m[side + 'WRA'], m[side + 'WRB'] = m[side + 'WRB'], m[side + 'WRA']
            swapped.append(side + 'WR')
    return m, c3d.rate, swapped


def segments(m):
    """The frames of pelvis, thorax, head and feet as their markers give them, and those of forearms and hands"""
    front, back = 0.5 * (m['LFWT'] + m['RFWT']), 0.5 * (m['LBWT'] + m['RBWT'])
    out = {'pelvis': by_x_z(m['LFWT'] - m['RFWT'], front - back), 'thorax': thorax_of(m),
           'head': by_x_z(0.5 * (m['LFHD'] + m['LBHD']) - 0.5 * (m['RFHD'] + m['RBHD']),
                          0.5 * (m['LFHD'] + m['RFHD']) - 0.5 * (m['LBHD'] + m['RBHD']))}
    for side, s, sign in (('left', 'L', 1.0), ('right', 'R', -1.0)):
        out[side + ' foot'] = by_z_x(0.5 * (m[s + 'TAR'] + m[s + 'TARI']) - m[s + 'HEE'],
                                     sign * (m[s + 'TAR'] - m[s + 'TARI']))
        wrist = 0.5 * (m[s + 'WRA'] + m[s + 'WRB'])
        out[side + ' forearm'] = by_y_z(0.5 * (m[s + 'HUM'] + m[s + 'RAD']) - wrist, m[s + 'WRA'] - m[s + 'WRB'])
        out[side + ' hand'] = by_y_z(wrist - m[s + 'CAR'], m[s + 'WRA'] - m[s + 'WRB'])
    return out


def turns(m, calm):
    """For one trial, how each frame of UPRIGHT turns in its own axes to stand upright and flat in the first calm
    frames, and how each hand turns to lie as its forearm does there"""
    seg = {k: mean_rotation(v[:calm]) for k, v in segments(m).items()}
    out = {k: seg[k].T @ level(seg[k]) for k in UPRIGHT}
    for hand in HANDS:
        out[hand] = seg[hand].T @ seg[hand.split()[0] + ' forearm']
    return out


def calibrate(paths):
    """The turns of a series of trials, see the top of the file: per frame the mean over the trials, without those more
    than OUTLIER degrees from the first mean"""
    found = []
    for path in paths:
        try:
            m, rate, _ = load(path)
        except ValueError:
            continue
        calm = max(1, int(round(CALM * rate)))
        if not faults(m, rate)[:calm].any():
            found.append(turns(m, calm))
    if not found:
        raise ValueError('no trial of %s can be read' % ', '.join(paths))
    out = {}
    for k in found[0]:
        all_ = np.array([f[k] for f in found])
        first = mean_rotation(all_)
        near = [r for r in all_ if angle(r, first) <= OUTLIER]
        out[k] = mean_rotation(np.array(near)) if near else first
    return out


def series_of(path):
    """The trials of the series a trial belongs to: the C3D files one folder below the folder above it"""
    path = os.path.abspath(path)
    found = sorted(glob.glob(os.path.join(os.path.dirname(os.path.dirname(path)), '*', '*.c3d')))
    return found if path in found else [path]


class MarkerScene:
    """The joints of a C3D file of CrowdDNA and their motion, as make_clip.BvhScene has those of a BVH file: positions
    and rotations per frame, and a bind pose that stands upright facing +z with the arms down, where every joint is
    turned by nothing. With calibration the turns of its series, see calibrate; without, they are worked out from the
    trials of its series. With first and last only those frames of the file, the first at time 0: the person must
    stand still in the first CALM seconds of them."""

    # A leg takes the plane of its knee from its foot, see the top of the file and make_clip.limb_aheads
    legs_by_foot = True

    def __init__(self, path, calibration=None, first=0, last=None):
        m, rate, self.swapped = load(path)
        m = {k: v[first:None if last is None else last + 1] for k, v in m.items()}
        if calibration is None:
            calibration = calibrate(series_of(path))
        self.rate = rate
        count = len(m['C7'])
        calm = max(1, min(count, int(round(CALM * rate))))
        self.duration = (count - 1) / rate
        self.js = {}
        self.name = {name: k for k, (name, _) in enumerate(JOINTS)}
        self.markers = m
        seg = segments(m)

        # the hips, Harrington and others (2007): from the middle between the front markers, pelvis depth PD and width
        # PW, the hip lies 0.24 PD + 9.9 mm back, 0.30 PW + 10.9 mm down, 0.33 PW + 7.3 mm to the side
        front, back = 0.5 * (m['LFWT'] + m['RFWT']), 0.5 * (m['LBWT'] + m['RBWT'])
        pelvis = seg['pelvis']
        width = float(np.mean(np.linalg.norm(m['LFWT'] - m['RFWT'], axis=1)))
        depth = float(np.mean(np.linalg.norm(front - back, axis=1)))
        def hip(side):
            local = np.array([side * (0.33 * width + 0.0073), -0.30 * width - 0.0109, -0.24 * depth - 0.0099])
            return front + pelvis @ local
        hips = {'Left': hip(1.0), 'Right': hip(-1.0)}
        # the shoulders, Rab and others (2002): 17 % of the width between the acromions below each, along the thorax
        thorax = seg['thorax']
        span = float(np.mean(np.linalg.norm(m['LSHO'] - m['RSHO'], axis=1)))

        p, r = {}, {}
        p['Hips'] = 0.5 * (hips['Left'] + hips['Right'])
        neck = 0.5 * (m['C7'] + m['CLAV'])
        r['Hips'] = pelvis @ calibration['pelvis']
        r['Chest4'] = thorax @ calibration['thorax']
        r['Head'] = seg['head'] @ calibration['head']
        for k, name in enumerate(('Chest', 'Chest2', 'Chest3')):
            p[name] = p['Hips'] + (k + 1) / 4.0 * (neck - p['Hips'])
        p['Chest4'], p['Neck'] = neck, neck
        p['Head'] = 0.25 * (m['LFHD'] + m['RFHD'] + m['LBHD'] + m['RBHD'])
        for side, s, sign in (('Left', 'L', 1.0), ('Right', 'R', -1.0)):
            low = side.lower()
            shoulder = m[s + 'SHO'] - 0.17 * span * thorax[:, :, 1]
            elbow = 0.5 * (m[s + 'HUM'] + m[s + 'RAD'])
            wrist = 0.5 * (m[s + 'WRA'] + m[s + 'WRB'])
            knee = 0.5 * (m[s + 'KNE'] + m[s + 'KNI'])
            ankle = 0.5 * (m[s + 'ANE'] + m[s + 'ANI'])
            p[side + 'Shoulder'], p[side + 'Elbow'], p[side + 'Wrist'] = shoulder, elbow, wrist
            p[side + 'Hip'], p[side + 'Knee'], p[side + 'Ankle'] = hips[side], knee, ankle
            p[side + 'Toe'] = m[s + 'TOE']
            # the axes across the limbs point to the left: out of the body on the left side, into it on the right
            r[side + 'Shoulder'] = by_y(shoulder - elbow, sign * (m[s + 'RAD'] - m[s + 'HUM']))
            r[side + 'Elbow'] = seg[low + ' forearm']
            r[side + 'Wrist'] = seg[low + ' hand'] @ calibration[low + ' hand']
            r[side + 'Hip'] = by_y(hips[side] - knee, sign * (m[s + 'KNE'] - m[s + 'KNI']))
            r[side + 'Knee'] = by_y(knee - ankle, sign * (m[s + 'ANE'] - m[s + 'ANI']))
            foot = seg[low + ' foot'] @ calibration[low + ' foot']
            r[side + 'Ankle'], r[side + 'Toe'] = foot, foot

        # quaternions, x y z w; the spine shares the turn from the pelvis to the thorax, the neck half that to the head
        q = {name: np.array([mc.from_axes(*f.T) for f in r[name]]) for name in r}
        def share(a, b, t):
            return np.array([mc.unit(mc.slerp(x, y, t)) for x, y in zip(q[a], q[b])])
        q['Chest'], q['Chest2'], q['Chest3'] = (share('Hips', 'Chest4', t) for t in (0.25, 0.5, 0.75))
        q['Neck'] = share('Chest4', 'Head', 0.5)
        for name in ('Chest', 'Chest2', 'Chest3', 'Neck'):
            r[name] = np.array([np.column_stack([mc.qrot(x, e) for e in np.eye(3)]) for x in q[name]])
        self.p = np.stack([p[name] for name, _ in JOINTS], axis=1)
        self.q = np.stack([q[name] for name, _ in JOINTS], axis=1)
        for k in range(1, count):
            flip = np.sum(self.q[k] * self.q[k - 1], axis=1) < 0.0
            self.q[k, flip] = -self.q[k, flip]

        # the bind pose: every joint turned by nothing, each where it lies from its parent in the frame of the parent,
        # on average over the first calm frames
        self.bind = np.zeros((len(JOINTS), 3))
        self.bind[0] = np.mean(p['Hips'][:calm], axis=0)
        for k, (name, up) in enumerate(JOINTS):
            if up is not None:
                offset = np.einsum('fji,fj->fi', r[up][:calm], p[name][:calm] - p[up][:calm]).mean(axis=0)
                self.bind[k] = self.bind[self.name[up]] + offset
        self.frames = count

    def world(self, time):
        """Position and rotation of every joint at a time of the motion, or in the bind pose for None"""
        if time is None:
            return list(self.bind), [np.array([0.0, 0.0, 0.0, 1.0])] * len(JOINTS)
        at = min(max(time * self.rate, 0.0), self.frames - 1.0)
        j = min(int(at), self.frames - 2) if self.frames > 1 else 0
        share = at - j
        after = min(j + 1, self.frames - 1)
        p = self.p[j] + share * (self.p[after] - self.p[j])
        q = [mc.unit(mc.slerp(a, b, share)) for a, b in zip(self.q[j], self.q[after])]
        return list(p), q
