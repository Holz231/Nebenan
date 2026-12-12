"""to_proto.py model.xml in_dir out_dir: the motions of export_motion.py as motion files of ProtoMotions, made with the
functions of ProtoMotions itself. Run it in the environment of ProtoMotions, from the root of its checkout:
  python <Nebenan>/tools/protomotions/to_proto.py protomotions/data/assets/mjcf/nebenan_humanoid.xml <npz> <motions>
Every .npz of in_dir becomes a .motion of the same name in out_dir. Then ProtoMotions packs them:
  python protomotions/components/motion_lib.py --motion-path <motions> --output-file <motions>.pt --device cpu

A motion file holds, for every frame, where every body is and how fast it goes, worked out by ProtoMotions from the
place of the root and the rotation of every body against its parent (fk_from_transforms_with_velocities), the
coordinates of the joints as ProtoMotions has them for a body like this, the three angles of a ball joint as one
rotation vector and a hinge as its angle (extract_qpos_from_transforms with exp_map), their speeds, and which bodies
touch the ground. A foot touches it where the bank of the library says it stands (export_bank.py): a corner of its sole
is slow against the pelvis and near the ground. ProtoMotions asks that of the origin of the body, slower than 0.15 m/s
and lower than 0.1 m, which fits a skeleton with toes: the origin of this foot is its ankle, 6 cm over the sole, and
moves as the foot rolls from heel to toe, so that a quarter of the frames of a stance in a walk and two thirds in a run
said the foot were in the air, and the reward for matching contacts (contact_match_rew) punished a foot that stood
there. The humanoid of Nebenan has hinges at elbows and knees and ball joints elsewhere, so the file does
not carry the rotations against the parent themselves: the motion library of ProtoMotions takes those to mean that
every joint has three angles. The steps are those of data/scripts/convert_soma23_to_proto.py of ProtoMotions, Apache
License 2.0, for a body whose joints are not all ball joints."""
import glob
import os
import sys
import xml.etree.ElementTree as ET

import numpy as np
import torch

sys.path.insert(0, os.path.join(os.getcwd(), 'data', 'scripts'))
from contact_detection import compute_contact_labels_from_pos_and_vel  # noqa: E402
from protomotions.components.pose_lib import (  # noqa: E402
    compute_angular_velocity,
    extract_kinematic_info,
    extract_qpos_from_transforms,
    fk_from_transforms_with_velocities,
)


# As export_bank.py: a foot stands while a corner of its sole is slower over the ground than this share of the speed of
# the pelvis, or this speed, and its lowest corner is less than this over the ground, which is the height of the lower
# sole in the lowest quarter of the frames within this time; a stand or a flight of no more than BLINK frames is none
STAND_SHARE = 0.5
STAND_SPEED = 0.2
STAND_HEIGHT = 0.04
GROUND_SPAN = 1.0
BLINK = 2
FEET = ('foot_left', 'foot_right')


def sole_corners(model):
    """Per foot the eight corners of its box in the frame of its body, from the model"""
    out = {}
    for body in ET.parse(model).getroot().iter('body'):
        if body.get('name') in FEET:
            box = next(g for g in body.findall('geom') if g.get('type') == 'box')
            center = np.array([float(x) for x in box.get('pos').split()])
            half = np.array([float(x) for x in box.get('size').split()])
            out[body.get('name')] = np.array([center + half * np.array([a, b, c])
                                              for a in (-1.0, 1.0) for b in (-1.0, 1.0) for c in (-1.0, 1.0)])
    return out


def rotate(q, v):
    """v turned by the quaternions q, x y z w"""
    u, w = q[..., :3], q[..., 3:]
    return v + 2.0 * np.cross(u, np.cross(u, v) + w * v)


def steady(stands):
    out, n = list(stands), len(stands)
    for want in (True, False):
        k = 0
        while k < n:
            if out[k] == want:
                k += 1
                continue
            end = k
            while end < n and out[end] != want:
                end += 1
            if k > 0 and end < n and end - k <= BLINK:
                out[k:end] = [want] * (end - k)
            k = end
    return out


