"""smoke_env.py motions.pt [steps [simulator [recipe [envs]]]]: builds the tracking environment of ProtoMotions for the
robot nebenan on the CPU, as its own tests build one for g1, resets it and steps it with zero actions: whether the body,
its control values, its contact bodies and the motion library fit together. With MuJoCo without a simulator named, or
with newton, or with nebenan, the figures of the library in Box3D, then started through sim/run.py; with the recipe
examples/experiments/mimic/mlp.py without one named, or with another, as
examples/experiments/mimic/mlp_complex_terrain.py, which gives the network a height map (its simulators MuJoCo and
Newton still put flat ground under the figure); with one figure or as many as envs says. Run from the root of a
checkout of ProtoMotions."""
import sys
import time

import torch

from protomotions.envs import component_manager
from protomotions.tests.support import recipe_stages as stages
from protomotions.utils.config_builder import build_experiment

component_manager.TORCH_COMPILE_AVAILABLE = False
recipe = sys.argv[4] if len(sys.argv) > 4 else 'examples/experiments/mimic/mlp.py'
argv = stages.training_argv(recipe, sys.argv[1], robot_name='nebenan')
if len(sys.argv) > 3:
    argv[argv.index('--simulator') + 1] = sys.argv[3]
if len(sys.argv) > 5:
    argv[argv.index('--num-envs') + 1] = sys.argv[5]
configs = build_experiment(argv)
env = stages.build_env(configs)
env.reset()
actions = torch.zeros(env.num_envs, configs.robot.number_of_actions)
steps = int(sys.argv[2]) if len(sys.argv) > 2 else 30
heights, rewards = [], []
start = time.perf_counter()
for _ in range(steps):
    obs, reward, *_ = env.step(actions)
    state = env.simulator.get_robot_state()
    heights.append(float(state.rigid_body_pos[0, 0, 2]))
    rewards.append(float(reward.mean()))
seconds = time.perf_counter() - start
print('robot %s: %d actions; observations %s' % (
    type(configs.robot).__name__, configs.robot.number_of_actions,
    {k: tuple(v.shape) for k, v in obs.items()} if isinstance(obs, dict) else tuple(obs.shape)))
print('%d steps with zero actions: root height %.3f to %.3f m, reward %.3f to %.3f, all finite: %s' % (
    steps, min(heights), max(heights), min(rewards), max(rewards),
    all(bool(torch.isfinite(v).all()) for v in (obs.values() if isinstance(obs, dict) else [obs]))))
print('%d figures: %.0f steps of the controller a second for all of them together' % (
    env.num_envs, env.num_envs * steps / seconds))
