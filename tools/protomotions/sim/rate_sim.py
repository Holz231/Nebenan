"""rate_sim.py library dir envs worlds steps: how many steps of one figure a second the shared library takes from
Python, the targets set and every figure read each step, and whether a run with other threads gives the same."""
import sys
import time

import numpy as np

sys.path.insert(0, sys.argv[2])
from nebenan.env import Sim  # noqa: E402

envs, worlds, steps = int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])


def run(worlds):
    sim = Sim(sys.argv[1], envs, worlds=worlds)
    bones = sim.bodies
    hertz = [0.0] + [sim.hertz(i, 800.0, 0.02) for i in range(1, bones)]
    sim.set_springs(hertz, [1.0] * bones, [150.0] * bones, [0.02] * bones)
    root = np.zeros((envs, 3), np.float32)
    root[:, 2] = 0.98
    rot = np.tile(np.array([0, 0, 0, 1], np.float32), (envs, 1))
    zero3, zerod = np.zeros((envs, 3), np.float32), np.zeros((envs, sim.dofs), np.float32)
    sim.reset(np.arange(envs), root, rot, zero3, zero3, zerod, zerod)
    targets = np.zeros((envs, sim.dofs), np.float32)
    start = time.perf_counter()
    for k in range(steps):
        targets[:, :] = 0.1 * np.sin(0.05 * k)
        sim.set_targets(targets)
        sim.step()
    seconds = time.perf_counter() - start
    out = (sim.body_pos.copy(), sim.dof_pos.copy(), sim.body_force.copy())
    low = float(hertz[1:] and min(hertz[1:])), float(max(hertz))
    sim.close()
    return seconds, out, low


seconds, a, low = run(worlds)
print('%d figures in %d worlds, %d steps: %.0f steps of a figure a second; springs of %.1f to %.1f cycles a second' % (
    envs, worlds, steps, envs * steps / seconds, low[0], low[1]))
print('root heights %.3f to %.3f m, the ground pushes the feet with %.0f N in the mean of all figures' % (
    float(a[0][:, 0, 2].min()), float(a[0][:, 0, 2].max()), float(np.linalg.norm(a[2], axis=2).sum(axis=1).mean())))
seconds1, b, _ = run(1)
print('one world, one thread: %.0f steps of a figure a second; the same figures to the bit: %s' % (
    envs * steps / seconds1, bool(np.array_equal(a[0], b[0]) and np.array_equal(a[1], b[1]))))
