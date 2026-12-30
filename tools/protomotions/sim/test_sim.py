"""test_sim.py library model.xml: the shared library of nebenan_sim.c against the kinematics of ProtoMotions: figures
are put into random poses with random speeds, read back, and their bodies set beside what ProtoMotions computes from
the same root and joint coordinates; then they hold a pose without gravity, their joints pulled toward it."""
import sys

import numpy as np
import torch

sys.path.insert(0, sys.argv[3])
from nebenan.env import Sim  # noqa: E402
from nebenan.simulator import NebenanSimParams  # noqa: E402
from protomotions.components.pose_lib import (  # noqa: E402
    compute_forward_kinematics_from_transforms,
    extract_kinematic_info,
    extract_transforms_from_qpos,
)

info = extract_kinematic_info(sys.argv[2])
envs = 64
# asked for more worlds than there can be, as on a computer with many cores: one for each figure
sim = Sim(sys.argv[1], envs, worlds=1000, gravity=False)
sim.step()
assert sim.worlds == envs, 'a library before 30 December 2026, it has %d worlds at most' % sim.worlds
print('%d worlds for %d figures' % (sim.worlds, envs))
sim.close()
sim = Sim(sys.argv[1], envs, worlds=4, gravity=False)
print('figures %d, bodies %d, joint coordinates %d, the model has %d' % (envs, sim.bodies, sim.dofs, len(info.dof_names)))
# a network drives a figure only in a world with the substeps it learnt with, see nbFigure_CheckTracker
assert NebenanSimParams().substeps == sim.game_substeps(), 'the training steps in %d substeps, the game in %s' % (
    NebenanSimParams().substeps, sim.game_substeps())
print('a step of a sixtieth of a second has %d substeps, as in the game' % sim.game_substeps())
rng = np.random.default_rng(7)
root_pos = rng.uniform(-3, 3, (envs, 3)).astype(np.float32) + np.array([0, 0, 5], np.float32)
root_rot = rng.normal(size=(envs, 4)).astype(np.float32)
root_rot /= np.linalg.norm(root_rot, axis=1, keepdims=True)
low, high = info.dof_limits_lower.numpy(), info.dof_limits_upper.numpy()
dof_pos = rng.uniform(0.8 * low, 0.8 * high, (envs, sim.dofs)).astype(np.float32)
zero3, zerod = np.zeros((envs, 3), np.float32), np.zeros((envs, sim.dofs), np.float32)
sim.reset(np.arange(envs), root_pos, root_rot, zero3, zero3, dof_pos, zerod)
# ProtoMotions: root, rotation w x y z, joint coordinates, a ball joint as a rotation vector
qpos = torch.from_numpy(np.concatenate([root_pos, root_rot[:, [3, 0, 1, 2]], dof_pos], axis=1))
_, mats = extract_transforms_from_qpos(info, qpos, qpos_is_exp_map_on_3dof_joints=True)
pos, _ = compute_forward_kinematics_from_transforms(info, qpos[:, :3], mats)
print('put into random poses: bodies lie %.2e m beside those of ProtoMotions at most, joint coordinates read back within %.2e' % (
    float(np.abs(sim.body_pos - pos.numpy()).max()), float(np.abs(sim.dof_pos - dof_pos).max())))
# speeds: read back what was set
root_vel = rng.uniform(-1, 1, (envs, 3)).astype(np.float32)
root_spin = rng.uniform(-1, 1, (envs, 3)).astype(np.float32)
dof_vel = rng.uniform(-2, 2, (envs, sim.dofs)).astype(np.float32)
sim.reset(np.arange(envs), root_pos, root_rot, root_vel, root_spin, dof_pos, dof_vel)
print('speeds read back: root %.2e, root spin %.2e, joints %.2e' % (
    float(np.abs(sim.body_vel[:, 0] - root_vel).max()), float(np.abs(sim.body_spin[:, 0] - root_spin).max()),
    float(np.abs(sim.dof_vel - dof_vel).max())))
# without gravity and at rest, the springs pull toward the pose the figures are in: they stay. Well within the ranges
# of the joints: three ranges of a ball joint are a box around the ellipse the library limits it by, and a pose in a
# corner of the box is pushed back into the ellipse.
dof_pos = (0.35 * dof_pos / 0.8).astype(np.float32)
sim.reset(np.arange(envs), root_pos, root_rot, zero3, zero3, dof_pos, zerod)
bones = sim.bodies
sim.set_springs([8.0] * bones, [1.0] * bones, [300.0] * bones, [0.0] * bones)
sim.set_targets(dof_pos)
for _ in range(60):
    sim.step()
