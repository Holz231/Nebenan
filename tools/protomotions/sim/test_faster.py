"""test_faster.py motions.pt: what faster.py puts in the place of a function of ProtoMotions against that function, on
the poses of a packed motion file and on random ones, on the processor and the graphics card, and how long both take for
1024 figures. In the environment of ProtoMotions, from the root of its checkout, through run.py."""
import sys
import time

import torch

from nebenan import faster
from protomotions.envs.obs.humanoid import dof_to_local
from protomotions.robot_configs.factory import robot_config


def main():
    axes = robot_config('nebenan').kinematic_info.hinge_axes_map
    motions = torch.load(sys.argv[1], map_location='cpu', weights_only=False)['dps'][:20000].float()
    drawn = torch.randn(4096, motions.shape[1]) * 1.2
    drawn[:64] = 0.0
    drawn[64:128] *= 1.0e-6
    good = True
    for device in ['cpu'] + (['cuda'] if torch.cuda.is_available() else []):
        there = {k: v.to(device) for k, v in axes.items()}
        for name, poses in (('motions', motions), ('random', drawn)):
            poses = poses.to(device)
            theirs, ours = dof_to_local(poses, there, True), faster.dof_to_local(poses, there, True)
            off = float((theirs - ours).abs().max())
            good = good and off < 1.0e-6
            print('%s, %d poses, %s: the same to the bit: %s, at most %.1e off' % (
                device, len(poses), name, torch.equal(theirs, ours), off))
        if device == 'cuda':
            poses, took = drawn[:1024].to(device), []
            for call in (dof_to_local, faster.dof_to_local):
                for _ in range(20):
                    call(poses, there, True)
                torch.cuda.synchronize()
                start = time.perf_counter()
                for _ in range(50):
                    call(poses, there, True)
                torch.cuda.synchronize()
                took.append(20.0 * (time.perf_counter() - start))
            print('1024 figures: %.2f ms in ProtoMotions, %.2f ms here' % tuple(took))
    sys.exit(0 if good else 1)


if __name__ == '__main__':
    main()
