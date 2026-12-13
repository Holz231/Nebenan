"""test_friction.py library: figures lying stiff on their backs on flat ground are pushed along their length; the less
friction nbsim_set_friction gives them, the farther they slide. A factor of 1 gives the friction of the library back to
the bit."""
import math
import sys

import numpy as np

sys.path.insert(0, sys.argv[2])
from nebenan.env import Sim  # noqa: E402

factors = [0.3, 0.6, 1.0, 1.5]
envs = len(factors)
sim = Sim(sys.argv[1], envs, worlds=1)
library = sim.friction(0)
bones = sim.bodies
sim.set_springs([8.0] * bones, [1.0] * bones, [600.0] * bones, [0.0] * bones)
zero3, zerod = np.zeros((envs, 3), np.float32), np.zeros((envs, sim.dofs), np.float32)
pos = np.zeros((envs, 3), np.float32)
pos[:, 1] = np.arange(envs) * 3.0
pos[:, 2] = 0.2
# on the back: the up axis of the figure, z, turned to point ahead, x
half = math.sqrt(0.5)
rot = np.tile(np.array([0, half, 0, half], np.float32), (envs, 1))
sim.set_friction(np.arange(envs), factors)
sim.reset(np.arange(envs), pos, rot, zero3, zero3, zerod, zerod)
sim.set_targets(zerod)
for _ in range(30):
    sim.step()
start = sim.body_pos[:, 0, 0].copy()
vel = np.zeros((envs, 3), np.float32)
vel[:, 0] = 2.0
sim.push(np.arange(envs), vel, zero3)
for _ in range(90):
    sim.step()
slid = sim.body_pos[:, 0, 0] - start
sim.set_friction(np.arange(envs), [1.0] * envs)
back = all(np.array_equal(sim.friction(e), library) for e in range(envs))
print("lying, pushed at 2 m/s along its length, the pelvis 1.5 s later: " + ", ".join(
    "factor %.1f %.3f m" % (f, d) for f, d in zip(factors, slid)) + "; factor 1 gives the friction of the library %s" % (
    "back to the bit" if back else "NOT back"))
assert np.all(np.diff(slid) < 0.0), "less friction slides farther"
assert back
print("friction test passed")
