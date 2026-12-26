"""simulator.py: the humanoids of Nebenan in Box3D as a simulator of ProtoMotions, beside its own, isaacgym,
isaaclab, newton and mujoco. ProtoMotions stays as it is: register() makes the name nebenan known to its factory, and
run.py beside this file calls it before it starts a script of ProtoMotions. Written against ProtoMotions 3.1.0 and its
class Simulator, protomotions/simulator/base_simulator/simulator.py, Copyright (c) 2025-2026 NVIDIA CORPORATION &
AFFILIATES, Apache License 2.0; the methods a simulator has to give and what they return are its, the code is not.

The physics is the shared library of nebenan_sim.c, see there and env.py: figures made by the library, their
bones dynamic bodies of Box3D, their joints driven by the springs of Box3D with a limit of torque, the motors of the
game. The physics runs on the cores of the CPU, one thread for each world of figures, and the trainer keeps the
graphics card for its network.

What a stiffness and a damping of ProtoMotions become: Box3D has the spring of a joint as cycles a second and a
damping ratio against the rotational mass of its two bodies. The cycles come from the rule of the library for a
stiffness in newton meters per radian, nbsim_hertz, and the ratio is the one that damps with the damping given,
damping times the angular frequency over twice the stiffness. A ball joint has one spring for its three coordinates,
so they need the same values.

The ground is the terrain of ProtoMotions as a mesh of triangles in every world, with its friction; Box3D takes the
root of the product of the frictions of the ground and of a shape of the figure, whatever combine mode the terrain
names.

Not there yet: loose things on the ground and things in the scene, projectiles that hit, torques as actions, and the
changed friction and masses of domain randomization. A viewer is not planned: the demo of Nebenan shows the figures."""
import math
import os
from dataclasses import dataclass, field
from typing import Dict, Optional, Tuple

import numpy as np
import torch

from protomotions.components.pose_lib import (
    compute_forward_kinematics_from_transforms,
    extract_transforms_from_qpos,
)
from protomotions.robot_configs.base import ControlType
from protomotions.simulator.base_simulator.config import (
    MarkerState,
    ProjectileConfig,
    SimBodyOrdering,
    SimParams,
    SimulatorConfig,
)
from protomotions.simulator.base_simulator.simulator import Simulator
from protomotions.simulator.base_simulator.simulator_state import (
    ObjectState,
    ResetState,
    RobotState,
    RootOnlyState,
    StateConversion,
)

from nebenan.env import Sim


@dataclass
class NebenanSimParams(SimParams):
    """fps: the steps of Box3D a second, None for twice the rate of the controller, 60 with 30, the rate of the game.
    substeps: those of Box3D in a step, 8 as in the game, see nbGetSubStepCount; test_sim.py holds them to those of the
    library, and until 26 December 2026 there were 4. worlds: the threads, 0 for one a core. library: the shared
    library of nebenan_sim.c, empty for NEBENAN_SIM_LIBRARY of the environment or the file beside run.py."""

    fps: Optional[int] = None
    substeps: int = 8
    worlds: int = 0
    library: str = ""
    # the action turns every joint on from where the motion has it, see residual.py
    residual: bool = False
    # the friction between a figure and the ground, a factor on that of the library drawn evenly from this range at
    # every reset of the figure, None for that of the library always, see nbsim_set_friction. The domain randomization
    # of ProtoMotions for friction sets ranges of shapes per combine mode and is not taken, see __init__.
    friction_range: Optional[Tuple[float, float]] = None
    # hits on single bones, as a game hits a figure a network drives, see nbsim_hit in nebenan_sim.c: a figure takes one
    # every hit_interval_range seconds, drawn evenly anew after each hit and at every reset, of hit_impulse_range newton
    # seconds, drawn evenly, on a bone drawn by its mass, from a level direction tilted up or down by at most 14 degrees,
    # across its center of mass by a spot drawn evenly in the reach of the bone: where it meets the surface of the bone,
    # with the lever that turns the bone as a hit in a game turns it.
    # None for none. They come and stop with the pushes of the domain randomization, which must be set: the evaluator
    # switches both off.
    hit_interval_range: Optional[Tuple[float, float]] = None
    hit_impulse_range: Tuple[float, float] = (10.0, 80.0)
    # the pushes of recordings, E16: the out.json of pushes_of.py, empty for none. A figure that follows a piece of a
    # motion recorded while a pole pushed the person is pushed as the person was, at the time of the motion, see
    # nebenan/pushes.py. They belong to the motion and come also where the pushes of the domain randomization are off.
    # Needs the control of nebenan.residual, which knows the motion of every figure.
    recorded_pushes: str = ""