print('held for a second without gravity, targets the pose itself: joint coordinates moved %.2e at most, root %.2e m' % (
    float(np.abs(sim.dof_pos - dof_pos).max()), float(np.abs(sim.body_pos[:, 0] - root_pos).max())))
# and toward another pose they go there
other = (0.5 * dof_pos).astype(np.float32)
sim.set_targets(other)
for _ in range(120):
    sim.step()
print('two seconds toward half the angles: joint coordinates within %.3f of the targets at most, %.4f in the mean' % (
    float(np.abs(sim.dof_pos - other).max()), float(np.abs(sim.dof_pos - other).mean())))
# the torque of the springs, read along the coordinates of the joints, pulls toward the targets: from rest, the targets
# a little beside the pose, after a very short step. A hinge pulls along its angle. A ball joint pulls along the offset
# as a whole and not along each of its three numbers, because Box3D sets its spring against the rotational mass of its
# bodies, which differs from axis to axis.
hinges, balls, start = [], [], 0
for body, axes in info.hinge_axes_map.items():
    (hinges if len(axes) == 1 else balls).append(start)
    start += len(axes)
for sign in (1.0, -1.0):
    sim.reset(np.arange(envs), root_pos, root_rot, zero3, zero3, dof_pos, zerod)
    sim.set_targets(dof_pos + sign * 0.05)
    sim.step(seconds=1.0 / 6000.0, substeps=1)
    pull = sim.dof_force * sign
    ball = np.stack([pull[:, s:s + 3] for s in balls], axis=1).sum(axis=2)
    print('targets %+.2f beside the pose: the springs pull toward them at %.1f %% of the hinges and %.1f %% of the ball '
          'joints, a hinge with %.2f N m in the mean' % (sign * 0.05, 100.0 * float((pull[:, hinges] > 0).mean()),
                                                         100.0 * float((ball > 0).mean()), float(pull[:, hinges].mean())))
# a push moves the whole figure
sim.reset(np.arange(envs), root_pos, root_rot, zero3, zero3, dof_pos, zerod)
sim.push(np.arange(envs), root_vel, zero3)
print('pushed: every body takes the velocity within %.2e m/s, forces after a reset %.1f' % (
    float(np.abs(sim.body_vel - root_vel[:, None, :]).max()), float(np.abs(sim.dof_force).max())))
# a hit on one bone acts where it hits as in a game, as a force over the next step: before it the figures have taken
# nothing, after it the bodies together the impulse as momentum, and the step after adds nothing
masses = sim.masses()
bones = rng.integers(0, sim.bodies, envs).astype(np.int32)
impulses = rng.uniform(-80, 80, (envs, 3)).astype(np.float32)
sim.reset(np.arange(envs), root_pos, root_rot, zero3, zero3, dof_pos, zerod)
sim.hit(np.arange(envs), bones, impulses)
before = np.stack([sim.momentum(e) for e in range(envs)])
sim.step(seconds=1.0 / 60.0)
momentum = np.stack([sim.momentum(e) for e in range(envs)])
fastest = np.linalg.norm(sim.body_vel, axis=2).argmax(axis=1)
sim.step(seconds=1.0 / 60.0)
later = np.stack([sim.momentum(e) for e in range(envs)])
print('hit with up to %.0f N s on one bone of a figure of %.1f kg: before the step the figures took %.2e N s, after it '
      'the bodies the impulse as momentum within %.2e N s, the step after added %.2e N s; the bone hit moves fastest in %d '
      'of %d' % (float(np.abs(impulses).max()), float(masses.sum()), float(np.abs(before).max()),
                 float(np.abs(momentum - impulses).max()), float(np.abs(later - momentum).max()),
                 int((fastest == bones).sum()), envs))
# a hit comes in along its impulse as in a game and lands where it meets the surface of the bone, see nbsim_hit: on the
# line through the center of mass of the bone without spots, as every hit came before 14 December 2026, with spots that
# far across it, so that the bone turns from it; either way the angular momentum of the figure about its center of mass
# grows by the lever of the point times the impulse beyond what it does in the same step without the hit, for hits of up
# to 1 N s, under which the bones hardly move in the step (one of 80 N s moves the bone it hits while it acts, and the
# lever with it). A hit pressed before a reset goes.
spots = rng.uniform(-1, 1, (envs, 2)).astype(np.float32)
spots /= np.maximum(1.0, np.linalg.norm(spots, axis=1, keepdims=True))
landed, missing = [], []
sim.reset(np.arange(envs), root_pos, root_rot, zero3, zero3, dof_pos, zerod)
sim.step(seconds=1.0 / 60.0)
turned = np.stack([sim.spin(e)[1] for e in range(envs)])
for use in (None, spots):
    sim.reset(np.arange(envs), root_pos, root_rot, zero3, zero3, dof_pos, zerod)
    centers = np.stack([sim.spin(e)[0] for e in range(envs)])
    small = impulses / 80.0
    points = sim.hit(np.arange(envs), bones, small, use)
    sim.step(seconds=1.0 / 60.0)
    expected = np.cross(points - centers, small)
    got = np.stack([sim.spin(e)[1] for e in range(envs)]) - turned
    landed.append(points)
    missing.append(np.linalg.norm(got - expected, axis=1) / (0.3 * np.linalg.norm(small, axis=1)))
