"""residual.py: the action of a network as a correction on the motion, as DReCon and SuperTrack have it. The springs
pull every joint to where the motion has it one decision ahead, turned further by what the network gives out; a network
that gives out nothing lets the figure follow its motion by the springs alone, and every detail of the motion reaches
the joints without the network making it again.

ProtoMotions hands an action function only the action and constants, and a simulator only the processed action. So the
mimic control of a residual experiment, ResidualMimicControl, makes itself known here, and the simulator nebenan asks it
at every step for the rotations of the bodies of the motion, the same pose the network sees as its target; the action
function leaves the offset of the joints out, see residual_action_config.

With ResidualMimicControlConfig.follow the motion does not lie fixed in the world: it goes after its figure over the
ground, as the animation of a figure does in the library, see ResidualMimicControl.advance."""
import math
from dataclasses import dataclass
from typing import Optional

import torch

from protomotions.envs.action.config import ActionConfig
from protomotions.envs.control.mimic_control import MimicControl, MimicControlConfig

# How the animation of a figure goes after its bones over the ground in the library: by these half-lives in seconds, the
# first one near and the second one far, mixed as the body farthest from where the decision before sent it goes from the
# first to the second of these distances in meters, see NB_TRACK_PULL in src/figure_steer.c and nbTrackPullWeight in
# src/figure_track.c; in this many steps of the world a decision; and this many decisions pass until the network is
# shown a pose that went so: the animation runs NB_TRACK_LEAD decisions ahead of the pose the bones go after, and that
# one ahead of them. sim/test_follow.py reads the same numbers from the sources of the library.
PULL, PULL_SHORT, PULL_NEAR, PULL_FAR, PULL_STEPS, PULL_WAITS = 0.4, 0.1, 0.3, 0.45, 2, 3

# The control of the environment of this process, None before one was built
source: Optional["ResidualMimicControl"] = None


@dataclass
class ResidualMimicControlConfig(MimicControlConfig):
    _target_: str = "nebenan.residual.ResidualMimicControl"
    # Whether the motion goes after its figure, see ResidualMimicControl.advance. The saved settings of a training
    # before 25 December 2026 do not have this, its motions lay fixed.
    follow: bool = False


class ResidualMimicControl(MimicControl):
    def __init__(self, config, inputs):
        super().__init__(config, inputs)
        # the clip and the time of every figure when the window was published last, and the rotations of its first pose
        self._published = None
        if config.follow:
            # how far the motion of every figure still has to go after it, the next decision first, and how far it went
            # in the last one; ProtoMotions clears both where an episode begins
            self.waits = self.state.add("waits", (PULL_WAITS, 2), torch.float, 0.0)
            self.went = self.state.add("went", (2,), torch.float, 0.0)
        global source
        source = self

    def advance(self, state):
        """With follow the motion goes after its figure: over the ground by a share of the way from where the decision
        before sent the anchor body to where that is now, PULL_WAITS decisions later. ProtoMotions places the motion of
        a figure by the offset of the figure alone, so all poses of the motion go together; its velocities stay those of
        the recording, as the library shows them."""
        if self.config.follow:
            reference = self.inputs.reference
            # the places alone, as poses_at has them, which asks for the rotations and speeds of the motion too
            places = reference.raw_positions(reference.ids, reference.times)
            off = state.rigid_body_pos - (places + reference.placement_offset(places, None))
            far = ((off.norm(dim=-1).amax(1) - PULL_NEAR) / (PULL_FAR - PULL_NEAR)).clamp(0.0, 1.0)
            far = far * far * (3.0 - 2.0 * far)
            rate = (1.0 - far) / PULL + far / PULL_SHORT
            share = PULL_STEPS * (1.0 - torch.exp(-math.log(2.0) * self.inputs.dt / PULL_STEPS * rate))
            self.went[:] = self.waits[:, 0]
            self.waits[:, :-1] = self.waits[:, 1:].clone()
            self.waits[:, -1] = share[:, None] * off[:, self.inputs.robot.anchor_body_index, :2]
            reference._spawn.respawn_root_offset[:, :2] += self.went
        return super().advance(state)

    def publish(self, env_ids):
        """What MimicControl publishes; keeps the first pose of the window for reference_rotations. With follow the
        rewards and the end of an episode measure against the pose the decision before was shown, as the library does,
        not against where the motion has gone since."""
        published = super().publish(env_ids)
        if self.config.follow:
            went = self.went if env_ids is None else self.went[env_ids]
            for name in ("mimic.ref_state.rigid_body_pos", "mimic.ref_anchor_pos"):
                places = published[name].clone()
                places[..., :2] -= went[:, None] if places.ndim == 3 else went
                published[name] = places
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
