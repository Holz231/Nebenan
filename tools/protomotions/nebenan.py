# nebenan.py: the humanoid of Nebenan as a robot of ProtoMotions, after its own configuration of the SMPL body,
# protomotions/robot_configs/smpl.py, Copyright (c) 2025-2026 NVIDIA CORPORATION & AFFILIATES, licensed under the
# Apache License 2.0, https://www.apache.org/licenses/LICENSE-2.0. Changed: the bodies and joints are those of the
# humanoid of Nebenan, its model file, its root height, and the armature moved here from the model file. Copy it to
# protomotions/robot_configs/nebenan.py of a checkout of ProtoMotions, and tools/protomotions/nebenan_humanoid.xml to
# protomotions/data/assets/mjcf/; the name of the file is the name of the robot, --robot-name nebenan. See README.md
# beside this file.
#
# The body, its joints, their ranges and the most torque on each come from the model file, which export_mjcf.c writes
# from the library. Here is what belongs to the trainer: how stiff and how damped its motors hold a joint, by part of
# the body as ProtoMotions has them for its SMPL body, the same armature on every joint, which keeps stiff motors on
# light bones steady, and how fast the simulators step.

from protomotions.robot_configs.base import (
    RobotConfig,
    RobotAssetConfig,
    ControlConfig,
    ControlType,
    SimulatorParams,
)
from protomotions.simulator.isaacgym.config import IsaacGymSimParams
from protomotions.simulator.isaaclab.config import (
    IsaacLabSimParams,
    IsaacLabPhysXParams,
)
from protomotions.simulator.mujoco.config import MujocoSimParams
from protomotions.components.pose_lib import ControlInfo
from typing import List, Dict, Tuple
from dataclasses import dataclass, field


@dataclass
class NebenanRobotConfig(RobotConfig):
    # x ahead, as export_mjcf.c writes the model
    semantic_forward_axis_xy: Tuple[float, float] = (1.0, 0.0)

    trackable_bodies_subset: List[str] = field(
        default_factory=lambda: [
            "pelvis",
            "foot_left",
            "foot_right",
            "hand_left",
            "hand_right",
            "head",
        ]
    )
    # the feet are the only bodies that may touch the ground
    non_termination_contact_bodies: List[str] = field(
        default_factory=lambda: ["foot_left", "foot_right"]
    )

    common_naming_to_robot_body_names: Dict[str, str] = field(
        default_factory=lambda: {
            "all_left_foot_bodies": ["foot_left"],
            "all_right_foot_bodies": ["foot_right"],
            "all_left_hand_bodies": ["hand_left"],
            "all_right_hand_bodies": ["hand_right"],
            "head_body_name": ["head"],
            "torso_body_name": ["chest"],
        }
    )
    # the root of the model with its legs straight and its soles on the ground
    default_root_height: float = 0.98

    asset: RobotAssetConfig = field(
        default_factory=lambda: RobotAssetConfig(
            asset_file_name="mjcf/nebenan_humanoid.xml",
            max_linear_velocity=1000.0,
            max_angular_velocity=1000.0,
            angular_damping=0.0,
            linear_damping=0.0,
        )
    )

    control: ControlConfig = field(
        default_factory=lambda: ControlConfig(
            control_type=ControlType.BUILT_IN_PD,
            override_control_info={
                "(thigh|shin|foot)_.*": ControlInfo(
                    stiffness=800,
                    damping=80,
                    armature=0.02,
                    velocity_limit=100,
                ),
                "(belly|ribs|lower_chest|chest)_.*": ControlInfo(
                    stiffness=1000,
                    damping=100,
                    armature=0.02,
                    velocity_limit=100,
                ),
                "(neck|head|upper_arm|forearm)_.*": ControlInfo(
                    stiffness=500,
                    damping=50,
                    armature=0.02,
                    velocity_limit=100,
                ),
                "hand_.*": ControlInfo(
                    stiffness=300,
                    damping=30,
                    armature=0.02,
                    velocity_limit=100,
                ),
            },
        )
    )

    # every second step of the library, which steps 60 times a second
    control_hz: int = 30
    simulation_params: SimulatorParams = field(
        default_factory=lambda: SimulatorParams.humanoid(
            30,
            isaacgym=IsaacGymSimParams(fps=60),
            isaaclab=IsaacLabSimParams(
                fps=120,
                physx=IsaacLabPhysXParams(
                    num_position_iterations=4,
                    num_velocity_iterations=4,
                    max_depenetration_velocity=1,
                ),
            ),
            mujoco=MujocoSimParams(fps=960, integrator="implicitfast"),
        )
    )