along = impulses / np.linalg.norm(impulses, axis=1, keepdims=True)
lever = np.linalg.norm(np.cross(landed[1] - landed[0], along), axis=1)
sim.reset(np.arange(envs), root_pos, root_rot, zero3, zero3, dof_pos, zerod)
sim.hit(np.arange(envs), bones, impulses, spots)
sim.reset(np.arange(envs), root_pos, root_rot, zero3, zero3, dof_pos, zerod)
sim.step(seconds=1.0 / 60.0)
dropped = np.stack([sim.momentum(e) for e in range(envs)])
print('hits across the bone: the line of the impulse passes its center of mass %.1f cm off in the median, up to %.1f, '
      '%d of %d more than 2 cm; the angular momentum about the center of mass of the figure grows by the lever times '
      'the impulse within %.2f %% of the impulse times 0.3 m (on the line %.2f %%); a hit pressed before a reset '
      'leaves %.2e N s' % (
          100.0 * float(np.median(lever)), 100.0 * float(lever.max()), int((lever > 0.02).sum()), envs,
          100.0 * float(missing[1].max()), 100.0 * float(missing[0].max()), float(np.abs(dropped).max())))
# a force held on a point of one bone, as a pole pushes in a recording of CrowdDNA: without gravity and ground the
# figures take force times time as momentum; half of them get none, and step bit for bit as in a world without the
# force (each case in a world made anew, as Box3D carries what it solved in a step into the next)
sim.close()
forces = rng.uniform(-60, 60, (envs, 3)).astype(np.float32)
points = rng.uniform(-0.15, 0.15, (envs, 3)).astype(np.float32)
pushed = np.arange(0, envs, 2)
steps, seconds = 6, 1.0 / 60.0
runs = []
for with_force in (False, True, False):
    sim = Sim(sys.argv[1], envs, worlds=4, gravity=False)
    sim.reset(np.arange(envs), root_pos, root_rot, zero3, zero3, dof_pos, zerod)
    sim.set_targets(dof_pos)
    if with_force:
        sim.force(pushed, bones[pushed], forces[pushed], points[pushed])
    for _ in range(steps):
        sim.step(seconds=seconds)
    runs.append((np.stack([sim.momentum(e) for e in range(envs)]), sim.body_pos.copy(), sim.body_rot.copy()))
    if with_force:
        sim.force([], [], np.zeros((0, 3)), np.zeros((0, 3)))
    sim.close()
expected = forces[pushed] * steps * seconds
alone = np.setdiff1d(np.arange(envs), pushed)
same = all(np.array_equal(runs[0][k][alone], runs[1][k][alone]) for k in (1, 2))
again = all(np.array_equal(runs[0][k], runs[2][k]) for k in (1, 2))
print('a force held on one bone for %d steps: the pushed figures take it as momentum within %.2e N s of %.1f; the others '
      'step bit for bit as without it: %s (two worlds without it: %s)' % (
          steps, float(np.abs(runs[1][0][pushed] - expected).max()), float(np.abs(expected).max()), same, again))
# after a reset or a push the library gives only the figures it moved anew: every array has to be what a reading of all
# figures gives
sim = Sim(sys.argv[1], envs, worlds=4, gravity=False)
sim.reset(np.arange(envs), root_pos, root_rot, zero3, zero3, dof_pos, zerod)
whole = True
for k in range(steps):
    sim.set_targets(0.1 * np.roll(dof_pos, k, axis=1))
    sim.step(seconds=seconds)
    some = np.arange(k, envs, 7)
    if k % 2 == 0:
        sim.reset(some, root_pos[some], root_rot[some], zero3[some], zero3[some], dof_pos[some], zerod[some])
    else:
        sim.push(some, forces[some] * 0.02, forces[some] * 0.01)
    had = [a.copy() for a in (sim.body_pos, sim.body_rot, sim.body_vel, sim.body_spin, sim.dof_pos, sim.dof_vel)]
    sim.read(0.0)
    now = (sim.body_pos, sim.body_rot, sim.body_vel, sim.body_spin, sim.dof_pos, sim.dof_vel)
    whole = whole and all(np.array_equal(a, b) for a, b in zip(had, now))
print('figures read alone after a reset or a push are those of a reading of all: %s' % whole)
sim.close()
