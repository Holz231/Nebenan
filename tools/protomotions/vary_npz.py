"""vary_npz.py [--mirror] [--piece=s] [--overlap=s] model.xml in_dir out_dir: the motions of export_motion.py,
export_100style.py and export_gait.py mirrored and cut into pieces, for Training 6 (F103 B1 and B3). Every .npz of
in_dir goes to out_dir as it is, and with --mirror also mirrored left for right, as NAME_mirror.npz; with --piece each
of these is cut into pieces of that many seconds, NAME_p00.npz and on, one after the other overlapping by --overlap
seconds (default 1), the last ending where the motion ends. A motion no longer than a piece stays whole. Reads the
files only, runs nothing from them; run with python3 -I, needs numpy.

Mirrored: the figure is built the same on both sides, mirrored across the plane y = 0 of the model (x ahead, y left,
z up): the bones of the left side lie where those of the right lie with y turned over, their rest rotations are the
mirrored ones, and so are the ranges of their joints. The mirror M turns y over; a place p becomes M p, and a rotation
R, of the root in the world and of every body against its parent in its frame (local_rot), becomes M R M, a proper
rotation again, with the bodies of the left side and the right side swapped. For the angles of the hinges that is: a
hinge about x or z turns the other way, one about y the same, again with left and right swapped; a quaternion x y z w
becomes -x y -z w. Every field is mirrored that way, and past, the most each hinge lies past its range, is worked out
again from the angles and the ranges of model.xml, for a piece over that piece.

Cut: ProtoMotions weights whole motions by how well the network holds them (MotionWeightsRulesConfig); in pieces of
about 10 s the weight falls on the hard parts, the changes where the figure falls, not on all of a long motion. The
mirror doubles the motions turning left as much as right and gives each style the other side, which 100STYLE allows
under CC BY 4.0 with the authors named, see README.md."""
import glob
import os
import sys
import xml.etree.ElementTree as ET

import numpy as np

MIRROR = np.diag([1.0, -1.0, 1.0])


def ranges(model):
    """The range of every hinge of model.xml, by its name"""
    return {j.get('name'): [float(x) for x in j.get('range').split()] for j in ET.parse(model).iter('joint')
            if j.get('range') is not None}


def other(name):
    """The name of the bone or hinge on the other side, the same for one in the middle"""
    for a, b in (('_left', '_right'), ('_right', '_left')):
        if a in name:
            return name.replace(a, b)
    return name


def mirrored(d):
    bodies, joints = [str(n) for n in d['bodies']], [str(n) for n in d['joints']]
    swap_bodies = [bodies.index(other(n)) for n in bodies]
    swap_joints = [joints.index(other(n)) for n in joints]
    sign = np.array([1.0 if n.endswith('_y') or not (n.endswith('_x') or n.endswith('_z')) else -1.0 for n in joints])
    out = dict(d)
    out['root_pos'] = d['root_pos'] @ MIRROR
    q = d['root_quat']
    out['root_quat'] = np.stack([-q[:, 0], q[:, 1], -q[:, 2], q[:, 3]], axis=1)
    out['local_rot'] = MIRROR @ d['local_rot'][:, swap_bodies] @ MIRROR
    qpos = d['qpos']
    root = qpos[:, :7]
    out['qpos'] = np.concatenate([root[:, 0:1], -root[:, 1:2], root[:, 2:3], root[:, 3:4], -root[:, 4:5], root[:, 5:6],
                                  -root[:, 6:7], qpos[:, 7:][:, swap_joints] * sign], axis=1)
    return out


def past(d, limits):
    joints = [str(n) for n in d['joints']]
    low = np.array([limits[n][0] for n in joints])
    high = np.array([limits[n][1] for n in joints])
    angles = d['qpos'][:, 7:]
    return np.maximum(np.maximum(low - angles, angles - high), 0.0).max(axis=0)


def pieces(d, piece, overlap):
    frames = d['root_pos'].shape[0]
    fps = int(d['fps'])
    length, stride = int(round(piece * fps)), int(round((piece - overlap) * fps))
    if piece <= 0.0 or frames <= length:
        return [d]
    starts = list(range(0, frames - length, stride)) + [frames - length]
    out = []
    for start in starts:
        cut = dict(d)
        for key in ('root_pos', 'root_quat', 'local_rot', 'qpos'):
            cut[key] = d[key][start:start + length]
        out.append(cut)
    return out


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    flags = dict(a[2:].split('=', 1) if '=' in a else (a[2:], '1') for a in sys.argv[1:] if a.startswith('--'))
    if len(args) != 3 or set(flags) - {'mirror', 'piece', 'overlap'}:
        sys.exit('vary_npz.py [--mirror] [--piece=s] [--overlap=s] model.xml in_dir out_dir')
    limits = ranges(args[0])
    piece, overlap = float(flags.get('piece', 0)), float(flags.get('overlap', 1))
    if piece > 0.0 and not 0.0 <= overlap < piece:
        sys.exit('--overlap must be at least 0 and shorter than a piece')
    os.makedirs(args[2], exist_ok=True)
    paths = sorted(glob.glob(os.path.join(args[1], '*.npz')))
    written, seconds = 0, 0.0
    for path in paths:
        with np.load(path, allow_pickle=False) as f:
            d = {k: f[k] for k in f.files}
        name = os.path.splitext(os.path.basename(path))[0]
        sides = [(name, d)] + ([(name + '_mirror', mirrored(d))] if 'mirror' in flags else [])
        for side, motion in sides:
            parts = pieces(motion, piece, overlap)
            for k, part in enumerate(parts):
                part = dict(part, past=past(part, limits))
                out = side + ('_p%02d' % k if len(parts) > 1 else '') + '.npz'
                np.savez_compressed(os.path.join(args[2], out), **part)
                written += 1
                seconds += part['root_pos'].shape[0] / float(part['fps'])
    print('%d motions in, %d out, %.0f s' % (len(paths), written, seconds))


if __name__ == '__main__':
    main()