def sole_contacts(boxes, names, positions, rotations, fps):
    """Per frame whether the left and the right foot stand, as the bank of the library has it"""
    n = len(positions)
    corners = np.zeros((n, 2, 4, 3))
    for side, foot in enumerate(FEET):
        b = names.index(foot)
        world = positions[:, None, b, :] + rotate(rotations[:, None, b, :], boxes[foot][None, :, :])
        # the sole: the four corners of the box that are the lower ones over the motion
        corners[:, side] = world[:, np.argsort(world[:, :, 2].mean(axis=0))[:4], :]
    lows = corners[:, :, :, 2].min(axis=2)
    lower = lows.min(axis=1)
    span = int(round(GROUND_SPAN * fps))
    ground = np.array([np.percentile(lower[max(k - span, 0):k + span + 1], 25) for k in range(n)])
    root = positions[:, 0, :]
    out = np.zeros((n, 2), dtype=bool)
    for k in range(n):
        before, after = max(k - 1, 0), min(k + 1, n - 1)
        if after == before:
            continue
        dt = (after - before) / fps
        pelvis = float(np.hypot(*(root[after, :2] - root[before, :2]))) / dt
        limit = max(STAND_SHARE * pelvis, STAND_SPEED)
        for side in range(2):
            moved = (corners[after, side] - corners[before, side]) / dt
            out[k, side] = float(np.hypot(moved[:, 0], moved[:, 1]).min()) < limit and lows[k, side] - ground[k] < STAND_HEIGHT
    for side in range(2):
        out[:, side] = steady(list(out[:, side]))
    return out


def convert(path, info, out, boxes):
    data = np.load(path, allow_pickle=False)
    bodies, joints = [str(n) for n in data['bodies']], [str(n) for n in data['joints']]
    if bodies != list(info.body_names) or joints != list(info.dof_names):
        sys.exit('%s was not made for this model: its bodies or joints are others' % path)
    fps = int(data['fps'])
    root = torch.from_numpy(data['root_pos']).to(torch.float32)
    local = torch.from_numpy(data['local_rot']).to(torch.float32)
    motion = fk_from_transforms_with_velocities(
        kinematic_info=info, root_pos=root, joint_rot_mats=local, fps=fps, compute_velocities=True,
        velocity_max_horizon=3)
    qpos = extract_qpos_from_transforms(
        kinematic_info=info, root_pos=root, joint_rot_mats=local, multi_dof_decomposition_method='exp_map')
    motion.dof_pos = qpos[:, 7:]
    # how fast every joint turns: a ball joint as its angular velocity, a hinge as that about its axis
    turns = compute_angular_velocity(batched_robot_rot_mats=local[:, 1:, :, :], fps=fps)
    speeds = []
    for body, axes in info.hinge_axes_map.items():
        turn = turns[:, body - 1, :]
        speeds.append(turn if len(axes) == 3 else (turn * axes[0].to(turn)).sum(dim=-1, keepdim=True))
    motion.dof_vel = torch.cat(speeds, dim=-1)
    motion.rigid_body_contacts = compute_contact_labels_from_pos_and_vel(
        positions=motion.rigid_body_pos, velocity=motion.rigid_body_vel, vel_thres=0.15, height_thresh=0.1
    ).to(torch.bool)
    stands = sole_contacts(boxes, bodies, motion.rigid_body_pos.double().numpy(), motion.rigid_body_rot.double().numpy(), fps)
    for side, foot in enumerate(FEET):
        motion.rigid_body_contacts[:, bodies.index(foot)] = torch.from_numpy(stands[:, side])
    torch.save(motion.to_dict(), out)
    feet = [info.body_names.index(n) for n in ('foot_left', 'foot_right')]
    print('%s: %d frames at %d per second, %d joint coordinates, the feet touch the ground in %.0f and %.0f %% of them'
          % (os.path.basename(out), root.shape[0], fps, motion.dof_pos.shape[1],
             100.0 * float(motion.rigid_body_contacts[:, feet[0]].float().mean()),
             100.0 * float(motion.rigid_body_contacts[:, feet[1]].float().mean())))


def main():
    if len(sys.argv) != 4:
        sys.exit('to_proto.py model.xml in_dir out_dir, from the root of a checkout of ProtoMotions')
    info = extract_kinematic_info(sys.argv[1])
    boxes = sole_corners(sys.argv[1])
    os.makedirs(sys.argv[3], exist_ok=True)
    paths = sorted(glob.glob(os.path.join(sys.argv[2], '*.npz')))
    for path in paths:
        convert(path, info, os.path.join(sys.argv[3], os.path.splitext(os.path.basename(path))[0] + '.motion'), boxes)
    print('%d motions written' % len(paths))


if __name__ == '__main__':
    main()
