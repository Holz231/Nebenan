"""make_clip.py [--once] [--ground] [--from=s] [--to=s] [--turn=deg] [--gait] [--still] [--cycle] [--feet]
[--terms=text] file name out.h [gain [slow]]:
the first animation of a glTF binary, the motion of a BVH file, or that of a C3D file of the CrowdDNA dataset whose
markers markers.py makes joints of, as a clip for the humanoid of the library,
nbMakeHumanoidBones, as C tables to give to nbFigureDef::clips or nbFigure_PlayClip. The bones of the library come
from bones.json, written by dump_bones.c. A glTF file must have the joints named in MAP, those of the rig of
Quaternius that the mannequin of this directory has, or those named in MAP_UE5, the mannequin of Unreal Engine 5 with
five joints of the spine and two of the neck; a BVH file those named in MAP_SMPL, the body joints of SMPL and SMPL-X,
as tools write them that take a motion from a video, or those named in MAP_100STYLE, the skeleton of the 100STYLE
dataset. The file is bound standing upright along +y, its arms out or down; a bind pose that faces another way than +z
is turned to it, see retarget. Reads the file only, runs nothing from it.

Each bone turns as its joint turns away from the bind pose of the file. The trunk, the head and the feet take the bind
pose for the rest pose of the library; arms and legs point as those of the file do, and since elbows and knees of the
library bend about one axis, upper and lower bone turn about themselves so that this axis lies across the plane they
bend in, and the lower bone turns about that axis alone. The pelvis moves as that of the file, sideways and ahead scaled
by the lengths of the legs, and as high that the soles stand on the ground on average. The last keyframe becomes the
first, so the clip loops without a jump; with --once it stays as it is, for a move that is played once, a strike or a
kick. With --ground the lowest corner of a sole is on the ground in every keyframe, see ground: for a motion without a
jump whose height drifts. With a gain the clip moves that many times as far about its mean pose while its feet stand
still, see exaggerate: for an idle animation whose movement is hard to see from the distance of a game camera; a gain of
1 only plants the feet. With slow the clip takes that many times as long, its keyframes that much farther apart. With
--from and --to only that part of the motion becomes the clip, in seconds from its start, moved over the ground so that
the middle between the ankles is under the origin on average, see center: a part from the middle of a motion that goes
somewhere stands where the figure stands. With --turn the clip turns about up by that many degrees, toward the left,
before: for a motion that goes ahead in another direction than +z. With --gait it is one cycle of a gait, from a foot
touching down to the same foot touching down again: the file also gets an nbGaitClipDef with the speed the clip goes
over the ground and when each foot touches down and lifts off, see gait, for nbFigureDef::gaitClips. With --still a foot
stands in that cycle while a corner of its sole stands still on the ground, not by how high its sole is: for a motion
whose feet do not come clear of the ground by much, or dip into it, as a recorded one may, and for a run. With --cycle
the tool finds that cycle in a longer motion by itself, see find_cycle: from a touchdown of the left foot to its next
one, the pair nearest the middle of the motion. With --feet and a gain each foot stands on the ground, see exaggerate.
With --terms the text goes into the head of the tables: where the motion comes from, its license and what was changed,
for a file that does not say so itself, as a glTF file may in its asset block and a BVH file cannot.
Run with python3 -I, needs numpy."""
import json
import os
import sys
import textwrap

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from bvh import Bvh  # noqa: E402
from glb import Glb  # noqa: E402

FPS = 30
# A bind pose that faces this many degrees away from +z or more is turned to it, see retarget
FACING = 5.0
# With --cycle a foot that stands or is in the air for no more keyframes than this in a row does not count, see steady
BLINK = 2
# A limb counts as bent from this sine of the angle between its two bones, and by its bend alone from the second; nearer
# to straight the plane it bends in is that of the hinge of the file, see limb_aheads
STRAIGHT = (0.09, 0.26)
# Bent by this sine or more, 30 degrees, a limb bends forward and shows where the hinge of the file lies, see limb_aheads
BENT = 0.5
# A leg that takes the plane of its knee from its foot bends by its own bend alone from this sine on, 45 degrees, and in
# the plane of the foot alone up to STRAIGHT[0], see limb_aheads
FOOT_BENT = 0.707
# A bend nearer to straight than BENT goes into the plane fully where it lies within 25 degrees of the hinge of the file,
# the cosine of the second, and not at all from 50, the first, see limb_aheads
ACROSS = (0.64, 0.9)
# An arm that straightens turns its plane against the upper bone by at most this many degrees a frame where it is nearly
# straight, see limb_aheads
PLANE_RATE = 2.0
# Bone of the library, joint of the file, the joint its direction is measured to, and how the rest poses meet: 'keep'
# the bind pose of the file is the rest pose of the library, 'half' halfway between the bones before and after, 'aim'
# the bone points as the joint does, 'parent' as the bone before it, 'yaw' as the joint does on the ground
MAP = [('pelvis', 'pelvis', None, 'keep'), ('belly', 'spine_01', None, 'keep'), ('ribs', 'spine_02', None, 'keep'),
       ('lower chest', 'spine_03', None, 'half'), ('chest', 'spine_03', None, 'keep'), ('neck', 'neck_01', None, 'keep'),
       ('head', 'Head', None, 'keep'),
       ('upper arm left', 'upperarm_l', 'lowerarm_l', 'aim'), ('forearm left', 'lowerarm_l', 'hand_l', 'aim'),
       ('hand left', 'hand_l', None, 'parent'),
       ('upper arm right', 'upperarm_r', 'lowerarm_r', 'aim'), ('forearm right', 'lowerarm_r', 'hand_r', 'aim'),
       ('hand right', 'hand_r', None, 'parent'),
       ('thigh left', 'thigh_l', 'calf_l', 'aim'), ('shin left', 'calf_l', 'foot_l', 'aim'),
       ('foot left', 'foot_l', 'ball_l', 'yaw'),
       ('thigh right', 'thigh_r', 'calf_r', 'aim'), ('shin right', 'calf_r', 'foot_r', 'aim'),
       ('foot right', 'foot_r', 'ball_r', 'yaw')]
# Upper bone, lower bone, the joint the lower one ends in, and to which side of the upper bone the lower one bends
LIMBS = ((7, 8, 'hand_l', 1.0), (10, 11, 'hand_r', 1.0), (13, 14, 'foot_l', -1.0), (16, 17, 'foot_r', -1.0))
# The same for the skeleton of SMPL and SMPL-X, as tools that take a motion from a video write it to a BVH file: 22
# body joints named like these, bound in a T-pose facing +z with +y up; fingers, jaw and eyes stay out
MAP_SMPL = [('pelvis', 'pelvis', None, 'keep'), ('belly', 'spine1', None, 'keep'), ('ribs', 'spine2', None, 'keep'),
            ('lower chest', 'spine3', None, 'half'), ('chest', 'spine3', None, 'keep'), ('neck', 'neck', None, 'keep'),
            ('head', 'head', None, 'keep'),
            ('upper arm left', 'left_shoulder', 'left_elbow', 'aim'), ('forearm left', 'left_elbow', 'left_wrist', 'aim'),
            ('hand left', 'left_wrist', None, 'parent'),
            ('upper arm right', 'right_shoulder', 'right_elbow', 'aim'), ('forearm right', 'right_elbow', 'right_wrist', 'aim'),
            ('hand right', 'right_wrist', None, 'parent'),
            ('thigh left', 'left_hip', 'left_knee', 'aim'), ('shin left', 'left_knee', 'left_ankle', 'aim'),
            ('foot left', 'left_ankle', 'left_foot', 'yaw'),
            ('thigh right', 'right_hip', 'right_knee', 'aim'), ('shin right', 'right_knee', 'right_ankle', 'aim'),
            ('foot right', 'right_ankle', 'right_foot', 'yaw')]
