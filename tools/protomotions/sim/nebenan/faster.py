"""faster.py: what ProtoMotions computes slower than it could or for nobody, put right by apply(), which
simulator.register() calls; a training ends with the same network to the bit. The files of ProtoMotions stay as they
are. Checked by test_faster.py.

An epoch of 1024 figures is 32 steps of the environment, and most of a step is not the physics but many small calls to
the graphics card. Measured on 29 December 2026, see docs/Roadmap.md."""
import torch


def unread_rotations(pose, hinge_axes_map, w_last):
    """In the place of dof_to_local where MimicControl.publish computes mimic.ref_lr with it, the joints of the
    motion as rotations [n, joints, 4]. No part of ProtoMotions or of an experiment here reads them, but the name has
    to be there. It holds no numbers now, so whoever reads it one day stops the training at once, see check_for_nans,
    and does not learn from nonsense. Until 24 December 2026 it was over a third of an epoch, until the 29th,
    computed for all joints at once, still 5 %."""
    return pose.new_full((1, 1, 1), float('nan')).expand(pose.shape[0], len(hinge_axes_map), 4)


def all_finite(tensors):
    """Whether every number of these tensors is finite, asked of the graphics card once instead of once for each"""
    tensors = [t for t in tensors if t is not None and t.numel() > 0]
    if not tensors:
        return True
    return bool(torch.stack([torch.isfinite(t).all().to(tensors[0].device) for t in tensors]).all())


def check_for_nans(self, *tensordicts):
    """BaseAgent.check_for_nans, which finds the name of the one that is not"""
    if not all_finite([td[key] for td in tensordicts for key in td.keys() if torch.is_tensor(td[key])]):
        _check_for_nans(self, *tensordicts)


def check_state(self):
    """RobotState.__post_init__, which finds the figures that are not"""
    if not all_finite([self.rigid_body_pos, self.rigid_body_rot, self.rigid_body_vel, self.rigid_body_ang_vel,
                       self.dof_pos, self.dof_vel]):
        _check_state(self)


_check_for_nans, _check_state = None, None


def apply():
    global _check_for_nans, _check_state
    from protomotions.agents.base_agent.agent import BaseAgent
    from protomotions.envs.control import mimic_control
    from protomotions.simulator.base_simulator.simulator_state import RobotState

    if _check_state is None:
        _check_for_nans, _check_state = BaseAgent.check_for_nans, RobotState.__post_init__
        BaseAgent.check_for_nans, RobotState.__post_init__ = check_for_nans, check_state
        mimic_control.dof_to_local = unread_rotations
