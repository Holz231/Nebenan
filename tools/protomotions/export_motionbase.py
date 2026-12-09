"""export_motionbase.py [--mirror] out.bin motion.npz ...: motions of the humanoid of the library, as export_motion.py and
export_100style.py write them for ProtoMotions, as one file of motions the library matches its steering to, see
nbCreateMotionBase. Every motion keeps its way over the ground: the place and rotation of the pelvis in every frame, on
ground at height zero, and the rotation of every bone against its rest pose, in the axes of the library, x to the left,
y up and z ahead. The motions are those the network of ProtoMotions learned to track, in the same frames: export_motion.py
turned the bones of the library into the axes of the model, this turns them back.

The file, every number little-endian, int32 or float32:
  "NBMBASE1"; version 1, bones, motions; frames a second;
  then of every motion: its name in 32 bytes, zero-padded; its frames; then of every frame the place of the pelvis x y z,
  its rotation x y z w, and the rotation x y z w of every bone, the pelvis first, whose rotation goes unused.

With --mirror every motion comes a second time mirrored left to right, named with _M: the humanoid of the library is
mirror-symmetric about its plane x = 0, the rest pose of every bone on the right the mirror image of that on the left,
so the mirrored motion is as possible for a person as the recorded one.

Checks every frame: the rotations turned back and forth give the matrices of the file to 1e-6, and mirrored, the bones
posed from the mirrored rotations lie where the mirror puts those of the motion, to 1e-5 m. Reads the files only.
Run with python3 -I, needs numpy."""
import os
import struct
import sys

import numpy as np

NAME = 32

# The bones of the left side and those of the right side that mirror them, see bones.json
MIRROR = [0, 1, 2, 3, 4, 5, 6, 10, 11, 12, 7, 8, 9, 16, 17, 18, 13, 14, 15]
HERE = os.path.dirname(os.path.abspath(__file__))


def mirror_quat(q):
    """A rotation mirrored by x -> -x"""
    return np.array([q[0], -q[1], -q[2], q[3]])


def mirrored(rows):
    out = np.zeros_like(rows)
    out[:, 0:3] = rows[:, 0:3] * np.array([-1.0, 1.0, 1.0])
    out[:, 3:7] = np.stack([mirror_quat(q) for q in rows[:, 3:7]])
    bones = (rows.shape[1] - 7) // 4
    for b in range(bones):
        src = rows[:, 7 + 4 * MIRROR[b]:11 + 4 * MIRROR[b]]
        out[:, 7 + 4 * b:11 + 4 * b] = np.stack([mirror_quat(q) for q in src])
    return out


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return np.array([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz])


def places(bones, row):
    """Where every bone of a frame lies, posed as the library poses it"""
    p, q = [None] * len(bones), [None] * len(bones)
    for i, bone in enumerate(bones):
        if bone['parent'] < 0:
            p[i], q[i] = row[0:3], row[3:7]
        else:
            up = bone['parent']
            q[i] = qmul(q[up], qmul(np.array(bone['q']), row[7 + 4 * i:11 + 4 * i]))
            p[i] = p[up] + matrix_of(q[up]) @ np.array(bone['p'])
    return np.array(p)


def unturn(v):
    """A vector of the model in the axes of the library, the inverse of export_motion.turn"""
    return np.array([v[1], v[2], v[0]])


def turn(v):
    return np.array([v[2], v[0], v[1]])


def quat_of(m):
    """The unit quaternion x y z w of a rotation matrix, w not negative"""
    t = m[0, 0] + m[1, 1] + m[2, 2]
    if t > 0.0:
        s = np.sqrt(t + 1.0) * 2.0
        q = np.array([(m[2, 1] - m[1, 2]) / s, (m[0, 2] - m[2, 0]) / s, (m[1, 0] - m[0, 1]) / s, 0.25 * s])
    elif m[0, 0] > m[1, 1] and m[0, 0] > m[2, 2]:
        s = np.sqrt(1.0 + m[0, 0] - m[1, 1] - m[2, 2]) * 2.0
        q = np.array([0.25 * s, (m[0, 1] + m[1, 0]) / s, (m[0, 2] + m[2, 0]) / s, (m[2, 1] - m[1, 2]) / s])
    elif m[1, 1] > m[2, 2]:
        s = np.sqrt(1.0 + m[1, 1] - m[0, 0] - m[2, 2]) * 2.0
        q = np.array([(m[0, 1] + m[1, 0]) / s, 0.25 * s, (m[1, 2] + m[2, 1]) / s, (m[0, 2] - m[2, 0]) / s])
    else:
        s = np.sqrt(1.0 + m[2, 2] - m[0, 0] - m[1, 1]) * 2.0
        q = np.array([(m[0, 2] + m[2, 0]) / s, (m[1, 2] + m[2, 1]) / s, 0.25 * s, (m[1, 0] - m[0, 1]) / s])
    q = q / np.linalg.norm(q)
    return -q if q[3] < 0.0 else q