# The same for the skeleton of the mannequin of Unreal Engine 5, as its glTF exporter writes an animation with its
# skeleton: named as MAP, with five joints of the spine and two of the neck, bound with the arms down by its sides. Each
# bone of the library takes the joint that ends where it ends, so the bend of spine_01 goes to the belly with that of
# spine_02 and that of neck_01 to the neck with that of neck_02. The limbs are those of LIMBS.
MAP_UE5 = [('pelvis', 'pelvis', None, 'keep'), ('belly', 'spine_02', None, 'keep'), ('ribs', 'spine_03', None, 'keep'),
           ('lower chest', 'spine_04', None, 'half'), ('chest', 'spine_05', None, 'keep'),
           ('neck', 'neck_02', None, 'keep'), ('head', 'head', None, 'keep'),
           ('upper arm left', 'upperarm_l', 'lowerarm_l', 'aim'), ('forearm left', 'lowerarm_l', 'hand_l', 'aim'),
           ('hand left', 'hand_l', None, 'parent'),
           ('upper arm right', 'upperarm_r', 'lowerarm_r', 'aim'), ('forearm right', 'lowerarm_r', 'hand_r', 'aim'),
           ('hand right', 'hand_r', None, 'parent'),
           ('thigh left', 'thigh_l', 'calf_l', 'aim'), ('shin left', 'calf_l', 'foot_l', 'aim'),
           ('foot left', 'foot_l', 'ball_l', 'yaw'),
           ('thigh right', 'thigh_r', 'calf_r', 'aim'), ('shin right', 'calf_r', 'foot_r', 'aim'),
           ('foot right', 'foot_r', 'ball_r', 'yaw')]
LIMBS_SMPL = ((7, 8, 'left_wrist', 1.0), (10, 11, 'right_wrist', 1.0), (13, 14, 'left_ankle', -1.0),
              (16, 17, 'right_ankle', -1.0))
# The same for the skeleton of the 100STYLE dataset, recorded with an Xsens suit and written as BVH: four joints of the
# chest over the hips, a collar before each shoulder, which goes into where the upper arm points, and a toe on each foot
MAP_100STYLE = [('pelvis', 'Hips', None, 'keep'), ('belly', 'Chest', None, 'keep'), ('ribs', 'Chest2', None, 'keep'),
                ('lower chest', 'Chest3', None, 'keep'), ('chest', 'Chest4', None, 'keep'), ('neck', 'Neck', None, 'keep'),
                ('head', 'Head', None, 'keep'),
                ('upper arm left', 'LeftShoulder', 'LeftElbow', 'aim'), ('forearm left', 'LeftElbow', 'LeftWrist', 'aim'),
                ('hand left', 'LeftWrist', None, 'parent'),
                ('upper arm right', 'RightShoulder', 'RightElbow', 'aim'),
                ('forearm right', 'RightElbow', 'RightWrist', 'aim'), ('hand right', 'RightWrist', None, 'parent'),
                ('thigh left', 'LeftHip', 'LeftKnee', 'aim'), ('shin left', 'LeftKnee', 'LeftAnkle', 'aim'),
                ('foot left', 'LeftAnkle', 'LeftToe', 'yaw'),
                ('thigh right', 'RightHip', 'RightKnee', 'aim'), ('shin right', 'RightKnee', 'RightAnkle', 'aim'),
                ('foot right', 'RightAnkle', 'RightToe', 'yaw')]
LIMBS_100STYLE = ((7, 8, 'LeftWrist', 1.0), (10, 11, 'RightWrist', 1.0), (13, 14, 'LeftAnkle', -1.0),
                  (16, 17, 'RightAnkle', -1.0))
# The same for the skeleton of the CMU motion capture database, an ASF file with its AMC motions, see asf_amc.py: a
# joint is where its bone starts, the clavicles go into where the upper arms point, the toes and fingers stay out. A
# hand is lhand or rhand, which bends at the wrist; the forearm ends at lwrist or rwrist, the far part of the forearm
# of the file, which only turns about itself and gives the arm its plane, see LIMBS_CMU and limb_aheads. Until 20
# December 2026 the hand was that part too and never bent, see "Handgelenk von CMU beugt sich" in docs/Roadmap.md.
MAP_CMU = [('pelvis', 'root', None, 'keep'), ('belly', 'lowerback', None, 'keep'), ('ribs', 'upperback', None, 'keep'),
           ('lower chest', 'thorax', None, 'half'), ('chest', 'thorax', None, 'keep'),
           ('neck', 'lowerneck', None, 'keep'), ('head', 'head', None, 'keep'),
           ('upper arm left', 'lhumerus', 'lradius', 'aim'), ('forearm left', 'lradius', 'lwrist', 'aim'),
           ('hand left', 'lhand', None, 'parent'),
           ('upper arm right', 'rhumerus', 'rradius', 'aim'), ('forearm right', 'rradius', 'rwrist', 'aim'),
           ('hand right', 'rhand', None, 'parent'),
           ('thigh left', 'lfemur', 'ltibia', 'aim'), ('shin left', 'ltibia', 'lfoot', 'aim'),
           ('foot left', 'lfoot', 'ltoes', 'yaw'),
           ('thigh right', 'rfemur', 'rtibia', 'aim'), ('shin right', 'rtibia', 'rfoot', 'aim'),
           ('foot right', 'rfoot', 'rtoes', 'yaw')]
LIMBS_CMU = ((7, 8, 'lwrist', 1.0), (10, 11, 'rwrist', 1.0), (13, 14, 'lfoot', -1.0), (16, 17, 'rfoot', -1.0))
FEET = (15, 18)
# Thigh, shin and foot of each leg
LEGS = ((13, 14, 15), (16, 17, 18))
# A leg that reaches for a foot stretches to this share of its length at most, see exaggerate
STRETCH = 0.995


def qmul(a, b):
    """The product of two rotations, x y z w"""
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return np.array([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz])


def qconj(q):
    return np.array([-q[0], -q[1], -q[2], q[3]])


def qrot(q, v):
    u = np.array(q[:3])
    return v + 2.0 * np.cross(u, np.cross(u, v) + q[3] * v)


def unit(v):
    return v / np.linalg.norm(v)


def arc(a, b):
    """The shortest rotation that takes direction a to direction b"""
    a, b = unit(a), unit(b)
    d = float(np.dot(a, b))
    if d < -0.999999:
        axis = np.cross(a, [1.0, 0.0, 0.0])
        if np.linalg.norm(axis) < 1e-6:
            axis = np.cross(a, [0.0, 0.0, 1.0])
        axis = unit(axis)
        return np.array([axis[0], axis[1], axis[2], 0.0])
    c = np.cross(a, b)
    return unit(np.array([c[0], c[1], c[2], 1.0 + d]))


def slerp(a, b, t):
    d = float(np.dot(a, b))
    if d < 0.0:
        b, d = -b, -d
    if d > 0.9995:
        return unit(a + t * (b - a))
    angle = np.arccos(d)
    return (np.sin((1.0 - t) * angle) * a + np.sin(t * angle) * b) / np.sin(angle)


def from_axes(x, y, z):
    """The rotation whose axes are x, y and z"""
    m = np.array([x, y, z]).T
    t = m[0, 0] + m[1, 1] + m[2, 2]
    if t > 0.0:
        r = np.sqrt(1.0 + t) * 2.0
        q = [(m[2, 1] - m[1, 2]) / r, (m[0, 2] - m[2, 0]) / r, (m[1, 0] - m[0, 1]) / r, 0.25 * r]
    elif m[0, 0] > m[1, 1] and m[0, 0] > m[2, 2]:
        r = np.sqrt(1.0 + m[0, 0] - m[1, 1] - m[2, 2]) * 2.0
        q = [0.25 * r, (m[0, 1] + m[1, 0]) / r, (m[0, 2] + m[2, 0]) / r, (m[2, 1] - m[1, 2]) / r]
    elif m[1, 1] > m[2, 2]:
        r = np.sqrt(1.0 + m[1, 1] - m[0, 0] - m[2, 2]) * 2.0
        q = [(m[0, 1] + m[1, 0]) / r, 0.25 * r, (m[1, 2] + m[2, 1]) / r, (m[0, 2] - m[2, 0]) / r]
    else:
        r = np.sqrt(1.0 + m[2, 2] - m[0, 0] - m[1, 1]) * 2.0
        q = [(m[0, 2] + m[2, 0]) / r, (m[1, 2] + m[2, 1]) / r, 0.25 * r, (m[1, 0] - m[0, 1]) / r]
    return unit(np.array(q))


