"""Rewards of the experiments of Nebenan that ProtoMotions does not have. Importable as nebenan.rewards where run.py
runs ProtoMotions, so that a saved configuration names them by that path and a resumed training finds them again."""
from typing import Optional

from torch import Tensor

from protomotions.envs.context_views import EnvContext
from protomotions.envs.rewards.base import mean_squared_error_exp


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