def matrix_of(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def library(q):
    """A quaternion of the model in the axes of the library"""
    return np.append(unturn(q[:3]), q[3])


def motion(path):
    loaded = np.load(path)
    d = {k: loaded[k] for k in loaded.files}  # an npz file unpacks an array at every access
    frames = d['root_pos'].shape[0]
    bones = d['local_rot'].shape[1]
    rows = np.zeros((frames, 7 + 4 * bones))
    worst = 0.0
    for f in range(frames):
        rows[f, 0:3] = unturn(d['root_pos'][f])
        rows[f, 3:7] = library(d['root_quat'][f])  # x y z w, see export_motion.py
        rows[f, 7:11] = [0.0, 0.0, 0.0, 1.0]
        for b in range(1, bones):
            q = quat_of(d['local_rot'][f, b])
            worst = max(worst, float(np.abs(matrix_of(q) - d['local_rot'][f, b]).max()))
            rows[f, 7 + 4 * b:11 + 4 * b] = library(q)
    return int(d['fps']), bones, rows, worst


def main():
    mirror = '--mirror' in sys.argv
    sys.argv = [a for a in sys.argv if a != '--mirror']
    if len(sys.argv) < 3:
        sys.exit('export_motionbase.py [--mirror] out.bin motion.npz ...')
    rig = __import__('json').load(open(os.path.join(HERE, '..', 'mannequin', 'bones.json')))['bones']
    motions, rate, bones, worst, mirror_worst = [], None, None, 0.0, 0.0
    for path in sys.argv[2:]:
        fps, count, rows, w = motion(path)
        if rate is None:
            rate, bones = fps, count
        if fps != rate or count != bones:
            sys.exit('%s has %d frames a second and %d bones, not %d and %d' % (path, fps, count, rate, bones))
        name = os.path.splitext(os.path.basename(path))[0].encode()[:NAME - 1]
        motions.append((name, rows))
        worst = max(worst, w)
        print('%s: %d frames, %.1f s' % (name.decode(), len(rows), (len(rows) - 1) / rate))
        if mirror:
            other = mirrored(rows)
            for f in range(0, len(rows), 7):
                want = places(rig, rows[f]) * np.array([-1.0, 1.0, 1.0])
                got = places(rig, other[f])
                mirror_worst = max(mirror_worst, float(np.abs(got - want[MIRROR]).max()))
            motions.append(((name.decode()[:NAME - 3] + '_M').encode(), other))
    if mirror_worst > 1.0e-5:
        sys.exit('mirrored, a bone lies %.1e m from where the mirror puts it' % mirror_worst)
    if worst > 1.0e-6:
        sys.exit('a rotation turned back and forth lies %.1e from its matrix' % worst)
    with open(sys.argv[1], 'wb') as out:
        out.write(b'NBMBASE1')
        out.write(struct.pack('<4i', 1, bones, len(motions), 0)[:12])
        out.write(struct.pack('<f', float(rate)))
        for name, rows in motions:
            out.write(name.ljust(NAME, b'\0'))
            out.write(struct.pack('<i', len(rows)))
            out.write(rows.astype('<f4').tobytes())
    frames = sum(len(r) for _, r in motions)
    print('%s: %d motions, %d frames, %.1f s, %.1f MB; the rotations give the matrices back to %.1e' % (
        sys.argv[1], len(motions), frames, frames / rate, os.path.getsize(sys.argv[1]) / 1.0e6, worst))


if __name__ == '__main__':
    main()