class Scene:
    """The nodes of a glTF binary and its first animation"""

    def __init__(self, path):
        self.glb = Glb(path)
        self.js = self.glb.j
        self.nodes = self.js['nodes']
        self.parent = [-1] * len(self.nodes)
        for i, node in enumerate(self.nodes):
            for child in node.get('children', []):
                self.parent[child] = i
        self.name = {node.get('name', str(i)): i for i, node in enumerate(self.nodes)}
        self.rest = [(np.array(node.get('translation', [0.0, 0.0, 0.0]), float),
                      np.array(node.get('rotation', [0.0, 0.0, 0.0, 1.0]), float),
                      np.array(node.get('scale', [1.0, 1.0, 1.0]), float)) for node in self.nodes]
        self.order = []
        for i in range(len(self.nodes)):
            if self.parent[i] < 0:
                self._walk(i)
        self.tracks, self.duration = {}, 0.0
        for channel in self.js['animations'][0]['channels']:
            sampler = self.js['animations'][0]['samplers'][channel['sampler']]
            times = np.array(self.glb.read(sampler['input']), float)[:, 0]
            key = (channel['target']['node'], channel['target']['path'])
            values = np.array(self.glb.read(sampler['output']), float)
            self.tracks[key] = (times, values, sampler.get('interpolation', 'LINEAR'))
            self.duration = max(self.duration, float(times[-1]))

    def _walk(self, i):
        self.order.append(i)
        for child in self.nodes[i].get('children', []):
            self._walk(child)

    def _local(self, i, time):
        out = list(self.rest[i])
        if time is None:
            return out
        for k, path in enumerate(('translation', 'rotation', 'scale')):
            track = self.tracks.get((i, path))
            if track is None:
                continue
            times, values, mode = track
            if time <= times[0]:
                out[k] = values[0]
            elif time >= times[-1]:
                out[k] = values[-1]
            else:
                j = int(np.searchsorted(times, time, side='right')) - 1
                share = (time - times[j]) / (times[j + 1] - times[j])
                if mode == 'STEP':
                    out[k] = values[j]
                elif path == 'rotation':
                    out[k] = slerp(unit(values[j]), unit(values[j + 1]), share)
                else:
                    out[k] = values[j] + share * (values[j + 1] - values[j])
        return out[0], unit(np.array(out[1])), out[2]

    def world(self, time):
        """Position and rotation of every node at a time of the animation, or in the bind pose for None"""
        count = len(self.nodes)
        p, q, s = [None] * count, [None] * count, [None] * count
        for i in self.order:
            lp, lq, ls = self._local(i, time)
            up = self.parent[i]
            if up < 0:
                p[i], q[i], s[i] = lp, lq, ls
            else:
                p[i] = p[up] + qrot(q[up], s[up] * lp)
                q[i] = unit(qmul(q[up], lq))
                s[i] = s[up] * ls
        return p, q


class Window:
    """A part of the motion of a scene, from start to end in seconds, as a scene of its own"""

    def __init__(self, scene, start, end):
        self.scene, self.start = scene, start
        self.duration = min(end, scene.duration) - start
        self.name, self.js = scene.name, scene.js
        self.arms_by_hand = getattr(scene, 'arms_by_hand', False)
        self.legs_by_foot = getattr(scene, 'legs_by_foot', False)
        if self.duration <= 0.0:
            raise ValueError('--from must be before --to and within the motion')

    def world(self, time):
        return self.scene.world(None if time is None else self.start + time)


class BvhScene:
    """The joints of a BVH file and its motion, as Scene has those of a glTF binary"""

    # Where a leg is nearly straight, the files of 100STYLE turn its knee with the thigh as the suit measured it, the
    # toes about the shin by up to 44 degrees out and 31 in, which the shin of a person does not do straight: the legs
    # take the plane of the knee from the foot, see limb_aheads
    legs_by_foot = True

    def __init__(self, path):
        self.bvh = Bvh(path)
        self.js = {}
        self.name = {name: i for i, name in enumerate(self.bvh.names)}
        self.duration = (len(self.bvh.frames) - 1) * self.bvh.frame_time
        axes = {'X': np.array([1.0, 0.0, 0.0]), 'Y': np.array([0.0, 1.0, 0.0]), 'Z': np.array([0.0, 0.0, 1.0])}
        # per frame the place of the root and the rotation of every joint against its parent: the angles of a joint
        # turn it in the order of its channels, the first about the axes of its parent
        self.moves, self.turns = [], []
        for frame in self.bvh.frames:
            move, turns = np.zeros(3), []
            for i, channels in enumerate(self.bvh.channels):
                turn = np.array([0.0, 0.0, 0.0, 1.0])
                for k, channel in enumerate(channels):
                    value = frame[self.bvh.first[i] + k]
                    if channel.endswith('rotation'):
                        half = 0.5 * np.radians(value)
                        turn = qmul(turn, np.append(np.sin(half) * axes[channel[0]], np.cos(half)))
                    elif i == 0:
                        move = move + value * axes[channel[0]]
                turns.append(unit(turn))
            self.moves.append(move)
            self.turns.append(turns)

    def world(self, time):
        """Position and rotation of every joint at a time of the motion, or in the bind pose for None"""
        count = len(self.bvh.names)
        if time is None:
            move, turns = np.array(self.bvh.offset[0]), [np.array([0.0, 0.0, 0.0, 1.0])] * count
        else:
            at = min(max(time / self.bvh.frame_time, 0.0), len(self.moves) - 1.0)
            j = min(int(at), len(self.moves) - 2) if len(self.moves) > 1 else 0
            share = at - j
            after = min(j + 1, len(self.moves) - 1)
            move = self.moves[j] + share * (self.moves[after] - self.moves[j])
            turns = [slerp(a, b, share) for a, b in zip(self.turns[j], self.turns[after])]
        p, q = [None] * count, [None] * count
        for i in range(count):
            up = self.bvh.parent[i]
            if up < 0:
                p[i], q[i] = move, turns[i]
            else:
                p[i] = p[up] + qrot(q[up], np.array(self.bvh.offset[i]))
                q[i] = unit(qmul(q[up], turns[i]))
        return p, q


def pose(bones, rotations, root_p, root_q):
    """Position and rotation of every bone of the library in the frame of the figure"""
    p, q = [None] * len(bones), [None] * len(bones)
    for i, bone in enumerate(bones):
        up = bone['parent']
        if up < 0:
            p[i], q[i] = np.array(root_p), np.array(root_q)
        else:
            q[i] = unit(qmul(q[up], qmul(np.array(bone['q']), rotations[i])))
            p[i] = p[up] + qrot(q[up], np.array(bone['p']))
    return p, q


def lowest_sole(bones, p, q):
    low = 1.0e9
    for i in FEET:
        center, half = np.array(bones[i]['center']), np.array(bones[i]['half'])
        for sx in (-1.0, 1.0):
            for sy in (-1.0, 1.0):
                low = min(low, (p[i] + qrot(q[i], center + np.array([sx * half[0], sy * half[1], -half[2]])))[1])
    return low


def lowest_body(bones, p, q):
    """How high the lowest point of any bone is: a capsule by its ends less its radius, a box by its corners"""
    low = 1.0e9
    for i, b in enumerate(bones):
        if b['shape'] == 0:
            for end in (b['start'], b['end']):
                low = min(low, (p[i] + qrot(q[i], np.array(end, float)))[1] - b['radius'])
        else:
            center, half = np.array(b['center'], float), np.array(b['half'], float)
            for sx in (-1.0, 1.0):
                for sy in (-1.0, 1.0):
                    for sz in (-1.0, 1.0):
                        low = min(low, (p[i] + qrot(q[i], center + half * np.array([sx, sy, sz])))[1])
    return low


