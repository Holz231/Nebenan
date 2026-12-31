"""Rewards of the experiments of Nebenan that ProtoMotions does not have. Importable as nebenan.rewards where run.py
runs ProtoMotions, so that a saved configuration names them by that path and a resumed training finds them again."""
from typing import Dict, List, Optional

import torch
from torch import Tensor

from protomotions.envs.context_views import EnvContext
from protomotions.envs.rewards.base import mean_squared_error_exp
from protomotions.simulator.base_simulator.contacts import CONTACT_FORCE_THRESHOLD
from protomotions.utils.rotations import quat_rotate


def compute_ends_rew(
    current_rigid_body_pos: Tensor = EnvContext.current.rigid_body_pos,
    ref_rigid_body_pos: Tensor = EnvContext.mimic.ref_state.rigid_body_pos,
    coefficient: float = -25.0,
    body_ids: Optional[Tensor] = None,
) -> Tensor:
    """Position tracking of some bodies alone, each by itself: the mean over the bodies of exp(coefficient times the
    mean squared error of the body). For hands and feet, which compute_gt_rew mixes into the mean of all 19 bodies where
    pelvis and trunk, nearly always close, hide them; one hand far off costs its share however close the rest are."""
    return mean_squared_error_exp(current_rigid_body_pos, ref_rigid_body_pos, coefficient, indices=body_ids,
                                  mean_before_exp=False)


def compute_foot_slip(
    body_names: List[str],
    corners: List[List[List[float]]],
    body_ids: Optional[Tensor] = None,
    current_rigid_body_pos: Tensor = EnvContext.current.rigid_body_pos,
    current_rigid_body_rot: Tensor = EnvContext.current.rigid_body_rot,
    current_rigid_body_vel: Tensor = EnvContext.current.rigid_body_vel,
    current_rigid_body_ang_vel: Tensor = EnvContext.current.rigid_body_ang_vel,
    contact_forces: Tensor = EnvContext.contact_forces,
    contact_body_index: Dict[str, int] = EnvContext.contact_body_index,
    contact_partner_index: Dict[str, int] = EnvContext.contact_partner_index,
) -> Tensor:
    """How fast the feet slip that the ground presses on, in m/s along the ground, both feet together: the speed of the
    lowest corner of the sole, at most 3 m/s a foot. Not that of the ankle, which moves as a foot rolls over its
    toes."""
    box = torch.tensor(corners, dtype=current_rigid_body_pos.dtype, device=current_rigid_body_pos.device)
    n, feet, points = current_rigid_body_pos.shape[0], box.shape[0], box.shape[1]
    turn = current_rigid_body_rot[:, body_ids][:, :, None].expand(n, feet, points, 4)
    arm = quat_rotate(turn, box[None].expand(n, feet, points, 3), w_last=True)
    height = current_rigid_body_pos[:, body_ids, None, 2] + arm[..., 2]
    spin = current_rigid_body_ang_vel[:, body_ids][:, :, None].expand(n, feet, points, 3)
    speed = (current_rigid_body_vel[:, body_ids][:, :, None] + torch.cross(spin, arm, dim=-1))[..., :2].norm(dim=-1)
    lowest = speed.gather(2, height.argmin(dim=2, keepdim=True))[..., 0].clamp(max=3.0)
    rows = [contact_body_index[name] for name in body_names]
    pressed = contact_forces[:, rows, contact_partner_index['terrain']].norm(dim=-1) > CONTACT_FORCE_THRESHOLD
    return (lowest * pressed).sum(dim=1)
