"""mimic_match8.py: the experiment of training 8, mimic_match7.py with two changes for following a motion more closely:

- Corrections on the motion, as DReCon and SuperTrack have them: what the network gives out no longer is where a joint
  goes, it turns the joint on from where the motion has it one decision ahead, see sim/nebenan/residual.py. A network
  that gives out nothing follows its motion by the springs alone. The network of training 7 gave whole angles, so this
  training starts anew, not from a checkpoint.
- Hands and feet: a part of the reward for the places of the bodies is for the two hands and the two feet, each for
  itself, see compute_ends_rew in sim/nebenan/rewards.py. The reward of ProtoMotions takes the mean over all 19 bodies
  first, where pelvis and trunk are near all the time and one hand 15 cm off costs 1 %.

- Ground of changing grip: at every reset a figure gets a friction with the ground of 0.5 to 1.25 times that of the
  library, about 0.47 to 1.19 instead of 0.95 at the soles, from wet tiles to rough concrete, see FRICTION and
  friction_range in sim/nebenan/simulator.py. Until 13 December 2026 the training had one friction only, and a game
  has floors of many.
- Hits on single bones as a game gives them, beside the pushes: every 3 to 8 s a figure takes a hit of 10 to 80 N s
  on a bone drawn by its mass, see HITS and hit_interval_range in sim/nebenan/simulator.py. Measured on 14 December
  2026 with the network of training 6, hits on the chest every 3 s: it stepped hastily and fell only after hits harder
  than the pushes of its training, 0.3 % fell from 40 N s, 6.7 % from 60 and 36 % from 80. The pushes give every bone
  the same velocity, level at most 0.7 m/s, 52 N s on the 74 kg of the figure, and drawn per axis mostly far less.

- The pushes of recordings (E16 in the roadmap): where <motion file without .pt>.pushes.json lies beside the motion
  file, as training8.sh writes it with pushes_of.py for the motions of CrowdDNA, a figure that follows one of them is
  pushed at its time as the person was, see recorded_pushes in sim/nebenan/simulator.py. They come in the evaluation
  too, as they belong to the motion. Without that file nothing changes.
- Hits where they hit (14 December 2026): a hit acts on its bone at its point as a force over the next step, as the
  library has it since that day (nbFigure_PressHit); until then it was spread over the bones.
- The arms do not end an episode (14 December 2026): an episode ends and the evaluation counts a motion lost by the
  bodies but the arms, see FALL_BODIES, as the library lets a figure fall since that day. A hand knocked half a meter
  off by a hit on the forearm ended the episode before, so the network never learned to bring it back.
- Half the damping (25 December 2026): the springs of the joints have half the damping of nebenan.py, see DAMPING, and
  a joint comes 33 ms after its motion instead of 67. In short runs, 340 epochs on a quarter of the motions of 8d, both
  networks with half the damping kept more pieces they had not learned than all three with the whole: 166 and 162 of
  640 walking against 84 to 118, 66 and 62 of 640 running against 27 to 43. That says how fast a network learns, not
  how good it ends. Their bodies jerk more, by 12 % walking and 15 % running, see docs/Roadmap.md. The stiffness stays
  that of nebenan.py: twice and half of it were tried on 26 December 2026, and five of six such networks fell at least
  30 % more often in the steered game. Penalties against the jerk were tried the same day, none took enough of it.
- The motion goes after its figure (25 December 2026): it does not lie fixed in the world but goes over the ground after
  its figure, as the animation of a figure does in the library, see ResidualMimicControl.advance in
  sim/nebenan/residual.py. Three such networks of 340 epochs fell 13.1 times a minute steered at random in the library
  and 24.9 times as by a gamepad, three whose motions lay fixed 19.7 and 42.7 times. A network that learnt so does not
  hold a motion that lies fixed in the world. The evaluation has motions that go after their figures too, so its
  numbers are not those of the trainings before.
- Three poses ahead (25 December 2026): the network sees where its motion is 1, 2 and 3 decisions ahead, not only the
  first, see SEEN. The library has these poses at hand, its animation runs two decisions ahead of the pose the bones go
  after (NB_TRACK_LEAD in src/figure.h). With motions that go after their figures, three such networks fell 10.3 times a
  minute both ways; with motions that lie fixed it brought little, 19.0 and 36.5 times. One decision of the network
  takes the library about 15 % longer.
- Eight substeps (26 December 2026): Box3D computes a step of 1/60 s in 8 substeps instead of 4, in the training as in
  the game, see substeps in sim/nebenan/simulator.py and nbGetSubStepCount. With 4 it leaves the joints of a body half
  solved, and the bones jerk. Three networks of 340 epochs that learnt and played with 8 jerk 27 % less than three with
  4, 114 instead of 155 m/s^3 steered at random, and fall 9.8 instead of 10.2 times a minute.

- Feet that do not slip (31 December 2026): every m/s at which a foot slips over the ground that presses on it costs 0.3
  of the reward, see SLIP and compute_foot_slip in sim/nebenan/rewards.py. Nothing in the reward saw it before, and the
  network of training 8d dragged its feet as they left the ground. From its epoch 17000 two networks learnt on for 400
  epochs, one with this and one without: steered in the library the feet of the one slip at 0.054 m/s, those of the
  other at 0.124, it falls no more often and jerks 10 % less. It gets up at the first try after 72 instead of 78 of 100
  falls; with the motions of training 9, two more networks, after 86 and 85, see docs/Roadmap.md.

The falls a minute above are as they were counted until 26 December 2026, by about a sixth too many for all networks
alike, see tools/measure/steered_nets.py. The armature of the joints stays 0.02: a network that learnt with none fell
far more often, with half and with twice of it none got better, see docs/Roadmap.md.

Everything else as in mimic_match7.py (the pushes, the critic sees 1/3, 2/3 and 1 s ahead, exploration per motion),
but an episode ends at 0.5 m again as in training 6, see TERMINATE; written out here as ProtoMotions loads a copy of this
file from its results folder. Pass it to
protomotions/train_agent.py as --experiment-path, see README.md."""
import importlib.util
import os
from dataclasses import fields, replace