def limb_aheads(poses, joint, name, limb, keep=False, by_hand=False, by_foot=0.0, hands=None):
    """Where the lower bone of a limb bends to in every frame, across the upper bone, from the places of the joints of
    the file and the bones as they turn with the file before the limbs.

    The hinge of the file: where a limb of 100STYLE is bent by BENT or more, it bends to one side of the upper bone as
    that turns with the file, the same in every frame within 5 to 25 degrees and never the other way, in walks, runs
    and the gestures of Angry. That side, the mean over those frames, is the hinge; without such a frame the upper bone
    as it turns with the file. A limb bent by BENT or more bends in the plane of its bend, unless that lies across the
    hinge by more than 60 degrees. Nearer to straight it bends in that plane as far as it is bent (STRAIGHT) and lies
    along the hinge (ACROSS), elsewhere in that of the hinge. One that bends the other way is overstretched and bends
    back, as an elbow of a suit often does by 15 to 30 degrees, in the plane of its bend nearer to straight and in that
    of the hinge from BENT on. Every share changes smoothly, also where a bend goes from one side of the hinge to the
    other, so the plane turns no faster than the file moves: in ten motions of 100STYLE a forearm turns at most 49
    degrees within 1/30 s where the bend of the file changes fast, and points at the wrist of the file within 23.

    Before, the plane of every limb bent by STRAIGHT[1] or more was that of its bend, turned forward: an overstretched
    elbow turned upper arm and hand half round in one frame and back, in 163 frames of LeanBack_FR up to 179.8
    degrees, while no joint of the file turns more than 16 degrees in that time.

    An arm that straightens fast went from the plane of its bend to that of the hinge within a frame or two where the two
    lay apart: in a punch the elbow goes from 58 to 9 degrees in 2 frames, and 40 to 60 degrees of turn went from the
    upper arm into the hand and back, 72 times in Punch_BR and 107 in Punch_TR1 a turn of more than 40 degrees within a
    frame at an upper arm or a hand. Nearly straight, where the plane hardly moves the hand, an arm now turns its plane
    by at most PLANE_RATE degrees a frame, and bent as far as the share of its own plane allows: 6 and 36 such turns,
    and the forearm points nearer to the wrist of the file than before (98 % of the frames within 8.1 and 7.7 degrees
    instead of 8.7 and 8.4). The legs keep their plane as it is: knees bend in that of their hinge within 2 to 3
    degrees in every file.

    With keep the hinge is the upper bone as it turns with the file: a leg of a scene that asks for it (keep_knees, the
    scenes of markers.py until 19 December 2026, none since) bends in the plane of the line between its knee markers
    where it is nearly straight, and in that of its own bend as it bends further, as every limb does. The markers of
    CrowdDNA put the axis a knee bends about 2 to 54 degrees from that line (median per series of the frames bent by 30
    degrees or more, the shank leaning across more the more it bends), and with the hinge of the file the thigh of a
    person who stands still turned with it: in the 1182 motions of CrowdDNA 38 and 43 degrees against the pelvis at the
    start (95 %), and 504 motions took a hinge past its range. Kept, 26 and 26 degrees and 448 motions; a foot turns
    against its shin by more than 20 degrees at the start in 181 and 134 motions instead of 318 and 172. In 300 of them
    a thigh turns by 22.2 degrees within 1/30 s at most instead of 32.8, and the ankles lie as near those of the file as
    before. The arms, kept the same way, change by under a degree, so they keep their hinge.

    With by_hand an arm takes all this not from its upper bone as it turns with the file but from its hand, turned back
    by the bend of the wrist: the hinge is the mean turn of the hand against the plane of the bend where it is bent, and
    nearly straight the elbow bends in the plane the hand gives it so, and bent it bends where it bends: by STRAIGHT[1]
    or more to the side of that plane, from BENT on to either side. For files that cannot tell how the upper arm turns
    about itself while the arm is straight: in the recordings of CMU to get up the upper arm then lay up to 114 degrees
    past the twist of its shoulder and the hand up to 89 past that of its wrist, in 4.0 and 2.3 % of the frames, with the
    elbow bent by 12 degrees in the median there and by 59 elsewhere; see arms_by_hand in asf_amc.py. With hands, a
    rotation for every frame, the hand is that and not the bone below the limb: for a file whose hand bends at another
    joint than the one that turns it with the forearm, as CMU, where the bend of the wrist would turn the plane with it:
    taken from the bent hand, an upper arm of the recordings of CMU turned by up to 29 degrees otherwise.

    With by_foot, the sign that turns the axis across the foot into the plane of the knee at rest, a leg takes all this
    not from its thigh as it turns with the file but from its foot: the plane of the axis the ankle bends about, across
    the foot, which bending the ankle up or down does not turn, and the hinge lies in that plane, as a knee points where
    its toes point at rest. Bent by FOOT_BENT, 45 degrees, or more, the knee bends where it bends, as without, and
    between STRAIGHT[0] and that the share of its own bend grows smoothly. For files whose knee is a hinge and whose
    foot turns about the shin: in the recordings of CMU to get up every foot of a leg bent by less than 15 degrees lay
    past the limits of its ankle, the toes turned out by 40 degrees in the median, as a person lying on the back lets
    the whole leg roll outward; see legs_by_foot in asf_amc.py. And the files of 100STYLE, which turn a straight knee
    with the thigh as the suit measured it: the toes turned about the shin by up to 44 degrees out and 31 in (0.5 and
    99.5 % of the legs bent by less than 5 degrees), where the shin of a person does not turn about itself; see
    legs_by_foot of BvhScene. And the markers of CrowdDNA, see legs_by_foot in markers.py. The toes may turn about the
    shin of the figure as far as a person turns the foot against the thigh, 23 degrees out and 10 in with the knee
    straight and 45 and 25 from 30 degrees on, see the ankle in nbMakeHumanoidBones. Of the 75 589 frames of four styles
    of 100STYLE (WideLegs, Neutral, Punch, Followed) a foot turned more than 5 degrees past that in 4.65 % with the
    hinge of the file, 1.82 % with the plane of the foot up to 15 degrees, as CMU had it until 19 December 2026, 0.80 %
    up to 30 and 0.57 % up to 45; a hip then lies more than 5 degrees past its limits in 0.06, 0.26, 0.37 and 0.43 %,
    since the thigh takes the turn of the toes. Of the 3 920 frames of the bank to get up of CMU a foot lies more than 5
    degrees past the ankle in 12.3 % up to 15 degrees and in 10.8 % up to 45, most of them with the toes lifted past 40,
    which no joint of the toes takes, or kneeling on the heels with the toes turned in by up to 70; the toes lie outside
    the range of a person in 5.9 and 3.0 % of the legs. These counts take the turn of the toes about the shin;
    nebenan_limit_check, which measures with the limits of the library, counts a foot past in 1.32 and 1.24 % of the
    frames of the 36 styles with the hinge of the file and in 0.16 and 0.16 % up to 45, the thighs in 0.29 and 0.20 %
    and in 0.49 and 0.41 %, which export_motion.legs_untwist brings to 0.30 and 0.22 %; until 19 December 2026 it took
    the widest limits of the foot, however far the knee was bent, and counted far fewer feet. The bend is the sine of
    the angle between the two bones, so a knee bent past 135 degrees, as kneeling on the heels, counts as bent less and
    takes a little of its plane from the foot; counted as fully bent past 90 degrees, a foot of the bank to get up lay
    past its limits in 5.61 instead of 5.41 % of the frames, so it stays. See "Fuß folgt dem Knie" and "Überschuss der
    Oberschenkel an den Fuß" in docs/Roadmap.md."""
    upper, lower, to, sign = limb
    count = len(poses)
    alongs, sides, bends, wases, twists = [], [], [], [], np.zeros(count)
    for k, (p, world) in enumerate(poses):
        along = unit(p[joint[lower]] - p[joint[upper]])
        below = unit(p[name[to]] - p[joint[lower]])
        side = sign * (below - np.dot(below, along) * along)
        if by_hand:
            # the hand turned back by the bend of the wrist and of the elbow onto the upper bone
            hand = world[lower + 1] if hands is None else hands[k]
            back = qmul(arc(qrot(hand, np.array([0.0, 1.0, 0.0])), along), hand)
            was = qrot(back, np.array([0.0, 0.0, 1.0]))
        elif by_foot:
            # across the axis the ankle bends about, the x axis of the foot
            was = by_foot * np.cross(along, qrot(world[lower + 1], np.array([1.0, 0.0, 0.0])))
        else:
            was = qrot(world[upper], np.array([0.0, 0.0, 1.0]))
        was = unit(was - np.dot(was, along) * along)
        twists[k] = np.arctan2(np.dot(np.cross(was, side), along), np.dot(was, side))
        alongs.append(along)
        sides.append(side)
        bends.append(float(np.linalg.norm(side)))
        wases.append(was)
    bent = np.array(bends) >= BENT
    hinge = float(np.angle(np.mean(np.exp(1j * twists[bent])))) if bent.any() and not keep and not by_foot else 0.0
    def smooth(x):
        x = min(1.0, max(0.0, x))
        return x * x * (3.0 - 2.0 * x)

    aheads, shares = [], []
    for k in range(count):
        along, was, bend = alongs[k], wases[k], bends[k]
        plane = np.cos(hinge) * was + np.sin(hinge) * np.cross(along, was)
        if bend <= 1e-9:
            aheads.append(plane)
            shares.append(0.0)
            continue
        own = sides[k] / bend
        lies = float(np.dot(own, plane))
        bent_now = smooth((bend - STRAIGHT[0]) / ((FOOT_BENT if by_foot else STRAIGHT[1]) - STRAIGHT[0]))
        strong = smooth((bend - STRAIGHT[1]) / (BENT - STRAIGHT[1]))
        if by_hand or by_foot:
            # The hand turns against the forearm as a person turns the forearm, so the plane it gives tells little where
            # the arm is bent: there the arm bends where it bends, from BENT on also to the other side of that plane. So
            # the foot, which turns against the shin as the knee of a person turns once it is bent
            # Within ACROSS[0] across the plane, as on its side: until 16 December 2026 the share went from bent_now to
            # bent_now * strong where the bend crossed the plane, and the plane turned by up to 74 degrees in a frame
            # where neither the bend nor the hand turned by 10, in a sweep of scratch tools; in the recordings of CMU 18
            # frames of the arms lay there. Nearly opposite the plane, the bend goes from it to its own side through a
            # quarter turn whatever the share does, fastest as here, where the share passes 0.5; no frame of CMU lies
            # there with a share between 0.2 and 0.8.
            share = bent_now * (1.0 if lies >= 0.0 else strong + (1.0 - strong) * smooth(1.0 + lies / ACROSS[0]))
            aheads.append(unit(share * own + (1.0 - share) * plane))
            shares.append(share)
            continue
        if lies >= 0.0:
            share = bent_now * max(smooth((lies - ACROSS[0]) / (ACROSS[1] - ACROSS[0])), strong * smooth(lies / ACROSS[0]))
        else:
            own, lies = -own, -lies
            share = bent_now * smooth((lies - ACROSS[0]) / (ACROSS[1] - ACROSS[0])) * (1.0 - strong)
        aheads.append(unit(share * own + (1.0 - share) * plane))
        shares.append(share)
    if sign < 0.0:
        return aheads
    # An arm: where it is nearly straight its plane turns against the upper bone by at most PLANE_RATE degrees a frame,
    # where it is bent by its own share of half a turn more, as fast as the file has it
    angles = [np.arctan2(np.dot(np.cross(wases[k], a), alongs[k]), np.dot(wases[k], a)) for k, a in enumerate(aheads)]
    held = angles[0]
    out = []
    for k in range(count):
        step = (angles[k] - held + np.pi) % (2.0 * np.pi) - np.pi
        most = np.radians(PLANE_RATE) + shares[k] * np.pi
        held = held + max(-most, min(most, step))
        out.append(unit(np.cos(held) * wases[k] + np.sin(held) * np.cross(alongs[k], wases[k])))
    return out


