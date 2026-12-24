"""residual.py: the action of a network as a correction on the motion, as DReCon and SuperTrack have it. The springs
pull every joint to where the motion has it one decision ahead, turned further by what the network gives out; a network
that gives out nothing lets the figure follow its motion by the springs alone, and every detail of the motion reaches
the joints without the network making it again.

ProtoMotions hands an action function only the action and constants, and a simulator only the processed action. So the
mimic control of a residual experiment, ResidualMimicControl, makes itself known here, and the simulator nebenan asks it
at every step for the rotations of the bodies of the motion, the same pose the network sees as its target; the action
function leaves the offset of the joints out, see residual_action_config."""
from dataclasses import dataclass
from typing import Optional

import torch

from protomotions.envs.action.config import ActionConfig
from protomotions.envs.control.mimic_control import MimicControl, MimicControlConfig

# The control of the environment of this process, None before one was built
source: Optional["ResidualMimicControl"] = None


@dataclass
class ResidualMimicControlConfig(MimicControlConfig):
    _target_: str = "nebenan.residual.ResidualMimicControl"


class ResidualMimicControl(MimicControl):
    def __init__(self, config, inputs):
        super().__init__(config, inputs)
        # the clip and the time of every figure when the window was published last, and the rotations of its first pose
        self._published = None
        global source
        source = self

    def publish(self, env_ids):
        """What MimicControl publishes; keeps the first pose of the window for reference_rotations"""
        published = super().publish(env_ids)
        reference, rotations = self.inputs.reference, published["mimic.future_rot"][:, 0]
        if env_ids is None:
            self._published = [reference.ids.clone(), reference.times.clone(), rotations.clone()]
        elif self._published is not None:
            for kept, now in zip(self._published, (reference.ids[env_ids], reference.times[env_ids], rotations)):
                kept[env_ids] = now
        return published

    def reference_rotations(self) -> torch.Tensor:
        """The rotations of the bodies of the motion one decision ahead, [envs, bodies, 4], as the motion library has
        them. Asked before the clock of the step ticks, so it is the first pose of the window the observation of the
        network was built from, and mostly that window still is at hand; where a figure follows another clip or stands
        at another time since, as after an evaluation, the motion library is asked again."""
        reference = self.inputs.reference
        if self._published is not None:
            ids, times, rotations = self._published
            if torch.equal(ids, reference.ids) and torch.equal(times, reference.times):
                return rotations
        _, future = self.inputs.reference.current_and_window(None, self.future_time_offsets[:1])
        return future.rot[:, 0]


def residual_action_config(config: ActionConfig) -> ActionConfig:
    """The action of make_pd_action_config without the offset of the joints: what the simulator gets is the scale of
    every joint coordinate times the bounded output, a rotation vector or an angle to turn the joint on by"""
    params = dict(config.params)
    params["pd_action_offset"] = torch.zeros_like(params["pd_action_offset"])
    return ActionConfig(fn=config.fn, params=params)
