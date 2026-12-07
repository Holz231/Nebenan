"""to_proto.py model.xml in_dir out_dir: the motions of export_motion.py as motion files of ProtoMotions, made with the
functions of ProtoMotions itself. Run it in the environment of ProtoMotions, from the root of its checkout:
  python <Nebenan>/tools/protomotions/to_proto.py protomotions/data/assets/mjcf/nebenan_humanoid.xml <npz> <motions>
Every .npz of in_dir becomes a .motion of the same name in out_dir. Then ProtoMotions packs them:
  python protomotions/components/motion_lib.py --motion-path <motions> --output-file <motions>.pt --device cpu

A motion file holds, for every frame, where every body is and how fast it goes, worked out by ProtoMotions from the
place of the root and the rotation of every body against its parent (fk_from_transforms_with_velocities), the
coordinates of the joints as ProtoMotions has them for a body like this, the three angles of a ball joint as one
rotation vector and a hinge as its angle (extract_qpos_from_transforms with exp_map), their speeds, and which bodies
touch the ground. The humanoid of Nebenan has hinges at elbows and knees and ball joints elsewhere, so the file does
not carry the rotations against the parent themselves: the motion library of ProtoMotions takes those to mean that
every joint has three angles. The steps are those of data/scripts/convert_soma23_to_proto.py of ProtoMotions, Apache
License 2.0, for a body whose joints are not all ball joints."""
import glob
import os
import sys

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


def convert(path, info, out):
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
    os.makedirs(sys.argv[3], exist_ok=True)
    paths = sorted(glob.glob(os.path.join(sys.argv[2], '*.npz')))
    for path in paths:
        convert(path, info, os.path.join(sys.argv[3], os.path.splitext(os.path.basename(path))[0] + '.motion'))
    print('%d motions written' % len(paths))


if __name__ == '__main__':
    main()