def retarget(scene, bones):
    """The motion of the scene on the bones of the library, one frame every 1 / FPS seconds, see the top of the file.
    A bind pose that stands facing another way than +z, by more than FACING degrees, is turned about up to face it:
    the places of its joints, and how each joint is turned away from its bind pose. Returns the frames, the length of
    the legs of the library by that of the file, how far the soles are about the ground, and that angle in degrees."""
    count = len(bones)
    # the skeleton of the file: that of the mannequin, that of Unreal Engine 5, that of SMPL, that of 100STYLE or that
    # of CMU
    joints, limbs = (MAP_UE5, LIMBS) if 'spine_05' in scene.name else (MAP, LIMBS)
    if 'lfemur' in scene.name:
        joints, limbs = MAP_CMU, LIMBS_CMU
    elif 'Chest4' in scene.name:
        joints, limbs = MAP_100STYLE, LIMBS_100STYLE
    elif 'left_hip' in scene.name:
        joints, limbs = MAP_SMPL, LIMBS_SMPL
    if [b['name'] for b in bones] != [m[0] for m in joints]:
        raise ValueError('bones.json does not have the bones of nbMakeHumanoidBones')
    missing = sorted({n for m in joints for n in (m[1], m[2]) if n is not None and n not in scene.name} |
                     {limb[2] for limb in limbs if limb[2] not in scene.name})
    if missing:
        raise ValueError('the file has no joint named %s' % ', '.join(missing))
    parent = [b['parent'] for b in bones]
    rest_q = [unit(np.array(b['q'], float)) for b in bones]
    identity = np.array([0.0, 0.0, 0.0, 1.0])
    rest_world = [None] * count
    for i in range(count):
        rest_world[i] = identity if parent[i] < 0 else unit(qmul(rest_world[parent[i]], rest_q[i]))
    bind_p, bind_q = scene.world(None)
    joint = [scene.name[m[1]] for m in joints]
    # where the bind pose faces: across the line from the right hip to the left one, on the ground
    if bind_p[joint[6]][1] - bind_p[joint[0]][1] < 0.5 * np.linalg.norm(bind_p[joint[6]] - bind_p[joint[0]]):
        raise ValueError('the bind pose of the file does not stand upright along +y')
    left = bind_p[joint[13]] - bind_p[joint[16]]
    facing = float(np.degrees(np.arctan2(-left[2], left[0])))
    fix = identity
    if abs(facing) > FACING:
        fix = np.array([0.0, np.sin(np.radians(-0.5 * facing)), 0.0, np.cos(np.radians(-0.5 * facing))])
        bind_p = [qrot(fix, v) for v in bind_p]
    # how each bone at rest is turned to meet the bind pose of its joint
    meet = [None] * count
    for i, (_, _, to, mode) in enumerate(joints):
        if mode in ('keep', 'half'):
            meet[i] = identity
        elif mode == 'parent':
            meet[i] = meet[parent[i]]
        else:
            direction = bind_p[scene.name[to]] - bind_p[joint[i]]
            if mode == 'yaw':
                direction = np.array([direction[0], 0.0, direction[2]])
            meet[i] = arc(qrot(rest_world[i], np.array([0.0, 1.0, 0.0])), direction)
    leg = bones[14]['p'][1] + bones[15]['p'][1]
    leg_file = np.linalg.norm(bind_p[joint[14]] - bind_p[joint[13]]) + np.linalg.norm(bind_p[joint[15]] - bind_p[joint[14]])
    scale = leg / leg_file

    by_hand = getattr(scene, 'arms_by_hand', False)
    # The hand an arm takes its plane from, see limb_aheads: where the limb ends at another joint of the file than the
    # one the hand of the figure turns with, the hand as the joint at the end of the limb turns it, one a frame
    planes = [[] if by_hand and limb[3] > 0.0 and scene.name[limb[2]] != joint[limb[1] + 1] else None for limb in limbs]
    poses = []
    for k in range(int(round(scene.duration * FPS)) + 1):
        p, q = scene.world(min(k / FPS, scene.duration))
        turned = [qmul(q[joint[i]], qconj(bind_q[joint[i]])) for i in range(count)]
        ends = [None if plane is None else qmul(q[scene.name[limb[2]]], qconj(bind_q[scene.name[limb[2]]]))
                for limb, plane in zip(limbs, planes)]
        if abs(facing) > FACING:
            p = [qrot(fix, v) for v in p]
            turned = [qmul(qmul(fix, t), qconj(fix)) for t in turned]
            ends = [None if end is None else qmul(qmul(fix, end), qconj(fix)) for end in ends]
        world = [unit(qmul(qmul(turned[i], meet[i]), rest_world[i])) for i in range(count)]
        world[3] = unit(slerp(world[2], world[4], 0.5))
        for limb, plane, end in zip(limbs, planes, ends):
            if plane is not None:
                plane.append(unit(qmul(qmul(end, meet[limb[1] + 1]), rest_world[limb[1] + 1])))
        poses.append((p, world))
    keep = getattr(scene, 'keep_knees', False)
    by_foot = getattr(scene, 'legs_by_foot', False)

    def foot_sign(limb):
        # which way across the foot lies the plane of the knee at rest: its thigh turned forward
        upper, lower = limb[0], limb[1]
        along = qrot(rest_world[upper], np.array([0.0, 1.0, 0.0]))
        across = np.cross(along, qrot(rest_world[lower + 1], np.array([1.0, 0.0, 0.0])))
        return 1.0 if np.dot(across, qrot(rest_world[upper], np.array([0.0, 0.0, 1.0]))) > 0.0 else -1.0
    aheads = [limb_aheads(poses, joint, scene.name, limb, keep and limb[3] < 0.0, by_hand and limb[3] > 0.0,
                          foot_sign(limb) if by_foot and limb[3] < 0.0 else 0.0, plane)
              for limb, plane in zip(limbs, planes)]

    frames = []
    for k, (p, world) in enumerate(poses):
        for (upper, lower, to, sign), ahead in zip(limbs, aheads):
            along = unit(p[joint[lower]] - p[joint[upper]])
            below = unit(p[scene.name[to]] - p[joint[lower]])
            hinge = unit(np.cross(along, ahead[k]))
            world[upper] = from_axes(hinge, along, np.cross(hinge, along))
            # The lower bone turns about the hinge alone. Where the limb is nearly straight and the hinge is that of the
            # rotation of the file, the joint below lies a little out of the plane the hinge bends in: the forearms of a
            # walk of 100STYLE came out turned 1.7 and 2.0 degrees about another axis than that of their elbows, which
            # no hinge follows and nbCheckClip reports, round 246. The bone then points that little beside the file.
            below = unit(below - np.dot(below, hinge) * hinge)
            world[lower] = from_axes(hinge, below, np.cross(hinge, below))
        rotations = [identity] * count
        for i in range(1, count):
            rotations[i] = unit(qmul(qconj(rest_q[i]), qmul(qconj(world[parent[i]]), world[i])))
        frames.append({'time': k / FPS, 'rotations': rotations, 'root_p': p[joint[0]] * scale, 'root_q': world[0]})
    # as high that the soles stand on the ground on average
    lows = [lowest_sole(bones, *pose(bones, f['rotations'], f['root_p'], f['root_q'])) for f in frames]
    for f in frames:
        f['root_p'][1] -= float(np.mean(lows))
    return frames, scale, (min(lows) - np.mean(lows), max(lows) - np.mean(lows)), facing


