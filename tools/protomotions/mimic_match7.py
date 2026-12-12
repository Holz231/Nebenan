"""mimic_match7.py: the experiment of training 7, mimic_match6.py with two changes for the library of tracker-fresh-ghost:

- A later end: an episode ends where a body is more than 0.75 m from where the motion has it, not 0.5 m. The library
  lets a figure it drives go on that far (a bone up to 0.75 m off for up to 0.3 s, see nbFigure_TrackAnimation), so the
  network learns to come back from there instead of never seeing it. The evaluation still counts a motion lost at 0.5 m,
  as for training 5 and 6, so its numbers stay comparable.
- Harder pushes, after MetaTron: every 1.5 to 4 s the whole figure takes a velocity of up to 0.5 m/s across, 0.15 up and
  0.4 rad/s about each axis, against 0.3 m/s every 2 to 5 s in training 6.

Everything else as in mimic_match6.py (the critic sees 1/3, 2/3 and 1 s ahead, exploration per motion), written out here
as ProtoMotions loads a copy of this file from its results folder. A warm start from a checkpoint of mimic_match6.py
needs its exploration per motion made one again first, see shared_std.py. Pass it to protomotions/train_agent.py as
--experiment-path, see README.md."""
import importlib.util
import os
from dataclasses import replace

import protomotions
from protomotions.agents.ppo.config import StdMode
from protomotions.envs.mdp_component import MdpComponent
from protomotions.envs.obs.target_poses import build_max_coords_target_poses
from protomotions.envs.terminations.rule import TerminationRule
from protomotions.envs.terminations.tracking import max_body_pos_error
from protomotions.simulator.base_simulator.config import DomainRandomizationConfig, PushDomainRandomizationConfig

_path = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(protomotions.__file__))), 'examples', 'experiments',
                     'mimic', 'mlp.py')
_spec = importlib.util.spec_from_file_location('protomotions_mimic_mlp', _path)
_mimic = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_mimic)

terrain_config = _mimic.terrain_config
scene_lib_config = _mimic.scene_lib_config
motion_lib_config = _mimic.motion_lib_config
apply_inference_overrides = _mimic.apply_inference_overrides

# As in mimic_match.py: the evaluation plays every motion for up to 60 s at 30 decisions a second and counts it lost
# where any body is more than 0.5 m from where the motion has it
EVAL_STEPS = 60 * 30
LOST = 0.5

# Where an episode of the training ends: a body this far from where the motion has it, in meters
TERMINATE = 0.75

# Decisions of 1/30 s ahead the mimic control publishes: the first is the one the network sees. An observation selects
# among them by their place in this list, counted from 1
FUTURE = (1, 10, 20, 30)
CRITIC_KEY = 'critic_future_poses'


def env_config(robot_cfg, args):
    config = _mimic.env_config(robot_cfg, args)
    controls = dict(config.control_components)
    controls['mimic'] = replace(controls['mimic'], future_steps=FUTURE)
    observations = dict(config.observation_components)
    observations['mimic_target_poses'] = MdpComponent.from_kernel(
        build_max_coords_target_poses, with_velocities=True, future_steps=(1,))
    observations[CRITIC_KEY] = MdpComponent.from_kernel(
        build_max_coords_target_poses, with_velocities=False, future_steps=tuple(range(2, len(FUTURE) + 1)))
    terminations = dict(config.termination_components)
    assert 'tracking_error' in terminations
    terminations['tracking_error'] = TerminationRule(MdpComponent.from_kernel(max_body_pos_error), TERMINATE)
    return replace(config, control_components=controls, observation_components=observations,
                   termination_components=terminations)


def agent_config(robot_config, env_config, args):
    config = _mimic.agent_config(robot_config, env_config, args)
    evaluator = replace(config.evaluator, max_eval_steps=EVAL_STEPS, failure_components={
        'max_joint_error': TerminationRule(MdpComponent.from_kernel(max_body_pos_error), LOST)})
    critic = replace(config.model.critic, in_keys=list(config.model.critic.in_keys) + [CRITIC_KEY])
    actor = replace(config.model.actor, std_mode=StdMode.PER_MOTION)
    return replace(config, evaluator=evaluator, model=replace(config.model, actor=actor, critic=critic))


def configure_robot_and_simulator(robot_cfg, simulator_cfg, args):
    _mimic.configure_robot_and_simulator(robot_cfg, simulator_cfg, args)
    push = PushDomainRandomizationConfig(push_interval_range=(1.5, 4.0), max_linear_velocity=(0.5, 0.5, 0.15),
                                         max_angular_velocity=(0.4, 0.4, 0.4))
    randomization = simulator_cfg.domain_randomization
    simulator_cfg.domain_randomization = (DomainRandomizationConfig(push=push) if randomization is None
                                          else replace(randomization, push=push))
