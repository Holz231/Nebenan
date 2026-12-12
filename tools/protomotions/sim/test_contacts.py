"""Run 'python test_contacts.py /path/to/libnebenan_sim.so' beside nebenan/env.py. Requires only NumPy."""
import argparse
import sys
from pathlib import Path

import numpy as np


def check(library, sim_type, mesh, air):
    # The 19-body Nebenan humanoid, with hip abduction at DOF 32/39 and feet at body 15/18.
    count = 64 if air else 4
    terrain = {}
    if mesh:
        terrain = dict(vertices=[[-5, -5, 0], [5, -5, 0], [5, 5, 0], [-5, 5, 0]],
                       triangles=[[0, 1, 2], [0, 2, 3]])
    sim = sim_type(library, count, worlds=4, gravity=not air, **terrain)
    try:
        assert (sim.bodies, sim.dofs) == (19, 46)
        root = np.zeros((count, 3), np.float32)
        root[:, 2] = 5.0 if air else 1.0
        rot = np.zeros((count, 4), np.float32)
        rot[:, 3] = 1.0
        pose = np.zeros((count, sim.dofs), np.float32)
        if air:
            # Include overlapping feet, with no possible ground contact.
            pose[:, 32] = np.linspace(-0.32, 0.31, count)
            pose[:, 39] = -pose[:, 32]
        sim.set_springs([8] * sim.bodies, [1] * sim.bodies, [300] * sim.bodies, [0] * sim.bodies)
        sim.reset(np.arange(count), root, rot, root * 0, root * 0, pose, pose * 0)
        sim.set_targets(pose)
        if air:
            sim.step()
            hits = np.linalg.norm(sim.body_force[:, [15, 18]], axis=2)
            print('air: %d / %d false foot flags, peak %.3f N' % ((hits > 0.01).sum(), hits.size, hits.max()))
            assert sim.body_pos[:, :, 2].min() > 4.0
            assert np.max(np.abs(sim.dof_pos - pose)) > 1e-3, 'self-collision must still move the legs'
            assert np.all(sim.body_force == 0), 'a self-contact counted as ground'
        else:
            peak = np.zeros((count, 2))
            for _ in range(30):
                sim.step()
                peak = np.maximum(peak, sim.body_force[:, [15, 18], 2])
            print('%s: peak upward force per foot %.2f to %.2f N' %
                  ('mesh' if mesh else 'flat', peak.min(), peak.max()))
            assert np.isfinite(peak).all() and (peak > 100.0).all(), 'missing upward force on a planted foot'
    finally:
        sim.close()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library')
    parser.add_argument('--sim-dir', type=Path, default=Path(__file__).parent)
    args = parser.parse_args()
    sys.path.insert(0, str(args.sim_dir))
    from nebenan.env import Sim
    check(args.library, Sim, mesh=False, air=False)
    check(args.library, Sim, mesh=True, air=False)
    check(args.library, Sim, mesh=False, air=True)
