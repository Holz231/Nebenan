"""Terminations of the experiments of Nebenan that ProtoMotions does not have. Importable as nebenan.terminations
where run.py runs ProtoMotions, so that a saved configuration names them by that path and a resumed training finds
them again."""
from typing import Optional

from torch import Tensor

from protomotions.envs.context_views import EnvContext


def max_body_pos_error_of(
    current_rigid_body_pos: Tensor = EnvContext.current.rigid_body_pos,
    ref_rigid_body_pos: Tensor = EnvContext.mimic.ref_state.rigid_body_pos,
    body_ids: Optional[Tensor] = None,
) -> Tensor:
    """The largest distance of some bodies from where the motion has them, in meters, per env: max_body_pos_error of
    ProtoMotions over the bodies of body_ids only, all of them where it is None. The library lets a figure fall by the
    bodies but the arms since 14 December 2026, see NB_TRACK_LOST in src/figure_track.c."""
    error = (ref_rigid_body_pos - current_rigid_body_pos).pow(2).sum(-1).sqrt()
    if body_ids is not None:
        error = error[:, body_ids]
    return error.max(-1)[0]
