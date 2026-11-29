"""make_clip.py file.glb name out.h: the first animation of a glTF binary as a clip for the humanoid of the library,
nbMakeHumanoidBones, as C tables to give to nbFigureDef::clips or nbFigure_PlayClip. The bones of the library come from
bones.json, written by dump_bones.c. The file must have the joints named in MAP, those of the rig of Quaternius that the
mannequin of this directory has, bound in a T-pose facing +z with +y up. Reads the file only, runs nothing from it.

Each bone turns as its joint turns away from the bind pose of the file. The trunk, the head and the feet take the bind
pose for the rest pose of the library; arms and legs point as those of the file do, and since elbows and knees of the
library bend about one axis, upper and lower bone turn about themselves so that this axis lies across the plane they bend
in. The pelvis moves as that of the file, sideways and ahead scaled by the lengths of the legs, and as high that the
soles stand on the ground on average. Run with python3 -I, needs numpy."""
import json
import os
import sys
import textwrap

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from glb import Glb  # noqa: E402

FPS = 30
# A limb counts as bent from this sine of the angle between its two bones, and by its bend alone from the second; nearer
# to straight the plane it bends in is that of the rotation of the file
STRAIGHT = (0.09, 0.26)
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
FEET = (15, 18)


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


def retarget(scene, bones):
    count = len(bones)
    if [b['name'] for b in bones] != [m[0] for m in MAP]:
        raise ValueError('bones.json does not have the bones of nbMakeHumanoidBones')
    parent = [b['parent'] for b in bones]
    rest_q = [unit(np.array(b['q'], float)) for b in bones]
    identity = np.array([0.0, 0.0, 0.0, 1.0])
    rest_world = [None] * count
    for i in range(count):
        rest_world[i] = identity if parent[i] < 0 else unit(qmul(rest_world[parent[i]], rest_q[i]))
    bind_p, bind_q = scene.world(None)
    joint = [scene.name[m[1]] for m in MAP]
    # how each bone at rest is turned to meet the bind pose of its joint
    meet = [None] * count
    for i, (_, _, to, mode) in enumerate(MAP):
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
    leg_file = (np.linalg.norm(bind_p[scene.name['calf_l']] - bind_p[scene.name['thigh_l']]) +
                np.linalg.norm(bind_p[scene.name['foot_l']] - bind_p[scene.name['calf_l']]))
    scale = leg / leg_file

    frames = []
    for k in range(int(round(scene.duration * FPS)) + 1):
        p, q = scene.world(min(k / FPS, scene.duration))
        world = [unit(qmul(qmul(qmul(q[joint[i]], qconj(bind_q[joint[i]])), meet[i]), rest_world[i])) for i in range(count)]
        world[3] = unit(slerp(world[2], world[4], 0.5))
        for upper, lower, to, sign in LIMBS:
            along = unit(p[joint[lower]] - p[joint[upper]])
            below = unit(p[scene.name[to]] - p[joint[lower]])
            side = sign * (below - np.dot(below, along) * along)
            bend = np.linalg.norm(side)
            was = qrot(world[upper], np.array([0.0, 0.0, 1.0]))
            was = unit(was - np.dot(was, along) * along)
            share = min(1.0, max(0.0, (bend - STRAIGHT[0]) / (STRAIGHT[1] - STRAIGHT[0])))
            share = share * share * (3.0 - 2.0 * share)
            ahead = unit(share * side / max(bend, 1e-9) + (1.0 - share) * was)
            hinge = unit(np.cross(along, ahead))
            world[upper] = from_axes(hinge, along, np.cross(hinge, along))
            across = unit(np.cross(hinge, below))
            world[lower] = from_axes(np.cross(below, across), below, across)
        rotations = [identity] * count
        for i in range(1, count):
            rotations[i] = unit(qmul(qconj(rest_q[i]), qmul(qconj(world[parent[i]]), world[i])))
        frames.append({'time': k / FPS, 'rotations': rotations, 'root_p': p[joint[0]] * scale, 'root_q': world[0]})
    # as high that the soles stand on the ground on average
    lows = [lowest_sole(bones, *pose(bones, f['rotations'], f['root_p'], f['root_q'])) for f in frames]
    for f in frames:
        f['root_p'][1] -= float(np.mean(lows))
    return frames, scale, (min(lows) - np.mean(lows), max(lows) - np.mean(lows))


def write(frames, name, path, source, terms):
    count = len(frames[0]['rotations'])
    out = ['// %s: %d keyframes of %d bones at %d per second, made by tools/mannequin/make_clip.py from %s' % (
        name, len(frames), count, FPS, source)]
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
        out.append('\t{ %.6ff, %sRotations[%d],' % (f['time'], name, k))
        out.append('\t  { { %.6ff, %.6ff, %.6ff }, { { %.6ff, %.6ff, %.6ff }, %.6ff } } },' % (*f['root_p'], *f['root_q']))
    out.append('};')
    open(path, 'w').write('\n'.join(out) + '\n')


def main():
    if len(sys.argv) != 4:
        sys.exit('make_clip.py file.glb name out.h')
    scene = Scene(sys.argv[1])
    bones = json.load(open(os.path.join(HERE, 'bones.json')))['bones']
    frames, scale, soles = retarget(scene, bones)
    asset = scene.js.get('asset', {})
    terms = [str(asset[key]) for key in ('copyright',) if key in asset]
    terms += ['License: %s' % asset['extras']['license'] for _ in (0,) if 'license' in asset.get('extras', {})]
    write(frames, sys.argv[2], sys.argv[3], os.path.basename(sys.argv[1]), terms)
    print('%d keyframes, %.3f s, legs of the library %.3f of those of the file, soles %.1f to %.1f mm about the ground' % (
        len(frames), scene.duration, scale, 1000.0 * soles[0], 1000.0 * soles[1]))


main()