def ground(frames, bones, span=0.2, loop=False):
    """The lowest corner of a sole on the ground in every keyframe, for a motion without a jump whose height drifts, as
    one taken from a video does: the pelvis goes down by how high that corner is, evened out over span seconds, so a
    jitter of a frame stays out. In a loop, whose last keyframe is its first, the span runs on over the seam, so both go
    down alike and the loop stays closed: evened out up to the ends, they went down 5.7 mm apart in the aggressive stance
    of the demo, and its pelvis dropped that far in one update each time the clip started over (round 228). Returns how
    far the pelvis went down at the least and at the most, in meters."""
    lows = np.array([lowest_sole(bones, *pose(bones, f['rotations'], f['root_p'], f['root_q'])) for f in frames])
    half = int(round(0.5 * span * FPS))
    if loop and len(lows) > 2:
        cycle = len(lows) - 1
        even = np.array([np.mean([lows[(k + j) % cycle] for j in range(-half, half + 1)]) for k in range(cycle)])
        even = np.append(even, even[0])
    else:
        even = np.array([lows[max(k - half, 0):k + half + 1].mean() for k in range(len(lows))])
    for f, drop in zip(frames, even):
        f['root_p'] = np.array(f['root_p'], float)
        f['root_p'][1] -= drop
    return float(even.min()), float(even.max())


def floor(frames, bones, span=0.2, support=None):
    """As ground, but with the lowest point of the whole body on the ground in every keyframe, evened out over span
    seconds: for a motion that lies, kneels or falls, where the soles are not what touches the ground, as the falls and
    getting up of CMU. Averaged over the soles, the slip of 90_17 lay up to 0.38 m into the ground. With support, one
    flag a keyframe for whether the body of the file touches its ground there, a keyframe without goes down as those
    with it before and after, by a line between them: a body in the air, as the slip of 90_17 with both feet thrown up,
    stays in the air instead of being pulled down to the ground. Returns how far the pelvis went down at the least and
    at the most, in meters."""
    lows = np.array([lowest_body(bones, *pose(bones, f['rotations'], f['root_p'], f['root_q'])) for f in frames])
    if support is not None and np.any(support):
        held = np.flatnonzero(support)
        lows = np.interp(np.arange(len(lows)), held, lows[held])
    half = int(round(0.5 * span * FPS))
    even = np.array([lows[max(k - half, 0):k + half + 1].mean() for k in range(len(lows))])
    for f, drop in zip(frames, even):
        f['root_p'] = np.array(f['root_p'], float)
        f['root_p'][1] -= drop
    return float(even.min()), float(even.max())


def mirror(frames, bones):
    """The frames left for right, across the plane x = 0 of the library: every place turned over in x, every rotation in
    y and z, and every bone takes the rotation of the bone of the other side. The rest poses of the bones are mirror
    images of each other, so the bones of the mirrored frames lie where those of the frames lie, mirrored (checked to
    0.0 m on 140_01 of CMU, 15 December 2026)."""
    names = [b['name'] for b in bones]
    other = [names.index(n.replace('left', 'RIGHT').replace('right', 'left').replace('RIGHT', 'right')) for n in names]

    def turned(q):
        return np.array([q[0], -q[1], -q[2], q[3]])
    out = []
    for f in frames:
        g = dict(f)
        g['root_p'] = np.array(f['root_p'], float) * np.array([-1.0, 1.0, 1.0])
        g['root_q'] = turned(f['root_q'])
        g['rotations'] = [turned(f['rotations'][other[i]]) for i in range(len(bones))]
        out.append(g)
    return out


def center(frames, bones, turn):
    """Turn the clip about up by turn radians, toward the left, and move it over the ground so that the middle between
    the ankles is under the origin on average. Returns how far it moved, in meters."""
    spin = np.array([0.0, np.sin(0.5 * turn), 0.0, np.cos(0.5 * turn)])
    for f in frames:
        f['root_p'] = qrot(spin, np.array(f['root_p'], float))
        f['root_q'] = unit(qmul(spin, f['root_q']))
    middle = np.mean([0.5 * (p[LEGS[0][2]] + p[LEGS[1][2]]) for p, _ in
                      (pose(bones, f['rotations'], f['root_p'], f['root_q']) for f in frames)], axis=0)
    for f in frames:
        f['root_p'] = f['root_p'] - np.array([middle[0], 0.0, middle[2]])
    return float(np.hypot(middle[0], middle[2]))


def stands_of(frames, bones, foot, speed, lift, still):
    """For every keyframe but the last whether a foot stands, see gait"""
    corners = []
    for f in frames:
        p, q = pose(bones, f['rotations'], f['root_p'], f['root_q'])
        center, half = np.array(bones[foot]['center']), np.array(bones[foot]['half'])
        corners.append([p[foot] + qrot(q[foot], center + np.array([sx * half[0], sy * half[1], -half[2]]))
                        for sx in (-1.0, 1.0) for sy in (-1.0, 1.0)])
    corners = np.array(corners)
    heights = [float(c[:, 1].min()) for c in corners]
    if not still:
        return [h < min(heights) + lift for h in heights[:-1]]
    stands = []
    for k in range(len(frames) - 1):
        before, after = max(k - 1, 0), min(k + 1, len(frames) - 1)
        moved = (corners[after] - corners[before]) / (frames[after]['time'] - frames[before]['time'])
        slowest = float(np.hypot(moved[:, 0], moved[:, 2]).min())
        stands.append(slowest < STILL[0] * speed and heights[k] < STILL[1])
    return stands


