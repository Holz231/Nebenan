"""env.py: the shared library of nebenan_sim.c for Python, many humanoids of the library in Box3D stepped at
once. Sim holds the arrays the library reads and writes, in the axes and the joint coordinates of the model of
export_mjcf.c, see nebenan_sim.c. Needs numpy; the worlds are stepped by threads, which the library lets run at once
because a call into it holds no lock of Python."""
import ctypes
import os
from concurrent.futures import ThreadPoolExecutor

import numpy as np

FLOATS = ctypes.POINTER(ctypes.c_float)
INTS = ctypes.POINTER(ctypes.c_int)


def floats(array):
    return array.ctypes.data_as(FLOATS)


class Sim:
    """envs figures in worlds worlds, each world stepped by a thread of its own. After a step or a reset the arrays
    body_pos, body_rot (x y z w), body_vel, body_spin and body_force, [envs, bodies, 3 or 4], and dof_pos, dof_vel and
    dof_force, [envs, dofs], hold what the figures do. body_force is the force of the ground on a body and dof_force the
    torque of the spring of a joint, both of the last step, and 0 for a figure put somewhere since."""

    def __init__(self, library, envs, worlds=1, gravity=True, friction=0.0, vertices=None, triangles=None):
        """vertices [n, 3] and triangles [m, 3], counter-clockwise seen from above, are the ground; without them it is
        flat at height 0. friction is that of the ground, 0 for the one Box3D gives a shape. There are no more worlds
        than figures and than the library can have at once. The same number of worlds gives the same movement to the
        bit; with another number, so with another number of figures in a world, some figures that move come to
        differ."""
        self.lib = ctypes.CDLL(os.path.abspath(library))
        self.lib.nbsim_hertz.restype = ctypes.c_float
        self.lib.nbsim_hertz.argtypes = [ctypes.c_int, ctypes.c_float, ctypes.c_float]
        self.lib.nbsim_step_world.argtypes = [ctypes.c_int, ctypes.c_float, ctypes.c_int, ctypes.c_int]
        self.lib.nbsim_read_world.argtypes = [ctypes.c_int, ctypes.c_float] + [FLOATS] * 8
        self.lib.nbsim_reset.argtypes = [ctypes.c_int, INTS] + [FLOATS] * 6
        self.lib.nbsim_push.argtypes = [ctypes.c_int, INTS] + [FLOATS] * 2
        if hasattr(self.lib, 'nbsim_hit'):
            self.lib.nbsim_hit.argtypes = [ctypes.c_int, INTS, INTS, FLOATS, FLOATS, FLOATS]
            self.lib.nbsim_spin.argtypes = [ctypes.c_int, FLOATS]
            self.lib.nbsim_masses.argtypes = [FLOATS]
            self.lib.nbsim_momentum.argtypes = [ctypes.c_int, FLOATS]
        if hasattr(self.lib, 'nbsim_force'):
            self.lib.nbsim_force.argtypes = [ctypes.c_int, INTS, INTS, FLOATS, FLOATS]
        if hasattr(self.lib, 'nbsim_read_envs'):
            self.lib.nbsim_read_envs.argtypes = [ctypes.c_int, INTS] + [FLOATS] * 6
        self.lib.nbsim_set_targets.argtypes = [FLOATS]
        if hasattr(self.lib, 'nbsim_set_targets_on'):
            self.lib.nbsim_set_targets_on.argtypes = [FLOATS] * 2
        self.lib.nbsim_set_springs.argtypes = [FLOATS] * 4
        self.lib.nbsim_physics.argtypes = [FLOATS]
        self.lib.nbsim_set_friction.argtypes = [ctypes.c_int, INTS, FLOATS]
        self.lib.nbsim_get_friction.argtypes = [ctypes.c_int, FLOATS]
        self.lib.nbsim_create.argtypes = [ctypes.c_int] * 3 + [ctypes.c_float, FLOATS, ctypes.c_int, INTS, ctypes.c_int]
        most = self.lib.nbsim_most_worlds() if hasattr(self.lib, 'nbsim_most_worlds') else 16
        worlds = max(1, min(worlds, envs, most))
        self.envs, self.worlds = envs, worlds
        if triangles is None:
            self.dofs = self.lib.nbsim_create(envs, worlds, 1 if gravity else 0, friction, None, 0, None, 0)
        else:
            points = np.ascontiguousarray(vertices, np.float32)
            corners = np.ascontiguousarray(triangles, np.int32)
            assert points.ndim == 2 and points.shape[1] == 3 and corners.ndim == 2 and corners.shape[1] == 3
            self.dofs = self.lib.nbsim_create(envs, worlds, 1 if gravity else 0, friction, floats(points), len(points),
                                              corners.ctypes.data_as(INTS), len(corners))
        if self.dofs == 0:
            raise RuntimeError('the figures could not be made')
        self.bodies = self.lib.nbsim_bodies()
        self.body_pos = np.zeros((envs, self.bodies, 3), np.float32)
        self.body_rot = np.zeros((envs, self.bodies, 4), np.float32)
        self.body_vel = np.zeros((envs, self.bodies, 3), np.float32)
        self.body_spin = np.zeros((envs, self.bodies, 3), np.float32)
        self.body_force = np.zeros((envs, self.bodies, 3), np.float32)
        self.dof_pos = np.zeros((envs, self.dofs), np.float32)
        self.dof_vel = np.zeros((envs, self.dofs), np.float32)
        self.dof_force = np.zeros((envs, self.dofs), np.float32)
        self.pool = ThreadPoolExecutor(max_workers=worlds) if worlds > 1 else None

    def set_friction(self, envs, factors):
        """The friction of the figures envs with what they touch, a factor on that the library gives them each: 0.5
        halves it, 1 gives it back"""
        envs = np.ascontiguousarray(envs, np.int32)
        factors = np.ascontiguousarray(factors, np.float32)
        self.lib.nbsim_set_friction(len(envs), envs.ctypes.data_as(INTS), floats(factors))

    def friction(self, env):
        """The friction of every shape of a figure now, [bodies, 4], zero where a body has fewer shapes"""
        out = np.zeros((self.bodies, 4), np.float32)
        self.lib.nbsim_get_friction(env, floats(out))
        return out

    def physics(self):
        """The pull of gravity down in meters per second squared, the height of the root bone of a figure standing and
        the mass of all its bones in kilograms"""
        out = np.zeros(3, np.float32)
        self.lib.nbsim_physics(floats(out))
        return [float(v) for v in out]

    def game_substeps(self, rate=60.0):
        """The substeps the library takes for a step at that many steps a second, None from a library before 26 December
        2026, which took 240 a second"""
        if not hasattr(self.lib, 'nbsim_substeps'):
            return None
        self.lib.nbsim_substeps.argtypes = [ctypes.c_float]
        return int(self.lib.nbsim_substeps(rate))

    def bone_dofs(self, bone):
        """How many coordinates the joint of a bone has: 1 for a hinge, 3 for a ball joint"""
        return int(self.lib.nbsim_bone_dofs(bone))

    def hertz(self, bone, stiffness, armature=0.0):
        """The cycles per second that make the spring of the joint of a bone as stiff as newton meters per radian"""
        return float(self.lib.nbsim_hertz(bone, stiffness, armature))

    def set_springs(self, hertz, ratio, torque, armature):
        """One value a bone, the first unused: cycles per second, damping ratio, most torque, armature"""
        arrays = [np.ascontiguousarray(a, np.float32) for a in (hertz, ratio, torque, armature)]
        self.lib.nbsim_set_springs(*[floats(a) for a in arrays])

    def set_targets(self, targets):
        targets = np.ascontiguousarray(targets, np.float32)
        assert targets.shape == (self.envs, self.dofs)
        self.lib.nbsim_set_targets(floats(targets))

    def set_targets_on(self, rotations, corrections):
        """The targets as corrections on a pose: the rotations of the bodies of the pose in the world, [envs, bodies, 4]
        as x y z w, and coordinates of the joints, [envs, dofs], that turn every joint on from where the pose has it"""
        rotations = np.ascontiguousarray(rotations, np.float32)
        corrections = np.ascontiguousarray(corrections, np.float32)
        assert rotations.shape == (self.envs, self.bodies, 4) and corrections.shape == (self.envs, self.dofs)
        self.lib.nbsim_set_targets_on(floats(rotations), floats(corrections))

    def reset(self, envs, root_pos, root_rot, root_vel, root_spin, dof_pos, dof_vel):
        """Puts the figures of envs where the rows say, the root in the world, rotation x y z w, and reads them"""
        ids = np.ascontiguousarray(envs, np.int32)
        arrays = [np.ascontiguousarray(a, np.float32) for a in (root_pos, root_rot, root_vel, root_spin, dof_pos, dof_vel)]
        self.lib.nbsim_reset(len(ids), ids.ctypes.data_as(INTS), *[floats(a) for a in arrays])
        self.body_force[ids] = 0.0
        self.dof_force[ids] = 0.0
        self._read_envs(ids)

    def push(self, envs, velocity, spin):
        """Adds a velocity and an angular velocity about the root, in the world, to the whole figures of envs"""
        ids = np.ascontiguousarray(envs, np.int32)
        arrays = [np.ascontiguousarray(a, np.float32) for a in (velocity, spin)]
        self.lib.nbsim_push(len(ids), ids.ctypes.data_as(INTS), *[floats(a) for a in arrays])
        self._read_envs(ids)

    def hit(self, envs, bones, impulses, spots=None):
        """A hit on one bone of each figure of envs, as a game hits a figure a network drives: the bones in the order of
        the library, the impulses [len(envs), 3] in newton seconds in the world, spots [len(envs), 2] in the disc of
        radius 1 how far across the line of the impulse through the center of mass of the bone it comes in, in its
        reach, None for on that line, see nbsim_hit. It acts during the next step. Returns where the hits landed."""
        ids = np.ascontiguousarray(envs, np.int32)
        bones = np.ascontiguousarray(bones, np.int32)
        impulses = np.ascontiguousarray(impulses, np.float32)
        assert bones.shape == ids.shape and impulses.shape == (len(ids), 3)
        points = np.zeros((len(ids), 3), np.float32)
        if spots is not None:
            spots = np.ascontiguousarray(spots, np.float32)
            assert spots.shape == (len(ids), 2)
        # it only presses the hits on the figures, see nbFigure_PressHit, and moves no body: nothing to read again
        self.lib.nbsim_hit(len(ids), ids.ctypes.data_as(INTS), bones.ctypes.data_as(INTS), floats(impulses),
                           None if spots is None else floats(spots), floats(points))
        return points

    def force(self, envs, bones, forces, points):
        """Forces held on the figures of envs over every step from now on, until the next call; every other figure has
        none any more. The bones in the order of the library, the forces [len(envs), 3] in newtons in the world, the
        points [len(envs), 3] they act on in the frame of their bone, both in the axes of the model. No envs: no force
        on any figure."""
        ids = np.ascontiguousarray(envs, np.int32)
        bones = np.ascontiguousarray(bones, np.int32)
        forces = np.ascontiguousarray(forces, np.float32).reshape(len(ids), 3)
        points = np.ascontiguousarray(points, np.float32).reshape(len(ids), 3)
        assert bones.shape == ids.shape
        self.lib.nbsim_force(len(ids), ids.ctypes.data_as(INTS), bones.ctypes.data_as(INTS), floats(forces),
                             floats(points))

    def masses(self):
        """The mass of every body of a figure in kilograms"""
        out = np.zeros(self.bodies, np.float32)
        self.lib.nbsim_masses(floats(out))
        return out

    def spin(self, env):
        """The center of mass of a figure and its angular momentum about it in newton meter seconds, in the world"""
        out = np.zeros(6, np.float32)
        self.lib.nbsim_spin(env, floats(out))
        return out[:3], out[3:]

    def momentum(self, env):
        """The momentum of a figure in newton seconds, over its bodies their mass times the velocity of their centers
        of mass, in the world; body_vel holds the velocities of the places of the bodies"""
        out = np.zeros(3, np.float32)
        self.lib.nbsim_momentum(env, floats(out))
        return out

    def _arrays(self):
        return [floats(a) for a in (self.body_pos, self.body_rot, self.body_vel, self.body_spin, self.body_force,
                                    self.dof_pos, self.dof_vel, self.dof_force)]

    def read(self, seconds):
        for world in range(self.worlds):
            self.lib.nbsim_read_world(world, seconds, *self._arrays())

    def _read_envs(self, ids):
        """Reads the figures of ids alone: the others stand where they stood after the last step. Until 24 December
        2026 every reset and every push read all of them again on one core, 1.2 ms for 1024, as with a library built
        before that"""
        if hasattr(self.lib, 'nbsim_read_envs'):
            self.lib.nbsim_read_envs(len(ids), ids.ctypes.data_as(INTS), *[floats(a) for a in (
                self.body_pos, self.body_rot, self.body_vel, self.body_spin, self.dof_pos, self.dof_vel)])
        else:
            self.read(0.0)

    def _step_world(self, world, seconds, substeps, times):
        self.lib.nbsim_step_world(world, seconds, substeps, times)
        self.lib.nbsim_read_world(world, seconds, *self._arrays())

    def step(self, seconds=1.0 / 60.0, substeps=8, times=1):
        """Steps every world times steps of seconds and reads the figures"""
        if self.pool is None:
            self._step_world(0, seconds, substeps, times)
        else:
            list(self.pool.map(lambda w: self._step_world(w, seconds, substeps, times), range(self.worlds)))

    def load_tracker(self, data):
        """Gives the library a network as export_tracker.py writes it, the bytes of the file; returns its number of
        inputs, 0 if the library does not take it. tracker_poses is how many poses of its motion it sees, one with a
        library before 25 December 2026, which takes no other."""
        data = bytes(data)
        self.lib.nbsim_tracker_load.restype = ctypes.c_int
        self.lib.nbsim_tracker_load.argtypes = [ctypes.c_char_p, ctypes.c_size_t]
        self.lib.nbsim_tracker_act.argtypes = [FLOATS, FLOATS, ctypes.c_float, FLOATS, FLOATS, FLOATS, FLOATS]
        self.tracker_inputs = int(self.lib.nbsim_tracker_load(data, len(data)))
        self.tracker_poses = int(self.lib.nbsim_tracker_poses()) if hasattr(self.lib, 'nbsim_tracker_poses') else 1
        return self.tracker_inputs

    def tracker_act(self, bodies, motion, ground_height, previous):
        """One decision of the network as the library computes it: bodies and motion [bodies, 13], place, rotation x y
        z w, velocity and angular velocity in the world, the motion one decision ahead, or [tracker_poses, bodies, 13]
        with the decisions after it; the height of the ground under the root and what the network gave out the decision
        before. Returns what it saw, gave out and the targets of the joints."""
        bodies = np.ascontiguousarray(bodies, np.float32)
        motion = np.ascontiguousarray(motion, np.float32).reshape(-1, self.bodies, 13)
        previous = np.ascontiguousarray(previous, np.float32)
        assert bodies.shape == (self.bodies, 13) and previous.shape == (self.dofs,)
        assert len(motion) == self.tracker_poses
        seen = np.zeros(self.tracker_inputs, np.float32)
        action, targets = np.zeros(self.dofs, np.float32), np.zeros(self.dofs, np.float32)
        self.lib.nbsim_tracker_act(floats(bodies), floats(motion), ground_height, floats(previous), floats(seen),
                                   floats(action), floats(targets))
        return seen, action, targets

    def close(self):
        if self.pool is not None:
            self.pool.shutdown()
        if getattr(self, "tracker_inputs", None) is not None:
            self.lib.nbsim_tracker_load(None, 0)
        self.lib.nbsim_destroy()
