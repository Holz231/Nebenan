"""test_follow.py recipe motions.pt [figures [decisions]]: the motions of a training go after their figures as the
animation of a figure does in the library, see ResidualMimicControl.advance in nebenan/residual.py. Plays the
environment of the recipe with a network that gives out nothing, so that the figures get far from their motions and
fall, and works out anew, with the numbers the library has in its sources, where each motion has to be: at every
decision a motion goes over the ground by a share of how far the anchor body was from where it was sent, as many
decisions before as the library needs to show its network a pose that went so. And the rewards and the end of an episode
measure against the pose the decision before was shown, not against where the motion has gone since. Returns 0 if both
hold. On the processor, in the environment of ProtoMotions, from the root of its checkout, through run.py."""
import os
import re
import sys

import numpy as np
import torch

from protomotions.envs import component_manager
from protomotions.tests.support import recipe_stages as stages
from protomotions.utils.config_builder import build_experiment

SOURCES = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'src')

# Meters off that count as none: the places are float32, some meters from the middle of the world
NONE = 1.0e-4


def library(name, file):
    """A number the library defines"""
    with open(os.path.join(SOURCES, file), encoding='utf-8') as source:
        return float(re.search(r'^#define %s ([0-9.]+)f?$' % name, source.read(), re.M).group(1))


def build(recipe, motions, figures):
    component_manager.TORCH_COMPILE_AVAILABLE = False
    argv = stages.training_argv(recipe, motions, robot_name='nebenan')
    argv[argv.index('--simulator') + 1] = 'nebenan'
    argv[argv.index('--num-envs') + 1] = str(figures)
    configs = build_experiment(argv)
    return stages.build_env(configs), configs.robot.number_of_actions


def main():
    figures, decisions = (int(n) for n in (sys.argv[3:] + ['64', '90'][len(sys.argv) - 3:]))
    slow, fast = library('NB_TRACK_PULL', 'figure_steer.c'), library('NB_TRACK_PULL_SHORT', 'figure_steer.c')
    near, far = library('NB_TRACK_PULL_NEAR', 'figure_track.c'), library('NB_TRACK_PULL_FAR', 'figure_track.c')
    waits = int(library('NB_TRACK_LEAD', 'figure.h')) + 1
    env, actions = build(sys.argv[1], sys.argv[2], figures)
    env.reset()
    control = env.control_manager.components['mimic']
    if not control.config.follow:
        sys.exit('the motions of this recipe lie fixed in the world')
    anchor, updates = control.inputs.robot.anchor_body_index, round(60.0 * control.inputs.dt)

    def places():
        """Where the motions lie over the ground and the pose of each that its network is shown first"""
        offsets, window = env._spawn.respawn_root_offset, env.context['mimic.future_pos']
        return offsets[:, :2].clone().numpy(), window[:, 0].clone().numpy()

    still = torch.zeros(figures, actions)
    ways = [[] for _ in range(figures)]
    before, shown = places()
    worst_way = worst_aim = longest = 0.0
    ended = fastest = 0
    for _ in range(decisions):
        _, _, dones, _, _ = env.step(still)
        now, _ = places()
        bodies = env.simulator.get_robot_state().rigid_body_pos.numpy().astype(np.float64)
        aim, clip_done = env.context['mimic.ref_state.rigid_body_pos'].numpy(), env.context['mimic.clip_done'].numpy()
        for e in range(figures):
            off = bodies[e] - shown[e]
            weight = np.clip((np.linalg.norm(off, axis=-1).max() - near) / (far - near), 0.0, 1.0)
            weight = weight * weight * (3.0 - 2.0 * weight)
            fastest += weight == 1.0
            rate = (1.0 - weight) / slow + weight / fast
            ways[e].append(updates * (1.0 - 2.0 ** (-rate / 60.0)) * off[anchor, :2])
            due = ways[e][-1 - waits] if len(ways[e]) > waits else np.zeros(2)
            went = now[e].astype(np.float64) - before[e]
            worst_way = max(worst_way, float(np.abs(went - due).max()))
            longest = max(longest, float(np.linalg.norm(went)))
            # a clip that has ended is measured against its last frame
            if not clip_done[e]:
                worst_aim = max(worst_aim, float(np.abs(aim[e] - shown[e]).max()))
        done = torch.nonzero(dones).flatten()
        if len(done):
            env.reset(done)
        for e in done.tolist():
            ways[e] = []
            ended += 1
        before, shown = places()
    print('%d figures, %d decisions, %d episodes ended; the motions went after them by up to %.3f m a decision, %d '
          'times with the short half-life alone' % (figures, decisions, ended, longest, fastest))
    print('the way of a motion is off from that of the library by up to %.7f m, what the rewards measure against from '
          'the pose shown before by up to %.7f m' % (worst_way, worst_aim))
    sys.exit(0 if worst_way < NONE and worst_aim < NONE and longest > 0.01 and ended > 0 and fastest > 0 else 1)


if __name__ == '__main__':
    main()