@dataclass
class NebenanSimulatorConfig(SimulatorConfig):
    # ProtoMotions reads the name of a simulator out of this path, the third part from the end
    _target_: str = "nebenan.simulator.NebenanSimulator"
    sim: NebenanSimParams = field(default_factory=NebenanSimParams)
    # quaternions as x y z w
    w_last: bool = True


def register():
    """Makes the simulator nebenan known to the factory of ProtoMotions, which has the names of its own fixed"""
    from protomotions.simulator import factory

    from nebenan import faster, repeatable

    if getattr(factory, "_nebenan_registered", False):
        return
    faster.apply()
    repeatable.apply()
    known_class, known_config = factory.get_simulator_config_class, factory.simulator_config

    def get_simulator_config_class(simulator):
        return NebenanSimulatorConfig if simulator == "nebenan" else known_class(simulator)

    def simulator_config(simulator, robot_config, headless, num_envs, experiment_name):
        if simulator != "nebenan":
            return known_config(simulator, robot_config, headless, num_envs, experiment_name)
        params = getattr(robot_config.simulation_params, "nebenan", None) or NebenanSimParams()
        if params.fps is None:
            params.fps = 2 * robot_config.control_hz
        return NebenanSimulatorConfig(sim=params, headless=headless, num_envs=num_envs, experiment_name=experiment_name)

    factory.get_simulator_config_class = get_simulator_config_class
    factory.simulator_config = simulator_config
    factory._nebenan_registered = True


def library_path(given):
    if given:
        return given
    if os.environ.get("NEBENAN_SIM_LIBRARY"):
        return os.environ["NEBENAN_SIM_LIBRARY"]
    name = "nebenan_sim.dll" if os.name == "nt" else "libnebenan_sim.so"
    return os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), name)