import protomotions
from protomotions.agents.ppo.config import StdMode
from protomotions.envs.mdp_component import MdpComponent
from protomotions.envs.obs.target_poses import build_max_coords_target_poses
from protomotions.envs.terminations.rule import TerminationRule
from protomotions.simulator.base_simulator.config import DomainRandomizationConfig, PushDomainRandomizationConfig

from nebenan.residual import ResidualMimicControlConfig, residual_action_config
from nebenan.rewards import compute_ends_rew, compute_foot_slip
from nebenan.terminations import max_body_pos_error_of
from protomotions.envs.body_selection import BodySelection
from protomotions.envs.rewards.meta import RewardMeta

_path = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(protomotions.__file__))), 'examples', 'experiments',
                     'mimic', 'mlp.py')
_spec = importlib.util.spec_from_file_location('protomotions_mimic_mlp', _path)
_mimic = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_mimic)


# The training is on flat ground with nothing on it: no stairs, no slopes, no things in the way or near the figures. The
# user decided so on 30 December 2026. ProtoMotions has it so by default; these two see to it that it stays.
def terrain_config(args):
    config = _mimic.terrain_config(args)
    if config.load_terrain or config.terrain_proportions[-1] != 1.0 or any(config.terrain_proportions[:-1]):
        raise ValueError('this training is on flat ground alone, terrain_proportions %s' % config.terrain_proportions)
    return config


def scene_lib_config(args):
    config = _mimic.scene_lib_config(args)
    if config.scene_file or config.inline_scenes:
        raise ValueError('this training has nothing on its ground, but a scene is given: %s' % config.scene_file)
    return config


motion_lib_config = _mimic.motion_lib_config
apply_inference_overrides = _mimic.apply_inference_overrides

# As in mimic_match.py: the evaluation plays every motion at 30 decisions a second and counts it lost where any body but
# those of the arms (FALL_BODIES) is more than 0.5 m from where the motion has it. For up to 10 s and a step, not 60: the
# motions are pieces of 10 s (cut_motions.py), 300 frames at most in the motions of training 8d (16 December 2026), and
# the evaluation keeps of every motion a buffer of this many steps for each thing it measures; with the 9568 pieces of
# training8.sh and 60 s they did not fit in the 12 GB of the card (13 December 2026; PyTorch named 3.7 GB, the buffer of
# the positions of the bodies alone, all of them would have been 31 GB), with the 4784 of training 7 and the evaluation
# of ProtoMotions then they did. Until 16 December 2026 11 s, for the about 12 000 pieces of 8d 9 % more than needed. A
# longer motion would be played for its first 10 s only.
EVAL_STEPS = 10 * 30 + 1