def steady(stands, loop):
    """Whether a foot stands, without the keyframes it does so or does not for no longer than BLINK: a sole that
    slides for a moment as it stands, or stops for one in the air, is no step. In a loop the last keyframe is followed
    by the first, and a row that goes on over that seam counts with all its keyframes: counted in two parts, the two
    last keyframes of a flight of eleven were a moment, the foot stood for 10 instead of 8 keyframes of 19 and lifted
    off at 0.000 s, at the touchdown of the other one."""
    out, n = list(stands), len(stands)
    for want in (True, False):
        # in a loop the rows are counted from a keyframe where one begins, so the seam cuts none in two
        shift = next((k for k in range(n) if out[k] != out[k - 1]), 0) if loop else 0
        out = out[shift:] + out[:shift]
        k = 0
        while k < n:
            if out[k] == want:
                k += 1
                continue
            end = k
            while end < n and out[end] != want:
                end += 1
            inside = (k > 0 and end < n) or (loop and end - k < n)
            if inside and end - k <= BLINK:
                out[k:end] = [want] * (end - k)
            k = end
        out = out[n - shift:] + out[:n - shift]
    return out


def find_cycle(frames, bones, lift=0.02, still=False):
    """One cycle of a gait in a longer motion, for --cycle: the keyframes from a touchdown of the left foot to its next
    one, the pair nearest the middle of the motion, with times from zero. The whole motion where the left foot touches
    down less than twice in it: it is one cycle already."""
    way = np.array(frames[-1]['root_p']) - np.array(frames[0]['root_p'])
    speed = float(np.hypot(way[0], way[2])) / (frames[-1]['time'] - frames[0]['time'])
    stands = steady(stands_of(frames, bones, FEET[0], speed, lift, still), False)
    touch = [k for k in range(1, len(stands)) if stands[k] and not stands[k - 1]]
    if len(touch) < 2:
        return frames, None
    middle = 0.5 * (len(frames) - 1)
    a, b = min(zip(touch, touch[1:]), key=lambda pair: abs(0.5 * (pair[0] + pair[1]) - middle))
    start = frames[a]['time']
    cut = [dict(f, time=f['time'] - start, root_p=np.array(f['root_p'], float)) for f in frames[a:b + 1]]
    return cut, (start, frames[b]['time'])


# With --still a foot stands while a corner of its sole is slower over the ground than this share of the speed of the
# clip and its lowest corner is no higher than this above the ground, in meters. A recorded walk at 1.21 m/s, round 240:
# by the height of the sole one foot stood for 53 % and the other for 75 % of the cycle and touched down 0.33 instead
# of 0.6 s apart, because a swinging sole passes 2 to 4 cm over the ground; by the corner that stands still 60 % each,
# 0.57 and 0.6 s apart. A run at 3 m/s: its soles dip up to 8 cm into the ground and slide at up to 0.43 of its speed
# while they stand; so a foot stands for 0.23 s of 0.67 s and both are in the air for 0.1 s.
STILL = (0.5, 0.03)


def gait(frames, bones, lift=0.02, still=False, blink=False):
    """The speed of a cycle of a gait over the ground, from the way of the pelvis, and when each foot touches down and
    lifts off, in seconds from the first keyframe: a foot stands while the lowest corner of its sole is less than lift
    above where it is lowest in the cycle, or with still while a corner of its sole stands still on the ground, see
    STILL; with blink without the moments of steady. Before close_loop, which takes the way out."""
    way = np.array(frames[-1]['root_p']) - np.array(frames[0]['root_p'])
    speed = float(np.hypot(way[0], way[2])) / (frames[-1]['time'] - frames[0]['time'])
    down, up = [], []
    for foot in FEET:
        stands = stands_of(frames, bones, foot, speed, lift, still)
        if blink:
            stands = steady(stands, True)
        n = len(stands)
        touch = [frames[k]['time'] for k in range(n) if stands[k] and not stands[k - 1]]
        leave = [frames[k]['time'] for k in range(n) if not stands[k] and stands[k - 1]]
        if len(touch) != 1 or len(leave) != 1:
            raise ValueError('a foot does not touch down and lift off once in the cycle: give one cycle with --from and --to')
        down.append(touch[0])
        up.append(leave[0])
    return speed, down, up


def qpow(q, gain):
    """A rotation about the same axis by gain times its angle"""
    q = q if q[3] >= 0.0 else -q
    sine = np.linalg.norm(q[:3])
    if sine < 1e-9:
        return np.array([0.0, 0.0, 0.0, 1.0])
    half = np.arctan2(sine, q[3]) * gain
    axis = q[:3] / sine * np.sin(half)
    return np.array([axis[0], axis[1], axis[2], np.cos(half)])


def mean_rotation(rotations):
    total = np.zeros(4)
    for q in rotations:
        total += q if np.dot(q, rotations[0]) >= 0.0 else -q
    return unit(total)


def close_loop(frames):
    """The last keyframe as the first: what it is off by, each keyframe gives up in proportion to its time, so a clip
    that loops does not jump as it starts over. Returns how far the pelvis was off, in meters."""
    last = len(frames) - 1
    off_p = np.array(frames[last]['root_p']) - np.array(frames[0]['root_p'])
    off_q = qmul(frames[last]['root_q'], qconj(frames[0]['root_q']))
    off = [qmul(a, qconj(b)) for a, b in zip(frames[last]['rotations'], frames[0]['rotations'])]
    for k, f in enumerate(frames):
        share = -k / last
        f['root_p'] = np.array(f['root_p']) + share * off_p
        f['root_q'] = unit(qmul(qpow(off_q, share), f['root_q']))
        f['rotations'] = [unit(qmul(qpow(o, share), r)) for o, r in zip(off, f['rotations'])]
    return float(np.linalg.norm(off_p))


def exaggerate(frames, bones, gain, feet=False):
    """The movement of a clip about its mean pose, gain times as far. The pelvis moves and turns that much more about
    where it is on average, and trunk, head and arms turn that much more in the frame of the figure. The feet stand where
    they stand on average, and the legs reach them from the pelvis, each knee to the side it bends to in the clip; where a
    leg would not reach, the pelvis comes down. For a clip that stands: one whose feet move takes them along as they
    are on average. With feet each foot stands on the ground: its ankle goes down as far as the lowest corner of its sole
    is above the ground on average, for a motion taken from a video whose feet float, and the pelvis as far as the foot
    that floats most, so no leg stretches more than in the file. Returns how far the ankles of the clip were from their
    mean places at most, in meters."""
    count = len(bones)
    parent = [b['parent'] for b in bones]
    rest_q = [unit(np.array(b['q'], float)) for b in bones]
    poses = [pose(bones, f['rotations'], f['root_p'], f['root_q']) for f in frames]
    mean_q = [mean_rotation([q[i] for _, q in poses]) for i in range(count)]
    mean_root = np.mean([f['root_p'] for f in frames], axis=0)
    ankles = {foot: np.mean([p[foot] for p, _ in poses], axis=0) for _, _, foot in LEGS}
    drop = 0.0
    if feet:
        for _, _, foot in LEGS:
            center, half = np.array(bones[foot]['center']), np.array(bones[foot]['half'])
            above = np.mean([min((p[foot] + qrot(mean_q[foot], center + np.array([sx * half[0], sy * half[1], -half[2]])))[1]
                                 for sx in (-1.0, 1.0) for sy in (-1.0, 1.0)) for p, _ in poses])
            ankles[foot] = ankles[foot] - np.array([0.0, above, 0.0])
            drop = max(drop, above)
    moved = max(float(np.linalg.norm(p[foot] - ankles[foot])) for p, _ in poses for _, _, foot in LEGS)
    for f, (p, q) in zip(frames, poses):
        world = [None] * count
        for i in range(LEGS[0][0]):
            world[i] = unit(qmul(qpow(qmul(q[i], qconj(mean_q[i])), gain), mean_q[i]))
        root_p = mean_root + gain * (np.array(f['root_p']) - mean_root) - np.array([0.0, drop, 0.0])
        reach = [np.linalg.norm(bones[shin]['p']) + np.linalg.norm(bones[foot]['p']) for _, shin, foot in LEGS]
        for (thigh, _, foot), length in zip(LEGS, reach):
            to = ankles[foot] - (root_p + qrot(world[0], np.array(bones[thigh]['p'])))
            flat = to[0] * to[0] + to[2] * to[2]
            most = np.sqrt(max((STRETCH * length) ** 2 - flat, 0.0))
            root_p[1] -= max(-to[1] - most, 0.0)
        for (thigh, shin, foot), length in zip(LEGS, reach):
            hip = root_p + qrot(world[0], np.array(bones[thigh]['p']))
            upper, lower = np.linalg.norm(bones[shin]['p']), np.linalg.norm(bones[foot]['p'])
            to = ankles[foot] - hip
            distance = min(np.linalg.norm(to), STRETCH * length)
            axis = unit(to)
            near = (upper * upper - lower * lower + distance * distance) / (2.0 * distance)
            out = np.sqrt(max(upper * upper - near * near, 0.0))
            was = p[foot] - p[thigh]
            side = (p[shin] - p[thigh]) - np.dot(p[shin] - p[thigh], was) / np.dot(was, was) * was
            side = side if np.linalg.norm(side) > 1e-6 else qrot(q[thigh], np.array([0.0, 0.0, 1.0]))
            side = unit(side - np.dot(side, axis) * axis)
            knee = hip + near * axis + out * side
            along, below = unit(knee - hip), unit(hip + distance * axis - knee)
            hinge = unit(np.cross(along, side))
            world[thigh] = from_axes(hinge, along, np.cross(hinge, along))
            across = unit(np.cross(hinge, below))
            world[shin] = from_axes(np.cross(below, across), below, across)
            world[foot] = mean_q[foot]
        rotations = [np.array([0.0, 0.0, 0.0, 1.0])] * count
        for i in range(1, count):
            rotations[i] = unit(qmul(qconj(rest_q[i]), qmul(qconj(world[parent[i]]), world[i])))
        f['rotations'], f['root_p'], f['root_q'] = rotations, root_p, world[0]
    return moved


