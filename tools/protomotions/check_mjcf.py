"""check_mjcf.py packages model.xml bones.json: loads the model of export_mjcf.c with MuJoCo and sets it against the
bones of the library, tools/mannequin/bones.json: the count of bodies, joints and motors, the mass, where every body
stands at rest with the root as high as the model has it, how low the feet reach, and whether it stays whole when it
is let go. packages is a directory MuJoCo is installed in, pip install --target, or one that is not there for the
MuJoCo of the system. Run with python3 -I, needs mujoco and numpy."""
import json
import sys

sys.path.insert(0, sys.argv[1])
import mujoco  # noqa: E402
import numpy as np  # noqa: E402

m = mujoco.MjModel.from_xml_path(sys.argv[2])
d = mujoco.MjData(m)
mujoco.mj_forward(m, d)
js = json.load(open(sys.argv[3]))
bones = js['bones']
print('bodies %d, joints %d, hinges %d, motors %d, degrees of freedom %d, mass %.3f kg' % (
    m.nbody - 1, m.njnt, m.njnt - 1, m.nu, m.nv, float(np.sum(m.body_mass))))


def qmul(a, b):
    av, bv = np.array(a[:3]), np.array(b[:3])
    return list(a[3] * bv + b[3] * av + np.cross(av, bv)) + [a[3] * b[3] - float(np.dot(av, bv))]


def qrot(q, v):
    qv = np.array(q[:3])
    return np.array(v) + 2.0 * np.cross(qv, np.cross(qv, v) + q[3] * np.array(v))


# the bones of the library at rest, y up and z ahead, the root at its height
world_p, world_q = [], []
for b in bones:
    if b['parent'] < 0:
        world_p.append(np.array([0.0, float(d.xpos[1][2]), 0.0]))
        world_q.append([0.0, 0.0, 0.0, 1.0])
    else:
        world_p.append(world_p[b['parent']] + qrot(world_q[b['parent']], b['p']))
        world_q.append(qmul(world_q[b['parent']], b['q']))
worst = 0.0
for i, b in enumerate(bones):
    at = d.xpos[mujoco.mj_name2id(m, mujoco.mjtObj.mjOBJ_BODY, b['name'].replace(' ', '_'))]
    want = np.array([world_p[i][2], world_p[i][0], world_p[i][1]])
    worst = max(worst, float(np.linalg.norm(at - want)))
print('bodies at rest lie %.2e m from the bones of the library at most' % worst)
low = min(float(d.geom_xpos[g][2] - m.geom_rbound[g]) for g in range(m.ngeom))
feet = [mujoco.mj_name2id(m, mujoco.mjtObj.mjOBJ_GEOM, n) for n in ('foot_left', 'foot_right')]
for g in feet:
    corners = [d.geom_xpos[g] + d.geom_xmat[g].reshape(3, 3) @ (m.geom_size[g] * np.array([sx, sy, sz]))
               for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
    print('%s: its box reaches from %.4f to %.4f m over the ground, %.3f m ahead to %.3f m behind its ankle' % (
        mujoco.mj_id2name(m, mujoco.mjtObj.mjOBJ_GEOM, g), min(c[2] for c in corners), max(c[2] for c in corners),
        max(c[0] for c in corners) - d.xpos[m.geom_bodyid[g]][0],
        d.xpos[m.geom_bodyid[g]][0] - min(c[0] for c in corners)))
ranges = [(mujoco.mj_id2name(m, mujoco.mjtObj.mjOBJ_JOINT, j), m.jnt_range[j]) for j in range(1, m.njnt)]
bad = [n for n, r in ranges if not r[0] < r[1]]
print('ranges: %d joints, %d without a range that opens; knees %s, elbows %s degrees' % (
    len(ranges), len(bad), np.degrees(dict(ranges)['shin_left']).round(1),
    np.degrees(dict(ranges)['forearm_left']).round(1)))
# let go over a plane it does not have: it falls freely, and nothing may fly apart
for _ in range(500):
    mujoco.mj_step(m, d)
print('after %.2f s of free fall: root at %.3f m, the fastest joint turns %.3f rad/s, all numbers finite: %s' % (
    d.time, d.qpos[2], float(np.max(np.abs(d.qvel[6:]))), bool(np.all(np.isfinite(d.qpos)))))
