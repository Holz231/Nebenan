"""mimic_match.py: the mimic experiment of ProtoMotions (examples/experiments/mimic/mlp.py) as it is, with an evaluation
as strict as the library: a motion counts as lost where any body is more than 0.5 m from where the motion has it, as the
training ends an episode and as the library lets a figure fall (nbFigure_TrackAnimation), not only where the bodies are
that far apart on average; and it plays every motion for up to 60 s, not 20. The evaluation also weights which motions
the training takes: a lost one is taken as often again, one held less and less. With the mean the clip layer of the
library lost 23 of its 160 motions in the evaluation and fell in every one of them in the library.

Pass it to protomotions/train_agent.py as --experiment-path, see README.md."""
import importlib.util
import os
from dataclasses import replace

import protomotions
from protomotions.envs.mdp_component import MdpComponent
from protomotions.envs.terminations.rule import TerminationRule
from protomotions.envs.terminations.tracking import max_body_pos_error

_path = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(protomotions.__file__))), 'examples', 'experiments',
                     'mimic', 'mlp.py')
_spec = importlib.util.spec_from_file_location('protomotions_mimic_mlp', _path)
_mimic = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_mimic)

# Everything as in the mimic experiment, but the agent
terrain_config = _mimic.terrain_config
scene_lib_config = _mimic.scene_lib_config
motion_lib_config = _mimic.motion_lib_config
env_config = _mimic.env_config
configure_robot_and_simulator = _mimic.configure_robot_and_simulator
apply_inference_overrides = _mimic.apply_inference_overrides

# The policy decides 30 times a second
EVAL_STEPS = 60 * 30
LOST = 0.5


def agent_config(robot_config, env_config, args):
    config = _mimic.agent_config(robot_config, env_config, args)
    evaluator = replace(config.evaluator, max_eval_steps=EVAL_STEPS, failure_components={
        'max_joint_error': TerminationRule(MdpComponent.from_kernel(max_body_pos_error), LOST)})
    return replace(config, evaluator=evaluator)