def write(frames, name, path, source, terms, slow, cycle=None):
    count = len(frames[0]['rotations'])
    out = ['// %s: %d keyframes of %d bones at %g per second, made by tools/mannequin/make_clip.py from %s' % (
        name, len(frames), count, FPS / slow, source)]
    # what the file says about where it comes from and its license
    plain = [term.replace('\u2014', '-').replace('\u00b7', '|').encode('ascii', 'replace').decode() for term in terms]
    out += ['// ' + line for term in plain for line in textwrap.wrap(term, 117)]
    out += ['#define %s_KEYFRAMES %d' % (name.upper(), len(frames)),
        'static const b3Quat %sRotations[%d][%d] = {' % (name, len(frames), count)]
    for f in frames:
        out.append('\t{')
        for i in range(0, count, 2):
            row = ', '.join('{ { %.6ff, %.6ff, %.6ff }, %.6ff }' % tuple(q) for q in f['rotations'][i:i + 2])
            out.append('\t\t' + row + ',')
        out.append('\t},')
    out += ['};', 'static const nbKeyframe %sKeyframes[%d] = {' % (name, len(frames))]
    for k, f in enumerate(frames):
        out.append('\t{ %.6ff, %sRotations[%d],' % (slow * f['time'], name, k))
        out.append('\t  { { %.6ff, %.6ff, %.6ff }, { { %.6ff, %.6ff, %.6ff }, %.6ff } } },' % (*f['root_p'], *f['root_q']))
    out.append('};')
    if cycle:
        speed, down, up = cycle
        out += ['static const nbGaitClipDef %sGait = {' % name,
                '\t{ %sKeyframes, %s_KEYFRAMES, nb_humanoidBoneCount, true, true },' % (name, name.upper()),
                '\t%.6ff,' % (speed / slow),
                '\t{ %.6ff, %.6ff },' % tuple(slow * t for t in down),
                '\t{ %.6ff, %.6ff },' % tuple(slow * t for t in up), '};']
    if os.path.dirname(path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, 'w').write('\n'.join(out) + '\n')


def main():
    once, grounded, cyclic, feet = '--once' in sys.argv, '--ground' in sys.argv, '--gait' in sys.argv, '--feet' in sys.argv
    still, find = '--still' in sys.argv, '--cycle' in sys.argv
    window = {a.split('=')[0]: float(a.split('=')[1]) for a in sys.argv if a.startswith(('--from=', '--to=', '--turn='))}
    turn = np.radians(window.pop('--turn', 0.0))
    said = [a.split('=', 1)[1] for a in sys.argv if a.startswith('--terms=')]
    flags = ('--once', '--ground', '--gait', '--still', '--cycle', '--feet', '--from=', '--to=', '--turn=', '--terms=')
    sys.argv = [a for a in sys.argv if not a.startswith(flags)]
    if len(sys.argv) not in (4, 5, 6):
        sys.exit('make_clip.py [--once] [--ground] [--from=s] [--to=s] [--turn=deg] [--gait] [--still] [--cycle] [--feet] '
                 '[--terms=text] file.glb|file.bvh|file.c3d|file.amc name out.h [gain [slow]]')
    if sys.argv[1].lower().endswith('.c3d'):
        from markers import MarkerScene
        scene = MarkerScene(sys.argv[1])
    elif sys.argv[1].lower().endswith('.amc'):
        from asf_amc import AmcScene, asf_of
        scene = AmcScene(asf_of(sys.argv[1]), sys.argv[1])
    else:
        scene = BvhScene(sys.argv[1]) if sys.argv[1].lower().endswith('.bvh') else Scene(sys.argv[1])
    if window:
        scene = Window(scene, window.get('--from', 0.0), window.get('--to', scene.duration))
    bones = json.load(open(os.path.join(HERE, 'bones.json')))['bones']
    frames, scale, soles, facing = retarget(scene, bones)
    if abs(facing) > FACING:
        print('the bind pose faces %.1f degrees away from +z: turned to it' % facing)
    found = None
    if cyclic and find:
        if grounded:
            ground(frames, bones)
        frames, found = find_cycle(frames, bones, still=still)
        print('the motion is one cycle' if found is None else 'one cycle from %.3f to %.3f s of the motion' % found)
    if window or turn or found:
        print('moved %.1f mm over the ground to stand between its ankles' % (1000.0 * center(frames, bones, turn)))
    cycle = None
    if cyclic:
        if grounded and not find:
            ground(frames, bones)
        cycle = gait(frames, bones, still=still, blink=find)
        print('a cycle of a gait at %.3f m/s: the feet touch down at %.3f and %.3f s and lift off at %.3f and %.3f s' % (
            cycle[0], *cycle[1], *cycle[2]))
    if once:
        print('played once: the last keyframe stays %.1f mm off the first' % (
            1000.0 * float(np.linalg.norm(frames[-1]['root_p'] - frames[0]['root_p']))))
    else:
        print('the last keyframe was %.1f mm off the first, now the loop is closed' % (1000.0 * close_loop(frames)))
    if cyclic:
        # with its way over the ground taken out, the pelvis of a gait is over the origin on average
        mean = np.mean([f['root_p'] for f in frames], axis=0)
        for f in frames:
            f['root_p'] = f['root_p'] - np.array([mean[0], 0.0, mean[2]])
    if grounded and not cyclic:
        print('the lowest sole on the ground in every keyframe: the pelvis went down %.1f to %.1f mm' % tuple(
            1000.0 * d for d in ground(frames, bones, loop=not once)))
    slow = float(sys.argv[5]) if len(sys.argv) == 6 else 1.0
    if len(sys.argv) >= 5:
        gain = float(sys.argv[4])
        moved = exaggerate(frames, bones, gain, feet)
        print('moves %.2f times as far about its mean pose; its ankles were within %.1f mm of where they stand now' % (
            gain, 1000.0 * moved))
    asset = scene.js.get('asset', {})
    terms = [str(asset[key]) for key in ('copyright',) if key in asset]
    terms += ['License: %s' % asset['extras']['license'] for _ in (0,) if 'license' in asset.get('extras', {})]
    write(frames, sys.argv[2], sys.argv[3], os.path.basename(sys.argv[1]), terms + said, slow, cycle)
    print('%d keyframes, %.3f s, legs of the library %.3f of those of the file, soles %.1f to %.1f mm about the ground' % (
        len(frames), slow * frames[-1]['time'], scale, 1000.0 * soles[0], 1000.0 * soles[1]))


if __name__ == '__main__':
    main()
