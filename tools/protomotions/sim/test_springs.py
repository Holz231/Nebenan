"""test_springs.py recipe motions.pt: the springs a recipe asks for are those a training starts with, those it goes on
with after a stop and those its network is exported with. ProtoMotions saves with a run what the robot gives by part of
the body and works the springs of the joints out of it anew each time, so a recipe that changes only the joints trains
with springs that are gone after the first stop, and the library gets the wrong ones with the network. In the
environment of ProtoMotions, from the root of its checkout, through run.py."""
import argparse
import sys
import tempfile

from protomotions.robot_configs.factory import robot_config
from protomotions.tests.support import recipe_stages as stages
from protomotions.utils.config_builder import build_experiment
from protomotions.utils.experiment_configs import load_experiment_configs, save_experiment_configs
from protomotions.utils.inference_utils import derive_inference_configs

VALUES = ('stiffness', 'damping', 'armature', 'effort_limit')


def springs(robot):
    return {joint: tuple(info.require(name) for name in VALUES) for joint, info in robot.control.control_info.items()}


def main():
    argv = stages.training_argv(sys.argv[1], sys.argv[2], robot_name='nebenan')
    argv[argv.index('--simulator') + 1] = 'nebenan'
    configs = build_experiment(argv)
    start, own = springs(configs.robot), springs(robot_config('nebenan'))
    with tempfile.TemporaryDirectory() as folder:
        saved = load_experiment_configs(save_experiment_configs(configs, folder))
    export = derive_inference_configs(saved, argparse.Namespace(), {}, [])
    shares = [sorted({round(start[joint][i] / own[joint][i], 6) for joint in own}) for i in range(len(VALUES))]
    print('%d joints; of the values of nebenan.py they have: %s' % (
        len(start), ', '.join('%s %s' % (name, ' to '.join('%g' % s for s in (share[0], share[-1])[:len(share)]))
                              for name, share in zip(VALUES, shares))))
    good = True
    for name, robot in (('a run that goes on', saved.robot), ('the export of its network', export.robot)):
        other = springs(robot)
        off = [joint for joint in start if other.get(joint) != start[joint]]
        good = good and not off and len(other) == len(start)
        print(name, 'has the same springs' if not off else 'has other springs at %d joints, as %s: %s, not %s' % (
            len(off), off[0], other.get(off[0]), start[off[0]]))
    sys.exit(0 if good else 1)


if __name__ == '__main__':
    main()
