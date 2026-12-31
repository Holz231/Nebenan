"""test_slip.py recipe motions.pt [figures [decisions]]: the penalty of a training on feet that slip, compute_foot_slip
in nebenan/rewards.py, is what it is meant to be. Plays the environment of the recipe with a network that gives out
nothing, so that the feet land, drag and slip, and works the slipping out anew with numpy from the bodies of the
simulator: the speed along the ground of the lowest corner of every foot that the ground presses on, the corners
taken from the box the foot has in nebenan_humanoid.xml. The speed of that corner is measured a second way, too: how
far it goes in the shortest time if its body goes on as it does. And what a figure is charged is the weight times
that and nothing on the decisions after a reset. Returns 0 if all of it holds. On the processor, in the environment
of ProtoMotions, from the root of its checkout, through run.py."""
import sys
import xml.etree.ElementTree as xml

import numpy as np
import torch

from protomotions.envs import component_manager
from protomotions.simulator.base_simulator.contacts import CONTACT_FORCE_THRESHOLD
from protomotions.tests.support import recipe_stages as stages
from protomotions.utils.config_builder import build_experiment

MODEL = 'protomotions/data/assets/mjcf/nebenan_humanoid.xml'

# m/s off that count as none: float32, bodies that turn by some rad/s
NONE = 1.0e-4


def build(recipe, motions, figures):
    component_manager.TORCH_COMPILE_AVAILABLE = False
    argv = stages.training_argv(recipe, motions, robot_name='nebenan')
    argv[argv.index('--simulator') + 1] = 'nebenan'
    argv[argv.index('--num-envs') + 1] = str(figures)
    configs = build_experiment(argv)
    return stages.build_env(configs), configs.robot.number_of_actions


def box_corners(name):
    """The eight corners of the box of a body in its frame"""
    geom = next(b for b in xml.parse(MODEL).iter('body') if b.get('name') == name).find('geom')
    assert geom.get('type') == 'box' and geom.get('quat') is None and geom.get('euler') is None
    middle, half = (np.array([float(v) for v in geom.get(key).split()]) for key in ('pos', 'size'))
    return np.array([middle + half * [x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)])


def matrix(q):
    x, y, z, w = q / np.linalg.norm(q)
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def turned(spin, time):
    """The turn of a body that turns with spin (rad/s) for a time"""
    angle = np.linalg.norm(spin) * time
    axis = spin / max(np.linalg.norm(spin), 1e-12)
    return matrix(np.append(np.sin(angle / 2) * axis, np.cos(angle / 2)))


def main():
    figures, decisions = (int(n) for n in (sys.argv[3:] + ['64', '90'][len(sys.argv) - 3:]))
    env, actions = build(sys.argv[1], sys.argv[2], figures)
    component = env.config.reward_components['foot_slip']
    weight, feet = component.meta.weight, component.static_params['body_names']
    given = [np.array(c) for c in component.static_params['corners']]
    boxes = [box_corners(name) for name in feet]
    shape = max(float(np.linalg.norm(b[:, None] - g[None], axis=-1).min(axis=1).max()) for b, g in zip(boxes, given))
    env.reset()
    still = torch.zeros(figures, actions)
    worst = second = charged = most = 0.0
    slips = lifted = fresh = ended = 0
    for _ in range(decisions):
        _, _, dones, _, extras = env.step(still)
        state, forces = env.simulator.get_robot_state(), env.simulator.get_contact_forces().numpy()
        ctx = env.context
        rows, ground = ctx['contact_body_index'], ctx['contact_partner_index']['terrain']
        names = env.robot_config.kinematic_info.body_names
        pos, rot, vel, spin = (getattr(state, key).numpy().astype(np.float64) for key in (
            'rigid_body_pos', 'rigid_body_rot', 'rigid_body_vel', 'rigid_body_ang_vel'))
        raw, scaled = extras['raw_r/foot_slip'].numpy(), extras['scaled_r/foot_slip'].numpy()
        grace = (env.progress_buf <= env.config.reset_grace_period).numpy()
        for e in range(figures):
            due = 0.0
            for name, box in zip(feet, boxes):
                b = names.index(name)
                arms = box @ matrix(rot[e, b]).T
                low = int(np.argmin(arms[:, 2]))
                if np.linalg.norm(forces[e, rows[name], ground]) <= CONTACT_FORCE_THRESHOLD:
                    lifted += 1
                    continue
                speed = np.linalg.norm((vel[e, b] + np.cross(spin[e, b], arms[low]))[:2])
                moved = vel[e, b] * 1e-6 + turned(spin[e, b], 1e-6) @ arms[low] - arms[low]
                second = max(second, abs(speed - np.linalg.norm(moved[:2]) / 1e-6))
                due += min(speed, 3.0)
                slips += speed > 0.1
            fresh += grace[e]
            due = 0.0 if grace[e] else due
            most = max(most, due)
            worst = max(worst, abs(due - float(raw[e])))
            charged = max(charged, abs(weight * due - float(scaled[e])))
        done = torch.nonzero(dones).flatten()
        if len(done):
            env.reset(done)
            ended += len(done)
    print('%d figures, %d decisions, %d episodes ended; %d times a foot slipped at more than 0.1 m/s, %d times it was '
          'off the ground, %d decisions right after a reset; at most %.2f m/s' % (
              figures, decisions, ended, slips, lifted, fresh, most))
    print('the corners are off from those of the model by up to %.7f m, the slipping by up to %.7f m/s, the reward by '
          'up to %.7f; the speed of a corner measured the second way by %.7f m/s; a m/s costs %.2f' % (
              shape, worst, charged, second, -weight))
    sys.exit(0 if shape < 1e-6 and max(worst, charged, second) < NONE and weight < 0.0 and min(slips, lifted, fresh) > 0
             else 1)


if __name__ == '__main__':
    main()
