"""export_gait.py [--jobs=n] model.xml in_dir out_dir: the motions of the gait of the library, as sim/gait_check.c records them
(NBMOTION, every bone in the world at 60 frames a second), as motions for to_proto.py, in the format export_motion.py
writes for a BVH file: at 30 frames a second, the place and rotation of the root, and the rotation of every body
against its parent with the rest pose of the library taken out, in the axes of the model, x ahead and z up. Every .bin
of in_dir becomes a .npz of the same name in out_dir; then to_proto.py makes motion files of ProtoMotions of them, as
for 100STYLE, see README.md. Checks every frame: the bones posed again from what is written lie where the file has
them. With --jobs, that many motions at once. Run with python3 -I, needs numpy."""
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import export_motion as em  # noqa: E402

mc = em.mc
BODY = 13

# How far a bone posed again from the rotations may lie from where the file has it. Box3D turns a kinematic body by its
# angular velocity over a step, which does not reach a rotation of tens of degrees exactly: the library turns the pelvis
# of a steered humanoid by up to 45 degrees in one step as it goes from walking ahead to walking back, and in that step
# the thighs lie up to 4 cm off. Such frames are let through, a few in a thousand.
OFF = 0.01


def read(path):
    data = open(path, 'rb').read()
    if data[:8] != b'NBMOTION':
        sys.exit('%s is no motion of gait_check.c' % path)
    _, bones, frames = np.frombuffer(data[8:20], dtype=np.int32)
    rate, ground = np.frombuffer(data[20:28], dtype=np.float32)
    raw = np.frombuffer(data[28:], dtype=np.float32).reshape(int(frames), int(bones), BODY).astype(np.float64)
    return raw, float(rate), float(ground)


def conjugate(q):
    return np.array([-q[0], -q[1], -q[2], q[3]])


def convert(path, bones, bodies, out):
    raw, rate, ground = read(path)
    every = int(round(rate / mc.FPS))
    if abs(rate - every * mc.FPS) > 1.0e-3:
        sys.exit('%s has %g frames a second, not a multiple of %d' % (path, rate, mc.FPS))
    raw = raw[::every]
    names = [b['name'].replace(' ', '_') for b in bones]
    hinges = [h for _, hs in bodies for h in hs]
    root_pos, root_quat, local, qpos = [], [], [], []
    farthest, off = 0.0, 0
    for frame in raw:
        world = [mc.unit(frame[i, 3:7]) for i in range(len(bones))]
        places = [frame[i, 0:3] for i in range(len(bones))]
        rotations = [np.array([0.0, 0.0, 0.0, 1.0])]
        for i, bone in enumerate(bones[1:], start=1):
            rest = mc.qmul(world[bone['parent']], np.array(bone['q']))
            rotations.append(mc.unit(mc.qmul(conjugate(rest), world[i])))
        p, _ = mc.pose(bones, rotations, places[0] - np.array([0.0, ground, 0.0]), world[0])
        gap = max(float(np.linalg.norm(p[i] + np.array([0.0, ground, 0.0]) - places[i])) for i in range(len(bones)))
        farthest = max(farthest, gap)
        off += gap > OFF
        rp = em.turn(places[0] - np.array([0.0, ground, 0.0]))
        rq = np.append(em.turn(world[0][:3]), world[0][3])
        matrices = [em.matrix(rq)] + [em.matrix(np.append(em.turn(r[:3]), r[3])) for r in rotations[1:]]
        row = list(rp) + [rq[3], rq[0], rq[1], rq[2]]
        for rotation, (_, hs) in zip(matrices[1:], bodies[1:]):
            row += em.angles(rotation, hs) if hs else []
        root_pos.append(rp)
        root_quat.append(rq)
        local.append(matrices)
        qpos.append(row)
    qpos = np.array(qpos)
    low, high = np.array([h[2][0] for h in hinges]), np.array([h[2][1] for h in hinges])
    past = np.maximum(np.maximum(low - qpos[:, 7:], qpos[:, 7:] - high), 0.0).max(axis=0)
    np.savez_compressed(out, fps=mc.FPS, bodies=np.array(names), joints=np.array([h[0] for h in hinges]),
                        root_pos=np.array(root_pos), root_quat=np.array(root_quat), local_rot=np.array(local),
                        qpos=qpos, past=past)
    worst = int(np.argmax(past))
    print('%s: %d frames at %d per second, %.1f s; posed again the bones lie %.1e m beside the file at most, more than '
          '%g m in %d frames; the most past its range %s by %.1f degrees' % (
              os.path.basename(out), len(raw), mc.FPS, (len(raw) - 1) / mc.FPS, farthest, OFF, off, hinges[worst][0],
              float(np.degrees(past[worst]))))
    return off, len(raw)


def one(job):
    return convert(*job)


def main():
    jobs = int(next((a.split('=')[1] for a in sys.argv if a.startswith('--jobs=')), '1'))
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) != 3:
        sys.exit('export_gait.py [--jobs=n] model.xml in_dir out_dir')
    bones = __import__('json').load(open(os.path.join(HERE, '..', 'mannequin', 'bones.json')))['bones']
    bodies = em.model_joints(args[0])
    if [b[0] for b in bodies] != [b['name'].replace(' ', '_') for b in bones]:
        sys.exit('the model does not have the bodies of bones.json in their order')
    os.makedirs(args[2], exist_ok=True)
    paths = sorted(p for p in os.listdir(args[1]) if p.endswith('.bin'))
    work = [(os.path.join(args[1], name), bones, bodies, os.path.join(args[2], os.path.splitext(name)[0] + '.npz'))
            for name in paths]
    off, frames = 0, 0
    with ProcessPoolExecutor(max_workers=max(1, jobs)) as pool:
        for o, f in pool.map(one, work):
            off, frames = off + o, frames + f
    print('%d motions, %d frames, the bones posed again more than %g m beside the files in %d' % (
        len(paths), frames, OFF, off))
    if off > 0.005 * frames:
        sys.exit('the rotations do not give the bones back')


if __name__ == '__main__':
    main()
