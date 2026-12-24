"""faster.py: what ProtoMotions computes far slower than it could, computed here with the same result, put in its place
by apply(), which simulator.register() calls. The files of ProtoMotions stay as they are. Checked by test_faster.py."""
import torch

from protomotions.utils.rotations import (
    exp_map_to_quat,
    matrix_to_quaternion,
    quat_from_angle_axis,
    quaternion_to_matrix,
)

# The columns of the ball joints and of the hinges and the axes of the hinges, for the last map of axes and its device
_layout = (None, None, None)


def _columns(hinge_axes_map, device):
    global _layout
    if _layout[0] is hinge_axes_map and _layout[1] == device:
        return _layout[2]
    balls, ball_columns, hinges, hinge_columns, axes, start = [], [], [], [], [], 0
    for place, joint in enumerate(hinge_axes_map.values()):
        if len(joint) == 3:
            balls.append(place)
            ball_columns.append([start, start + 1, start + 2])
        elif len(joint) == 1:
            hinges.append(place)
            hinge_columns.append(start)
            axes.append(joint[0])
        else:
            return None
        start += len(joint)
    index = lambda a: torch.tensor(a, dtype=torch.long, device=device)  # noqa: E731
    parts = (index(balls), index(ball_columns), index(hinges), index(hinge_columns),
             torch.stack(axes).to(device) if axes else None, start)
    _layout = (hinge_axes_map, device, parts)
    return parts


def dof_to_local(pose, hinge_axes_map, w_last):
    """dof_to_local of protomotions/envs/obs/humanoid.py, the coordinates of the joints [n, dofs] as rotations
    [n, joints, 4], for all joints at once instead of one after the other. MimicControl.publish computes it for
    mimic.ref_lr, which no part of ProtoMotions or of an experiment here reads, twice a step of the environment: for
    1024 figures that was over a third of an epoch"""
    parts = _columns(hinge_axes_map, pose.device)
    if parts is None or pose.ndim != 2 or pose.shape[1] != parts[5]:
        return _original(pose, hinge_axes_map, w_last)
    balls, ball_columns, hinges, hinge_columns, axes, _ = parts
    quats = pose.new_empty((pose.shape[0], len(hinge_axes_map), 4))
    quats[:, balls] = exp_map_to_quat(pose[:, ball_columns], w_last=False)
    if axes is not None:
        axes = axes.to(pose.dtype).expand(pose.shape[0], -1, -1)
        quats[:, hinges] = quat_from_angle_axis(pose[:, hinge_columns], axes, w_last=False)
    return matrix_to_quaternion(quaternion_to_matrix(quats, w_last=False), w_last=w_last)


_original = None


def apply():
    global _original
    from protomotions.envs.control import mimic_control

    if _original is None:
        _original = mimic_control.dof_to_local
        mimic_control.dof_to_local = dof_to_local
