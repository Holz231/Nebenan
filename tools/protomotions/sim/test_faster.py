"""test_faster.py: what faster.py puts in the place of functions of ProtoMotions. Nobody reads the rotations it leaves
out: no file of ProtoMotions and none here names them but where they are published; what it publishes instead has their
shape and no number in it. And its checks find a number that is not finite wherever ProtoMotions finds one, and say the
same of it. In the environment of ProtoMotions, from the root of its checkout, through run.py."""
import glob
import os
import re
import sys

import torch
from tensordict import TensorDict

from nebenan import faster
from protomotions.agents.base_agent.agent import BaseAgent
from protomotions.envs.control import mimic_control
from protomotions.envs.obs.humanoid import dof_to_local
from protomotions.robot_configs.factory import robot_config
from protomotions.simulator.base_simulator.simulator_state import RobotState, StateConversion

HERE = os.path.dirname(os.path.abspath(__file__))
KNOWN = {'context_views.py', 'mimic_control.py', 'faster.py', 'test_faster.py'}


def said(call):
    """What a check says, None where it finds nothing"""
    try:
        call()
    except AssertionError as error:
        return str(error)
    return None


def readers():
    """The files that name the rotations nobody reads, but for those known to publish them and tests of ProtoMotions"""
    found = []
    for root in ('protomotions', 'examples', os.path.join(HERE, '..')):
        for path in glob.glob(root + '/**/*.py', recursive=True):
            with open(path, encoding='utf-8') as file:
                named = re.search(r'\bref_lr\b', file.read())
            if named and os.path.basename(path) not in KNOWN and '/tests/' not in path:
                found.append(path)
    return found


def main():
    if RobotState.__post_init__ is not faster.check_state or mimic_control.dof_to_local is not faster.unread_rotations:
        sys.exit('faster.py is not in place')
    read = readers()
    print('files that read mimic.ref_lr: %s' % (read or 'none'))
    good = not read
    axes = robot_config('nebenan').kinematic_info.hinge_axes_map
    for device in ['cpu'] + (['cuda'] if torch.cuda.is_available() else []):
        pose = torch.randn(7, 46, device=device)
        theirs = dof_to_local(pose, {k: v.to(device) for k, v in axes.items()}, True)
        ours = faster.unread_rotations(pose, axes, True)
        good = good and (ours.shape, ours.dtype, ours.device) == (theirs.shape, theirs.dtype, theirs.device)
        good = good and bool(torch.isnan(ours).all())

        shapes = dict(rigid_body_pos=(7, 19, 3), rigid_body_rot=(7, 19, 4), rigid_body_vel=(7, 19, 3),
                      rigid_body_ang_vel=(7, 19, 3), dof_pos=(7, 46), dof_vel=(7, 46))
        same, found = 0, 0
        for name in [None] + list(shapes):
            for bad in (float('nan'), float('inf'), float('-inf')):
                state = RobotState(state_conversion=StateConversion.COMMON)
                for key, shape in shapes.items():
                    setattr(state, key, torch.randn(shape, device=device))
                if name is not None:
                    getattr(state, name)[3, -1] = bad
                values = TensorDict({key: getattr(state, key) for key in shapes}, batch_size=[7])
                pairs = ((said(lambda: faster._check_state(state)), said(lambda: faster.check_state(state))),
                         (said(lambda: faster._check_for_nans(None, values)),
                          said(lambda: BaseAgent.check_for_nans(None, values))))
                same += sum(a == b for a, b in pairs)
                found += sum(b is not None for _, b in pairs)
        print('%s: %d of 42 checks say the same, %d of 36 bad numbers found' % (device, same, found))
        good = good and same == 42 and found == 36
        good = good and said(lambda: faster.check_state(RobotState(state_conversion=StateConversion.COMMON))) is None
    sys.exit(0 if good else 1)


if __name__ == '__main__':
    main()