# The evaluation keeps of every motion only the positions of the bodies and the actions, and writes no predicted motions,
# see nebenan/evaluator.py: 1.5 GB instead of 6.5 for the about 12 000 pieces of training 8d (17 December 2026)
LEAN_EVALUATOR = 'nebenan.evaluator.LeanMimicEvaluator'
LOST = 0.5

# Where an episode of the training ends: a body this far from where the motion has it, in meters. Training 7 let it go to
# 0.75 m, so that the network would learn to come back from there, and fell three times as often in the library as
# training 6 at the same epoch (18 and 20 falls against 6 and 7); the library takes a body over 0.5 m for 0.3 s for a
# fall, so the network was let do what the game counts as one. Suspected, not proven, to be the cause; 0.5 m as in
# training 6, by the user's decision of 13 December 2026.
TERMINATE = 0.5

# The bodies an episode ends and the evaluation counts a motion lost by: all but those of the arms, as the library lets a
# figure fall since 14 December 2026, see NB_TRACK_LOST in src/figure_track.c. After hits of 80 N s on a forearm the
# network of training 6 fell by its rule after three of four, in four of five of them upright; without the arms after
# 13 and 8 %, and without hits as often as with them.
FALL_BODIES = ('pelvis', 'belly', 'ribs', 'lower_chest', 'chest', 'neck', 'head', 'thigh_left', 'shin_left', 'foot_left',
               'thigh_right', 'shin_right', 'foot_right')


def fall_error():
    return MdpComponent.from_kernel(max_body_pos_error_of, body_ids=BodySelection.named(*FALL_BODIES))

# The poses of its motion the network sees, in decisions of 1/30 s ahead: the first is the one the springs pull to. Not
# other ones, and not more, than the library shows a network, see nbTrackerInfo::poseCount and export_tracker.py
SEEN = (1, 2, 3)

# The poses the mimic control publishes, those of the network first, then those only the critic sees. An observation
# selects among them by their place in this list, counted from 1
FUTURE = SEEN + (10, 20, 30)
LATER_KEY = 'later_poses'
CRITIC_KEY = 'critic_future_poses'

# The bodies with a reward of their own, its weight beside the 0.5 of the mean over all bodies, and its coefficient on
# the mean of the squares along x, y and z: with -100 a body 5 cm off keeps 92 % of its part, 10 cm off 72 % and 20 cm
# off 26 %. Until 30 December 2026 it said here 78 % at 5 cm and 37 % at 10, as if on the square of the distance, which
# would be -300. Networks that learnt with that were no better: hands and feet 1.5 % nearer after 340 epochs and 1 %
# after 170 more from a network of 510, falls in the steered game 6 % fewer and 7 % more, see docs/Roadmap.md.
ENDS = ('hand_left', 'hand_right', 'foot_left', 'foot_right')
ENDS_WEIGHT = 0.3
ENDS_COEFFICIENT = -100.0

# What a foot that slips costs, for every m/s, see the docstring. The corners of a foot are those of its box in the
# frame of its body, the same for both, as nebenan_humanoid.xml has them; sim/test_slip.py compares them
SLIP = 0.3
FEET = ['foot_left', 'foot_right']
SOLE = [[x, y, z] for x in (-0.06, 0.0) for y in (-0.05, 0.05) for z in (-0.065, 0.205)]


def env_config(robot_cfg, args):
    config = _mimic.env_config(robot_cfg, args)
    controls = dict(config.control_components)
    old = controls['mimic']
    controls['mimic'] = ResidualMimicControlConfig(**{
        f.name: getattr(old, f.name) for f in fields(old) if f.name not in ('_target_', 'future_steps')},
        future_steps=FUTURE, follow=True)
    observations = dict(config.observation_components)
    observations['mimic_target_poses'] = MdpComponent.from_kernel(
        build_max_coords_target_poses, with_velocities=True, future_steps=(1,))
    observations[CRITIC_KEY] = MdpComponent.from_kernel(
        build_max_coords_target_poses, with_velocities=False,
        future_steps=tuple(range(len(SEEN) + 1, len(FUTURE) + 1)))
    observations[LATER_KEY] = MdpComponent.from_kernel(
        build_max_coords_target_poses, with_velocities=False, future_steps=tuple(range(2, len(SEEN) + 1)))
    terminations = dict(config.termination_components)
    assert 'tracking_error' in terminations
    terminations['tracking_error'] = TerminationRule(fall_error(), TERMINATE)
    rewards = dict(config.reward_components)
    rewards['ends_rew'] = MdpComponent.from_kernel(
        compute_ends_rew, meta=RewardMeta(weight=ENDS_WEIGHT), coefficient=ENDS_COEFFICIENT,
        body_ids=BodySelection.named(*ENDS))
    rewards['foot_slip'] = MdpComponent.from_kernel(
        compute_foot_slip, meta=RewardMeta(weight=-SLIP, zero_during_grace_period=True),
        required_keys={'contact_body_index': FEET, 'contact_partner_index': ['terrain']},
        body_ids=BodySelection.named(*FEET), body_names=FEET, corners=[SOLE, SOLE])
    return replace(config, control_components=controls, observation_components=observations,
                   termination_components=terminations, reward_components=rewards,
                   action_config=residual_action_config(config.action_config))


