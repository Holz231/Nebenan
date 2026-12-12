"""mimic_t6.py: the experiment of the sixth training, F103 package B. It is what mimic_match.py beside this file is,
the mimic experiment of ProtoMotions with the evaluation as strict as the library, and switches on what ProtoMotions
has and the mimic experiment leaves off. ProtoMotions stays as it is: everything here is configuration of its own
components. It reads nothing beside it, because ProtoMotions copies it into the folder of the training and loads the
copy from there.

- Pushes (F102 step 1, F103 B2): every 2 to 5 s the root of a figure gets a velocity of up to 0.4 m/s across the
  ground, 0.1 m/s up or down and 0.4 rad/s about each axis, so the network learns to catch a bump without leaving the
  motion. Our simulator gives them to Box3D (_apply_root_velocity_impulse). The values are ours, a start to be
  measured in the library, not taken from a paper.
- Exploration noise per motion (B4): StdMode.PER_MOTION, one learned noise for each motion instead of one for all, so
  a motion the network holds explores less and a hard one more. A warm start from Training 5, with one noise for all,
  works as it is: ProtoMotions gives every motion that noise to start from (per_motion_exploration.py).
- Joint limits (B5): a penalty for every joint of the figure outside the range of the model file, in radians summed
  over the joints and clamped at 1 rad, weight -0.5. Only outside the range, not near it: the recordings are people,
  and their poses near a limit are human. The reward for feet in contact as in the recording is in the mimic
  experiment already (contact_match_rew), with its weight.
- Lookahead for the critic (B6), off unless switched on: the critic sees the motion 1, 2, 4, 8, 15 and 30 decisions
  ahead, up to 1 s, while the network sees one decision ahead as before, so the library runs it unchanged. It changes
  the inputs of the critic, so it needs a training from the start, without a warm start.

Switches, as environment variables, because the arguments of train_agent.py are fixed:
  NEBENAN_T6_PUSH=0        no pushes
  NEBENAN_T6_STD=fixed     one noise for all motions, as in Training 5
  NEBENAN_T6_LIMITS=0      no penalty for joints out of range; another number is its weight, e.g. -1.0
  NEBENAN_T6_LOOKAHEAD=1   the critic looks ahead

Pass it to protomotions/train_agent.py as --experiment-path, see README.md, "Training 6"."""
import importlib.util
import os
from dataclasses import replace

import torch

import protomotions
from protomotions.agents.ppo.config import StdMode
from protomotions.envs.context_views import EnvContext
from protomotions.envs.mdp_component import MdpComponent
from protomotions.envs.rewards.meta import RewardMeta
from protomotions.envs.rewards.regularization import compute_soft_pos_limit_rew
from protomotions.envs.terminations.rule import TerminationRule
from protomotions.envs.terminations.tracking import max_body_pos_error
from protomotions.simulator.base_simulator.config import DomainRandomizationConfig, PushDomainRandomizationConfig

_root = os.path.dirname(os.path.dirname(os.path.abspath(protomotions.__file__)))
_path = os.path.join(_root, 'examples', 'experiments', 'mimic', 'mlp.py')
_spec = importlib.util.spec_from_file_location('protomotions_mimic_mlp', _path)
_mimic = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_mimic)


def _switch(name, default):
    return os.environ.get('NEBENAN_T6_' + name, default).strip().lower()


PUSH = _switch('PUSH', '1') not in ('0', 'off', 'no')
STD = _switch('STD', 'per_motion')
LIMITS = float(_switch('LIMITS', '-0.5'))
LOOKAHEAD = _switch('LOOKAHEAD', '0') in ('1', 'on', 'yes')
if STD not in ('per_motion', 'fixed'):
    raise ValueError('NEBENAN_T6_STD is per_motion or fixed, not %r' % STD)

# The evaluation as in mimic_match.py: up to 60 s of every motion, lost where any body is 0.5 m from the motion
EVAL_STEPS = 60 * 30
LOST = 0.5
# Pushes: seconds between two, and the most velocity each gives the root, x and y across the ground, z up
PUSH_INTERVAL = (2.0, 5.0)
PUSH_LINEAR = (0.4, 0.4, 0.1)
PUSH_ANGULAR = (0.4, 0.4, 0.4)
# Joint limits: the most violation that counts, in radians summed over the joints; past it the state is broken
LIMIT_CLAMP = 1.0
# Lookahead of the critic, in decisions of 1/30 s, the first the one the network sees
CRITIC_STEPS = (1, 2, 4, 8, 15, 30)

terrain_config = _mimic.terrain_config
scene_lib_config = _mimic.scene_lib_config
motion_lib_config = _mimic.motion_lib_config
apply_inference_overrides = _mimic.apply_inference_overrides


def configure_robot_and_simulator(robot_cfg, simulator_cfg, args):
    _mimic.configure_robot_and_simulator(robot_cfg, simulator_cfg, args)
    if PUSH:
        randomization = simulator_cfg.domain_randomization or DomainRandomizationConfig()
        simulator_cfg.domain_randomization = replace(randomization, push=PushDomainRandomizationConfig(
            push_interval_range=PUSH_INTERVAL, max_linear_velocity=PUSH_LINEAR, max_angular_velocity=PUSH_ANGULAR))


def env_config(robot_cfg, args):
    config = _mimic.env_config(robot_cfg, args)
    rewards = dict(config.reward_components)
    if LIMITS != 0.0:
        info = robot_cfg.kinematic_info
        rewards['limits_dof_pos'] = MdpComponent(
            compute_func=compute_soft_pos_limit_rew,
            dynamic_vars={'dof_pos': EnvContext.current.dof_pos},
            static_params={'dof_limits_lower': torch.as_tensor(info.dof_limits_lower, dtype=torch.float32),
                           'dof_limits_upper': torch.as_tensor(info.dof_limits_upper, dtype=torch.float32),
                           'max_violation': LIMIT_CLAMP},
            meta=RewardMeta(weight=LIMITS))
    config = replace(config, reward_components=rewards)
    if LOOKAHEAD:
        from protomotions.envs.obs.target_poses import build_max_coords_target_poses
        control = dict(config.control_components)
        control['mimic'] = replace(control['mimic'], future_steps=CRITIC_STEPS)
        observations = dict(config.observation_components)
        observations['mimic_target_poses'] = MdpComponent.from_kernel(
            build_max_coords_target_poses, with_velocities=True, future_steps=(1,))
        # future_steps of the kernel counts the published steps, 1 the first: the network reads the first, the
        # critic all of them
        observations['critic_target_poses'] = MdpComponent.from_kernel(
            build_max_coords_target_poses, with_velocities=True)
        config = replace(config, control_components=control, observation_components=observations)
    return config


def agent_config(robot_config, env_config, args):
    config = _mimic.agent_config(robot_config, env_config, args)
    evaluator = replace(config.evaluator, max_eval_steps=EVAL_STEPS, failure_components={
        'max_joint_error': TerminationRule(MdpComponent.from_kernel(max_body_pos_error), LOST)})
    model = config.model
    if STD == 'per_motion':
        model = replace(model, actor=replace(model.actor, std_mode=StdMode.PER_MOTION))
    if LOOKAHEAD:
        keys = ['critic_target_poses' if key == 'mimic_target_poses' else key for key in model.critic.in_keys]
        model = replace(model, critic=replace(model.critic, in_keys=keys))
    return replace(config, model=model, evaluator=evaluator)