class NebenanSimulator(Simulator):
    def __init__(self, config, robot_config, terrain, device, scene_lib, **_):
        randomization = config.domain_randomization
        for name in ("friction", "body_mass", "center_of_mass", "object_assets"):
            if randomization is not None and getattr(randomization, name, None) is not None:
                raise NotImplementedError("the simulator nebenan does not change %s by domain randomization" % name)
        if scene_lib.num_scenes() > 0:
            raise NotImplementedError("the simulator nebenan has no things in the scene yet")
        if robot_config.control.control_type != ControlType.BUILT_IN_PD:
            raise NotImplementedError("the simulator nebenan drives the joints by their springs: ControlType.BUILT_IN_PD")
        if not config.headless:
            print("the simulator nebenan has no viewer and runs without one")
            config.headless = True
        super().__init__(config=config, robot_config=robot_config, terrain=terrain, device=device, scene_lib=scene_lib)
        self._sim = None
        self._projectiles = None
        self._warned_projectiles = False
        self._recorded = None

    # setup

    def _create_simulation(self) -> None:
        params = self.config.sim
        worlds = params.worlds if params.worlds > 0 else (os.cpu_count() or 1)
        ground = {}
        if self.terrain is not None:
            # the ground of ProtoMotions as it gives it to IsaacGym and IsaacLab: the mesh of its terrain, flat or not
            vertices = np.array(self.terrain.vertices, dtype=np.float32)
            vertices[:, 2] += self.terrain.sim_config.height_offset
            ground = dict(friction=float(self.terrain.sim_config.static_friction), vertices=vertices,
                          triangles=np.asarray(self.terrain.triangles).astype(np.int32))
        self._sim = Sim(library_path(params.library), self.num_envs, worlds=max(1, min(worlds, self.num_envs)), **ground)
        # the factor on the friction of the library each figure has now, see friction_range
        self._friction_factor = np.ones(self.num_envs, np.float32)
        info = self.robot_config.kinematic_info
        counts = [len(axes) for axes in info.hinge_axes_map.values()]
        mine = [self._sim.bone_dofs(bone) for bone in range(1, self._sim.bodies)]
        if self._sim.bodies != info.num_bodies or mine != counts:
            raise ValueError("the model of the robot is not the humanoid of this library: its bodies or joints are others")
        self._check_model(info)
        self._set_springs(info)

    def _check_model(self, info) -> None:
        """Puts the first figure into a pose and sets its bodies beside those ProtoMotions computes for the model"""
        low, high = info.dof_limits_lower.detach().cpu().numpy(), info.dof_limits_upper.detach().cpu().numpy()
        dof_pos = np.clip(np.full(self._num_dof, 0.15, np.float32), 0.5 * low, 0.5 * high).astype(np.float32)[None]
        root_pos, root_rot = np.array([[0.3, -0.2, 1.5]], np.float32), np.array([[0.0, 0.0, 0.6, 0.8]], np.float32)
        zero3, zero = np.zeros((1, 3), np.float32), np.zeros((1, self._num_dof), np.float32)
        self._sim.reset([0], root_pos, root_rot, zero3, zero3, dof_pos, zero)
        qpos = torch.from_numpy(np.concatenate([root_pos, root_rot[:, [3, 0, 1, 2]], dof_pos], axis=1)).to(
            info.dof_limits_lower.device)
        _, mats = extract_transforms_from_qpos(info, qpos, qpos_is_exp_map_on_3dof_joints=True)
        pos, _ = compute_forward_kinematics_from_transforms(info, qpos[:, :3], mats)
        beside = float(np.abs(self._sim.body_pos[0] - pos[0].detach().cpu().numpy()).max())
        if beside > 1.0e-4:
            raise ValueError("the model of the robot is not the humanoid of this library: in a pose a body lies %.4f m "
                             "beside where the model has it; write the model again with export_mjcf" % beside)

    def _set_springs(self, info) -> None:
        control = self.robot_config.control.control_info
        bones = self._sim.bodies
        hertz, ratio, torque, armature = (np.zeros(bones, np.float32) for _ in range(4))
        start = 0
        for bone, count in enumerate([len(axes) for axes in info.hinge_axes_map.values()], start=1):
            values = [[control[name].require(key) for name in info.dof_names[start:start + count]]
                      for key in ("stiffness", "damping", "armature", "effort_limit")]
            start += count
            if any(max(v) - min(v) > 1.0e-6 * max(1.0, abs(max(v))) for v in values):
                raise ValueError("the simulator nebenan has one spring for the three coordinates of a ball joint: give "
                                 "them the same stiffness, damping, armature and effort limit (%s)" % info.body_names[bone])
            stiffness, damping, armature[bone], torque[bone] = (v[0] for v in values)
            hertz[bone] = self._sim.hertz(bone, stiffness, armature[bone])
            ratio[bone] = damping * 2.0 * math.pi * hertz[bone] / (2.0 * stiffness) if stiffness > 0.0 else 0.0
        self._sim.set_springs(hertz, ratio, torque, armature)
        # export_tracker.py writes them beside the network, the library sets them on a figure that tracks a motion
        self.spring_hertz, self.spring_ratio, self.spring_torque, self.spring_armature = hertz, ratio, torque, armature

    def _get_sim_body_ordering(self) -> SimBodyOrdering:
        # the bones of the library in their order are the bodies of the model in theirs, _create_simulation checked it
        info = self.robot_config.kinematic_info
        return SimBodyOrdering(body_names=list(info.body_names), dof_names=list(info.dof_names))

    def _get_simulator_dof_limits_for_verification(self) -> Tuple[torch.Tensor, torch.Tensor]:
        # The ranges of the model were written from the limits of the library by export_mjcf.c, three ranges for the
        # cone and twist of a ball joint. The shared library does not give them a second time, so this returns those of
        # the model and compares nothing.
        info = self.robot_config.kinematic_info
        return info.dof_limits_lower.to(self.device), info.dof_limits_upper.to(self.device)

    # stepping

    def physics(self):
        """What a file of a network says of the world and the figure it learnt in, see nbCreateTracker: steps a second,
        substeps of a step, the pull of gravity down, the height of a figure standing and the mass of its bones"""
        params = self.config.sim
        return [float(params.fps), float(params.substeps)] + self._sim.physics()

    def _physics_step(self) -> None:
        params = self.config.sim
        seconds = 1.0 / params.fps
        self._apply_recorded_pushes(seconds * self.decimation)
        if self._max_action_latency_ms > 0.0:
            for _ in range(self.decimation):
                self._apply_control()
                self._sim.step(seconds, params.substeps, 1)
        else:
            self._apply_control()
            self._sim.step(seconds, params.substeps, self.decimation)

    def _apply_recorded_pushes(self, seconds) -> None:
        """The forces of the pushes of recordings over the next step of the controller, see recorded_pushes"""
        path = getattr(self.config.sim, "recorded_pushes", "")
        if not path:
            return
        from nebenan import residual

        if residual.source is None:
            raise RuntimeError("the pushes of recordings need the control of nebenan.residual, see mimic_match8.py")
        reference = residual.source.inputs.reference
        if self._recorded is None:
            from nebenan.pushes import RecordedPushes

            info = self.robot_config.kinematic_info
            self._recorded = RecordedPushes(path, reference._motion.motion_lib.motion_files, list(info.body_names),
                                            float(self._sim.masses().sum()), self.device)
            print("pushes of recordings: %d of %d motions, %.0f N s on the figure in all" % (
                self._recorded.pushed, self._recorded.motions, self._recorded.impulse))
        self._sim.force(*self._recorded.forces(reference.ids, reference.times, seconds))

    def _apply_simulator_pd_targets(self, pd_targets: torch.Tensor) -> None:
        if not getattr(self.config.sim, "residual", False):
            self._sim.set_targets(pd_targets.detach().cpu().numpy())
            return
        from nebenan import residual

        if residual.source is None:
            raise RuntimeError("a residual simulator needs the control of nebenan.residual, see mimic_match8.py")
        # the bodies of the motion in the order and the axes of the simulator, which are those of the model; the
        # coordinates came through dof_convert_to_sim already
        rotations = residual.source.reference_rotations()[:, self.data_conversion.body_convert_to_sim]
        self._sim.set_targets_on(rotations.detach().cpu().numpy(), pd_targets.detach().cpu().numpy())

    def _apply_simulator_torques(self, torques: torch.Tensor) -> None:
        raise NotImplementedError("the simulator nebenan drives the joints by their springs: ControlType.BUILT_IN_PD")

    def _set_simulator_env_state(self, new_states: ResetState, new_object_states=None, env_ids=None) -> None:
        ids = np.arange(self.num_envs) if env_ids is None else env_ids.detach().cpu().numpy()
        rows = [getattr(new_states, name).detach().cpu().numpy()
                for name in ("root_pos", "root_rot", "root_vel", "root_ang_vel", "dof_pos", "dof_vel")]
        self._sim.reset(ids, *rows)
        low_high = self.config.sim.friction_range
        if low_high is not None:
            low, high = float(low_high[0]), float(low_high[1])
            self._friction_factor[ids] = low + (high - low) * torch.rand(len(ids)).numpy()
            self._sim.set_friction(ids, self._friction_factor[ids])

    # An evaluation of ProtoMotions saves the state of every figure, resets them all and puts them back after it with
    # reset_envs, which draws their friction again. The factors go with the state, so that a figure goes on after an
    # evaluation with the friction it had before: until 14 December 2026 every figure in training got another in the
    # middle of its episode at every evaluation.

    def save_backend_state(self):
        return {"friction_factor": torch.from_numpy(self._friction_factor.copy())}

    def restore_backend_state(self, state) -> None:
        if set(state) != {"friction_factor"}:
            raise ValueError("not a state of the simulator nebenan: %s" % sorted(state))
        self._friction_factor[:] = state["friction_factor"].numpy()
        if self.config.sim.friction_range is not None:
            self._sim.set_friction(np.arange(self.num_envs), self._friction_factor)

    def _apply_root_velocity_impulse(self, linear_velocity, angular_velocity, env_ids) -> None:
        self._sim.push(env_ids.detach().cpu().numpy(), linear_velocity.detach().cpu().numpy(),
                       angular_velocity.detach().cpu().numpy())

    # hits, see hit_interval_range of NebenanSimParams

    def _init_push_randomization(self) -> None:
        super()._init_push_randomization()
        self._hit_next_time = None
        if self.config.sim.hit_interval_range is None:
            return
        if not self._has_push_randomization:
            raise ValueError("hits on bones come with the pushes of the domain randomization, and there are none")
        self._hit_weights = torch.tensor(self._sim.masses(), dtype=torch.float, device=self.device)
        self._hit_next_time = torch.zeros(self.num_envs, device=self.device)
        self._schedule_hit(torch.arange(self.num_envs, device=self.device))

    def _schedule_hit(self, env_ids) -> None:
        low, high = (float(v) for v in self.config.sim.hit_interval_range)
        self._hit_next_time[env_ids] = (self._simulation_time[env_ids] + low +
                                        (high - low) * torch.rand(len(env_ids), device=self.device))

    def _apply_push_if_due(self) -> None:
        super()._apply_push_if_due()
        if getattr(self, "_hit_next_time", None) is None or not self._push_enabled:
            return
        due = torch.where(self._simulation_time >= self._hit_next_time)[0]
        count = len(due)
        if count == 0:
            return
        bones = torch.multinomial(self._hit_weights, count, replacement=True)
        low, high = (float(v) for v in self.config.sim.hit_impulse_range)
        size = low + (high - low) * torch.rand(count, device=self.device)
        angle = 2.0 * math.pi * torch.rand(count, device=self.device)
        rise = 0.5 * torch.rand(count, device=self.device) - 0.25
        direction = torch.stack([torch.cos(angle), torch.sin(angle), rise], dim=1)
        direction = direction / direction.norm(dim=1, keepdim=True)
        across = torch.sqrt(torch.rand(count, device=self.device))
        turn = 2.0 * math.pi * torch.rand(count, device=self.device)
        spots = torch.stack([across * torch.cos(turn), across * torch.sin(turn)], dim=1)
        self._sim.hit(due.cpu().numpy(), bones.cpu().numpy(), (direction * size[:, None]).cpu().numpy(),
                      spots.cpu().numpy())
        self._schedule_hit(due)

    def reset_envs(self, new_states, new_object_states=None, env_ids=None) -> None:
        super().reset_envs(new_states, new_object_states, env_ids)
        if getattr(self, "_hit_next_time", None) is not None and self._push_enabled:
            self._schedule_hit(torch.arange(self.num_envs, device=self.device) if env_ids is None else env_ids)

    # reading

    def _rows(self, array, env_ids) -> torch.Tensor:
        if env_ids is not None:
            array = array[env_ids.detach().cpu().numpy()]
        return torch.tensor(array, dtype=torch.float32, device=self.device)

    def _get_simulator_root_state(self, env_ids=None) -> RootOnlyState:
        sim = self._sim
        return RootOnlyState(
            root_pos=self._rows(sim.body_pos[:, 0], env_ids),
            root_rot=self._rows(sim.body_rot[:, 0], env_ids),
            root_vel=self._rows(sim.body_vel[:, 0], env_ids),
            root_ang_vel=self._rows(sim.body_spin[:, 0], env_ids),
            state_conversion=StateConversion.SIMULATOR,
        )

    def _get_simulator_bodies_state(self, env_ids=None) -> RobotState:
        sim = self._sim
        return RobotState(
            rigid_body_pos=self._rows(sim.body_pos, env_ids),
            rigid_body_rot=self._rows(sim.body_rot, env_ids),
            rigid_body_vel=self._rows(sim.body_vel, env_ids),
            rigid_body_ang_vel=self._rows(sim.body_spin, env_ids),
            state_conversion=StateConversion.SIMULATOR,
        )

    def _get_simulator_dof_state(self, env_ids=None) -> RobotState:
        return RobotState(
            dof_pos=self._rows(self._sim.dof_pos, env_ids),
            dof_vel=self._rows(self._sim.dof_vel, env_ids),
            state_conversion=StateConversion.SIMULATOR,
        )

    def _get_simulator_dof_forces(self, env_ids=None) -> RobotState:
        # the torque of the spring of every joint in the last step of Box3D, 0 after a reset until a step
        return RobotState(dof_forces=self._rows(self._sim.dof_force, env_ids), state_conversion=StateConversion.SIMULATOR)

    def _get_simulator_contact_forces(self) -> torch.Tensor:
        layout = self.contact_layout
        if list(layout.partner_index) != ["terrain"]:
            raise NotImplementedError("the simulator nebenan reads the force of the ground on a body, contact_partners "
                                      "['terrain'], not that of %s" % [n for n in layout.partner_index if n != "terrain"])
        forces = self._sim.body_force[:, list(layout.common_body_ids)]
        return torch.tensor(forces[:, :, None, :], dtype=torch.float32, device=self.device)

    def _get_simulator_object_root_state(self, env_ids=None) -> ObjectState:
        return ObjectState(state_conversion=StateConversion.SIMULATOR)

    # projectiles: kept as places only, they hit nothing

    def _create_projectiles(self, config: ProjectileConfig) -> None:
        count = config.num_projectiles
        self._projectiles = (torch.zeros(self.num_envs, count, 3, device=self.device),
                             torch.zeros(self.num_envs, count, 4, device=self.device))
        self._projectiles[1][..., 3] = 1.0

    def _set_projectile_root_states(self, proj_indices, positions, rotations_xyzw, velocities, ang_velocities,
                                    env_ids) -> None:
        if not self._warned_projectiles:
            print("the simulator nebenan has no projectiles yet: a thrown one hits nothing")
            self._warned_projectiles = True
        self._projectiles[0][env_ids, proj_indices] = positions
        self._projectiles[1][env_ids, proj_indices] = rotations_xyzw

    def _get_projectile_positions_rotations(self) -> tuple:
        return self._projectiles

    # no window

    def _write_viewport_to_file(self, file_name: str) -> None:
        raise NotImplementedError("the simulator nebenan has no viewer")

    def _init_camera(self) -> None:
        pass

    def _update_simulator_markers(self, markers_state: Optional[Dict[str, MarkerState]] = None) -> None:
        pass

    def close(self) -> None:
        if self._sim is not None:
            self._sim.close()
            self._sim = None
        super().close()