def agent_config(robot_config, env_config, args):
    config = _mimic.agent_config(robot_config, env_config, args)
    evaluator = replace(config.evaluator, max_eval_steps=EVAL_STEPS, failure_components={
        'max_joint_error': TerminationRule(fall_error(), LOST)}, _target_=LEAN_EVALUATOR,
        save_predicted_motion_lib_every=None)
    critic = replace(config.model.critic, in_keys=list(config.model.critic.in_keys) + [LATER_KEY, CRITIC_KEY])
    actor, sees = config.model.actor, list(config.model.actor.in_keys) + [LATER_KEY]
    actor = replace(actor, std_mode=StdMode.PER_MOTION, in_keys=sees, mu_model=replace(actor.mu_model, in_keys=sees))
    return replace(config, evaluator=evaluator, model=replace(config.model, actor=actor, critic=critic))


# The friction of a figure with the ground, a factor on that of the library drawn anew at every reset, see the docstring
FRICTION = (0.5, 1.25)

# Hits on single bones beside the pushes, see the docstring: the seconds between two, and their newton seconds
HITS = (3.0, 8.0)
HIT_IMPULSE = (10.0, 80.0)


# How much of the damping of nebenan.py, which is that of ProtoMotions, the springs have, see the docstring
DAMPING = 0.5


def soften(robot_cfg, share):
    """Leaves the springs that share of their damping. A run saves only what the robot gives by part of the body, and
    ProtoMotions works the values of the joints out of it anew when the run goes on and when its network is exported: a
    change of the joints alone would be gone by then, see sim/test_springs.py."""
    control = robot_cfg.control
    control.override_control_info = {part: replace(values, damping=share * values.damping)
                                     for part, values in control.override_control_info.items()}
    del control.control_info
    control.initialize_control_info(robot_cfg.asset)


def configure_robot_and_simulator(robot_cfg, simulator_cfg, args):
    _mimic.configure_robot_and_simulator(robot_cfg, simulator_cfg, args)
    soften(robot_cfg, DAMPING)
    push = PushDomainRandomizationConfig(push_interval_range=(1.5, 4.0), max_linear_velocity=(0.5, 0.5, 0.15),
                                         max_angular_velocity=(0.4, 0.4, 0.4))
    randomization = simulator_cfg.domain_randomization
    simulator_cfg.domain_randomization = (DomainRandomizationConfig(push=push) if randomization is None
                                          else replace(randomization, push=push))
    # the springs pull to the motion turned on by the output, not to the output
    simulator_cfg.sim.residual = True
    simulator_cfg.sim.friction_range = FRICTION
    simulator_cfg.sim.hit_interval_range = HITS
    simulator_cfg.sim.hit_impulse_range = HIT_IMPULSE
    simulator_cfg.sim.recorded_pushes = recorded_pushes(getattr(args, 'motion_file', None))


def recorded_pushes(motion_file):
    """The pushes of recordings beside the motion file, see the docstring, or empty. Where training8.sh wrote the kinds
    of the motions beside it (.sources) and they hold the motions of CrowdDNA, the pushes have to be there too: without
    them the figure would follow the stumbles of the recordings unpushed."""
    if not motion_file:
        return ''
    stem = os.path.splitext(str(motion_file))[0]
    path = stem + '.pushes.json'
    if os.path.exists(path):
        return path
    if os.path.exists(stem + '.sources') and 'crowd' in open(stem + '.sources').read().split():
        raise FileNotFoundError('%s holds the motions of CrowdDNA, but their pushes %s are missing' % (motion_file, path))
    print('pushes of recordings: none, no %s' % path)
    return ''
