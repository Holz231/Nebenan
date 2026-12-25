"""export_tracker.py: writes a network that ProtoMotions trained with the simulator nebenan to track motions as a file
the library computes, nbCreateTracker, F99 in the roadmap, and a motion of its motion file as a file the library plays
to it; and checks on the way that the library computes what ProtoMotions computes. Run from the root of a checkout of
ProtoMotions, in its environment, through run.py, which makes the simulator nebenan known:

  python <Nebenan>/tools/protomotions/sim/run.py <Nebenan>/tools/protomotions/export_tracker.py \
      --checkpoint results/nebenan_mimic/last.ckpt --out tracker.bin --motion-out motion.bin --motion 0 --check 150

The network is built as ProtoMotions builds it for inference, from the configuration saved beside the checkpoint, on
the processor. The file of the network, every number little-endian, int32 or float32:
  "NBTRACK1"; version 3, or 4 for a network that gives corrections on the motion, bodies, joint coordinates, inputs,
  anchor body, layers; the width of every layer from the inputs to the outputs; the decisions a second, how far a
  normalized input may go and how high above the first frame of its motion ProtoMotions starts a figure,
  ref_respawn_offset; the steps a second and substeps of a step of the simulator, the pull of gravity down, the height
  of a figure standing and the mass of its bones, which the library checks against its world and figure (versions 1
  and 2, until 13 December 2026, do not have these five); mean and spread of every input; offset
  and scale of every joint coordinate; the cycles a second, damping ratio, most torque and armature of the spring of the
  joint of every body, as the simulator gave them; then of every layer its weights, for every input all its outputs,
  and its biases.
The file of the motion, frames at the decisions a second, so the library reads every frame as ProtoMotions sampled it:
  "NBMOTION"; version 1, bodies, frames; frames a second, the height of the ground; then of every frame and body thirteen
  numbers in the axes of the library, y up and z ahead: place, rotation as x y z w, velocity of the origin, angular
  velocity.

A network may see its motion one, two or three decisions ahead (mimic_match8.py since 25 December 2026: three), which
the library tells by the number of its inputs; the poses after the first come after all else it sees.

--check n plays the motion n decisions long in ProtoMotions with the network and at every decision lets the library
compute from the bodies and the motion ProtoMotions has what the network sees, what it gives out and where the joints
go, and prints the largest differences; and how far the motion ProtoMotions shows the network lies from the file. Where
the motions of the training went after their figures, see sim/nebenan/residual.py, it does so here too, but with --dump,
as nebenan_track_check plays it fixed in the world."""
import argparse
import math
import os
import struct
import sys
from dataclasses import replace
from pathlib import Path

import numpy as np
import torch

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "sim"))
from nebenan import simulator as nebenan_simulator  # noqa: E402

IN_KEYS = ["max_coords_obs", "mimic_target_poses", "previous_actions"]

# What a network that sees more than one pose of its motion sees after all that, the poses after the first; and how many
# the library can show it, NB_TRACK_LEAD + 1 in src/figure.h
LATER_KEY = "later_poses"
MOST_POSES = 3


def parse():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--checkpoint", required=True, help="last.ckpt of a training with the simulator nebenan")
    parser.add_argument("--out", required=True, help="the file of the network")
    parser.add_argument("--motion-out", default=None, help="the file of a motion, none without")
    parser.add_argument("--motion", type=int, default=0, help="which motion of the motion file")
    parser.add_argument("--motion-file", default=None, help="another motion file than that of the training")
    parser.add_argument("--check", type=int, default=150, help="decisions of the check, 0 for none")
    parser.add_argument("--dump", default=None, help="writes the bodies of the check at every decision, place and "
                        "rotation in the axes of the library and moved back onto the motion of the file, as numpy "
                        "[decisions, bodies, 7], to lay them beside those nebenan_track_check writes; the motion lies "
                        "fixed in the world then")
    return parser.parse_args()


def build(args):
    """The environment with one figure and the agent with the network, as protomotions/launch/inference.py builds them"""
    from lightning.fabric import Fabric
    from protomotions.utils.experiment_configs import load_experiment_configs_from_checkpoint
    from protomotions.utils.fabric_config import FabricConfig
    from protomotions.utils.hydra_replacement import get_class
    from protomotions.utils.inference_utils import derive_inference_configs, recipe_hooks
    from protomotions.utils.component_builder import build_env_from_configs

    checkpoint = Path(args.checkpoint)
    training = load_experiment_configs_from_checkpoint(checkpoint)
    simulator = training.simulator._target_.split(".")[-3]
    if simulator != "nebenan":
        sys.exit("the network was trained with the simulator %s, the library has the springs of nebenan" % simulator)
    overrides = {"simulator.num_envs": 1, "simulator.headless": True}
    if args.motion_file is not None:
        overrides["motion_lib.motion_file"] = args.motion_file
        overrides["motion_lib.motion_file_shard_indices"] = None
    hook_args = argparse.Namespace(checkpoint=str(checkpoint), simulator="nebenan", num_envs=1, headless=True,
                                   motion_file=args.motion_file, scenes_file=None, overrides=[], inference_config=None,
                                   full_eval=False)
    view = derive_inference_configs(training, hook_args, overrides, recipe_hooks(checkpoint.parent, None))
    fabric = Fabric(**FabricConfig(accelerator="cpu", devices=1, num_nodes=1, loggers=[], callbacks=[]).as_kwargs())
    fabric.launch()
    env = build_env_from_configs(view, fabric.device)
    agent = get_class(view.agent._target_)(config=view.agent, env=env, fabric=fabric, root_dir=checkpoint.parent)
    agent.setup(training=False)
    agent.load(str(checkpoint), load_env=False, load_training_state=False, for_inference=True)
    agent.eval()
    return view, env, agent


def network(agent):
    """Normalization and layers of the network, refused if it is built of anything the library does not compute"""
    from protomotions.agents.common.config import ModuleOperationForwardConfig

    actor = agent.model._actor
    mu = actor.mu
    cfg = mu.config
    keys = list(cfg.in_keys)
    if keys not in (IN_KEYS, IN_KEYS + [LATER_KEY]):
        sys.exit("the network sees %s, the library computes %s and maybe %s" % (keys, IN_KEYS, LATER_KEY))
    if actor.config.mu_key != cfg.out_keys[0] or cfg.output_activation is not None:
        sys.exit("the output of the network is not the last layer as it is")
    if len(cfg.module_operations) != 1 or not isinstance(cfg.module_operations[0], ModuleOperationForwardConfig):
        sys.exit("the network reshapes its inputs, the library does not")
    if not cfg.normalize_obs:
        sys.exit("the network does not normalize its inputs, the library does")
    norm = mu.norm.running_obs_norm
    if norm.clamp_value is None:
        sys.exit("the network does not hold its normalized inputs within a clamp, the library does")
    mean = norm.mean.detach().cpu().float()
    spread = torch.sqrt(norm.var.detach().cpu().float() + norm.epsilon)
    modules = list(mu.mlp)
    layers = []
    for i, module in enumerate(modules):
        if i % 2 == 0:
            if not isinstance(module, torch.nn.Linear):
                sys.exit("layer %d of the network is %s, the library computes linear layers" % (i, module))
            layers.append((module.weight.detach().cpu().float().t().contiguous(), module.bias.detach().cpu().float()))
        elif not isinstance(module, torch.nn.ReLU) or i == len(modules) - 1:
            sys.exit("between the layers the network has %s, the library a ramp, ReLU" % module)
    return dict(mean=mean, spread=spread, clamp=float(norm.clamp_value), layers=layers, keys=keys)


def actions(view):
    """Offset and scale of every joint coordinate, as the action of ProtoMotions spreads the output over them"""
    from protomotions.envs.action.action_functions import normalized_pd_fixed_gains_action

    config = view.env.action_config
    params = config.params
    if config.fn is not normalized_pd_fixed_gains_action or params.get("action_transform") != "tanh":
        sys.exit("the network acts through %s, the library bends the output by tanh into the range of the joints"
                 % config.fn.__name__)
    return params["pd_action_offset"].detach().cpu().float(), params["pd_action_scale"].detach().cpu().float()


def poses_seen(inputs, bones, dofs):
    """How many poses of its motion a network with so many inputs sees, as nbCreateTracker tells it; 0 for no network"""
    later, rest = divmod(inputs - (1 + 15 * bones - 3 + 24 * bones + dofs), 18 * bones)
    return later + 1 if rest == 0 and 0 <= later < MOST_POSES else 0


def floats(*arrays):
    return b"".join(np.ascontiguousarray(np.asarray(a, dtype=np.float32).reshape(-1)).astype("<f4").tobytes()
                    for a in arrays)


def write_network(path, net, offset, scale, sim, hertz_rate, lift, anchor, residual=False, physics=None):
    bones = len(sim.spring_hertz)
    dofs = len(offset)
    sizes = [net["layers"][0][0].shape[0]] + [weights.shape[1] for weights, _ in net["layers"]]
    inputs = sizes[0]
    if poses_seen(inputs, bones, dofs) == 0 or sizes[-1] != dofs:
        takes = [1 + 15 * bones - 3 + 24 * bones + dofs + 18 * bones * later for later in range(MOST_POSES)]
        sys.exit("the network has %d inputs and %d outputs, the library expects one of %s and %d"
                 % (inputs, sizes[-1], takes, dofs))
    # version 4 and 2: the output turns every joint on from where the motion has it, see sim/nebenan/residual.py;
    # versions 3 and 4 say the world and the figure, see sim.physics
    physics = sim.physics() if physics is None else physics
    version = (4 if residual else 3) if physics else (2 if residual else 1)
    data = b"NBTRACK1" + struct.pack("<6i", version, bones, dofs, inputs, anchor, len(net["layers"]))
    data += struct.pack("<%di" % len(sizes), *sizes)
    data += floats([hertz_rate, net["clamp"], lift], physics, net["mean"], net["spread"], offset, scale,
                   sim.spring_hertz, sim.spring_ratio, sim.spring_torque, sim.spring_armature)
    for weights, biases in net["layers"]:
        data += floats(weights, biases)
    Path(path).write_bytes(data)
    return data


def to_library(v):
    """Vectors of the model, x ahead, y left, z up, in the axes of the library, y up, z ahead"""
    return v[..., [1, 2, 0]]


def motion_frames(env, motion, hertz_rate):
    """The motion at every decision, bodies in the axes of the model: [frames, bodies, 13]. A motion with a frame at
    every decision gives its frames as they are: between two frames that hardly differ in a rotation the blending of
    ProtoMotions gives their middle wherever between them the time lies, quat_slerp in protomotions/utils/rotations.py,
    so the network saw such a rotation up to half a frame off. Another motion is sampled as ProtoMotions samples it."""
    lib = env._motion.motion_lib
    length = float(lib.motion_lengths[motion])
    count = int(math.floor(length * hertz_rate + 1.0e-4)) + 1
    ids = torch.full((count,), motion, dtype=torch.long, device=lib.motion_lengths.device)
    if abs(float(lib.motion_dt[motion]) * hertz_rate - 1.0) < 1.0e-5 and int(lib.motion_num_frames[motion]) == count:
        state = lib.get_motion_state_exact_frame(ids, torch.arange(count, dtype=torch.long, device=ids.device))
    else:
        print("motion %d has frames %.4f s apart, not one at every decision: sampled as ProtoMotions samples it"
              % (motion, float(lib.motion_dt[motion])))
        times = torch.arange(count, dtype=torch.float32, device=ids.device) / hertz_rate
        state = lib.get_motion_state(ids, times)
    parts = [state.rigid_body_pos, state.rigid_body_rot, state.rigid_body_vel, state.rigid_body_ang_vel]
    return torch.cat([p.detach().cpu().float() for p in parts], dim=-1).numpy()


def write_motion(path, frames, hertz_rate, ground):
    count, bones, _ = frames.shape
    library = np.concatenate([to_library(frames[..., 0:3]), to_library(frames[..., 3:6]), frames[..., 6:7],
                              to_library(frames[..., 7:10]), to_library(frames[..., 10:13])], axis=-1)
    data = b"NBMOTION" + struct.pack("<3i", 1, bones, count) + floats([hertz_rate, ground], library)
    Path(path).write_bytes(data)


def body_rows(ctx, prefix):
    parts = [ctx[prefix + name] for name in ("rigid_body_pos", "rigid_body_rot", "rigid_body_vel", "rigid_body_ang_vel")]
    return torch.cat([p.detach().cpu().float() for p in parts], dim=-1)


def start(env, motion, frames, anchor):
    """Puts the figure into the first frame of the motion, as ProtoMotions starts an episode there. ProtoMotions moves
    the motion to where it puts the figure on its terrain, a shift the same for every body; returns the observations,
    that shift and the height of the ground under the root."""
    manager = env._motion.motion_manager
    manager.motion_ids[:] = motion
    manager.motion_times[:] = 0.0
    obs, _ = env.reset(disable_motion_resample=True)
    ctx = env.context
    reference = ctx["mimic.ref_state.rigid_body_pos"][0].detach().cpu().float().numpy()
    shift = reference[anchor] - frames[0][anchor, 0:3]
    return obs, shift, float(ctx["current.ground_heights"].reshape(-1)[0])


def hold_motion(env):
    """Lets the motion lie fixed in the world, also where those of the training went after their figures"""
    control = env.control_manager.components["mimic"]
    if getattr(control.config, "follow", False):
        control.config = replace(control.config, follow=False)


def check(env, agent, sim, net, frames, obs, shift, decisions, offset, scale, hertz_rate, dump=None):
    """Plays the motion from its start with the network in ProtoMotions and lets the library decide beside it"""
    dofs = len(offset)
    poses = []
    seen_poses = poses_seen(net["mean"].numel(), frames.shape[1], dofs)
    offsets = env._spawn.respawn_root_offset
    began = offsets[0, :2].detach().cpu().float().numpy().copy()
    previous = np.zeros(dofs, np.float32)
    worst = dict(seen=0.0, normalized=0.0, action=0.0, targets=0.0, motion=0.0)
    mean, spread, clamp = net["mean"].numpy(), net["spread"].numpy(), net["clamp"]

    def normalized(x):
        return np.clip((x - mean) / spread, -clamp, clamp)

    lost = None
    key = agent.model.deployable_action_key
    for k in range(decisions):
        ctx = env.context
        bodies = body_rows(ctx, "current.")[0].numpy()
        shown = torch.cat([ctx["mimic." + name][:, :seen_poses].detach().cpu().float()
                           for name in ("future_pos", "future_rot", "future_vel", "future_ang_vel")], dim=-1)[0].numpy()
        ahead = shown[0]
        went = offsets[0, :2].detach().cpu().float().numpy() - began
        ground = float(ctx["current.ground_heights"].reshape(-1)[0])
        reference = ctx["mimic.ref_state.rigid_body_pos"][0].detach().cpu().float().numpy()
        error = float(np.linalg.norm(bodies[:, 0:3] - reference, axis=-1).max())
        if lost is None and error > 0.5:
            lost = k
        if dump:
            poses.append(np.concatenate([to_library(bodies[:, 0:3] - shift), to_library(bodies[:, 3:6]),
                                         bodies[:, 6:7]], axis=-1))

        agent.pre_collect_step(k)
        obs_td = agent.obs_dict_to_tensordict(agent.add_agent_info_to_obs(obs))
        with torch.no_grad():
            outs = agent.inference_step(obs_td)
        mu = outs[key]
        seen_torch = torch.cat([obs_td[name].reshape(1, -1) for name in net["keys"]], dim=-1)[0].detach().cpu().float()
        targets_torch = offset + scale * torch.tanh(mu[0].detach().cpu().float())

        seen, action, targets = sim.tracker_act(bodies, shown, ground, previous)
        worst["seen"] = max(worst["seen"], float(np.abs(seen - seen_torch.numpy()).max()))
        worst["normalized"] = max(worst["normalized"],
                                  float(np.abs(normalized(seen) - normalized(seen_torch.numpy())).max()))
        worst["action"] = max(worst["action"], float(np.abs(action - mu[0].detach().cpu().float().numpy()).max()))
        worst["targets"] = max(worst["targets"], float(np.abs(targets - targets_torch.numpy()).max()))
        if k + 1 < len(frames):
            moved = frames[k + 1].copy()
            moved[:, 0:3] += shift
            moved[:, 0:2] += went
            apart = np.abs(ahead - moved)
            # the rotations as the angle between them: q and -q are the same rotation, the slerp of ProtoMotions keeps
            # the sign of the earlier frame where the file turns it, and its blend in float32 is up to 4.3e-5 off length
            # 1, which as a dot of unit length would read as 1.07 degrees
            a, b = ahead[:, 3:7].astype(np.float64), moved[:, 3:7].astype(np.float64)
            dots = np.minimum(np.abs(np.sum(a * b, axis=-1)) / (np.linalg.norm(a, axis=-1) * np.linalg.norm(b, axis=-1)), 1.0)
            turned = float(np.degrees(2.0 * np.arccos(dots)).max())
            parts = [apart[:, 0:3].max(), turned, apart[:, 7:10].max(), apart[:, 10:13].max()]
            worst["motion"] = np.maximum(worst["motion"], parts)
        previous = mu[0].detach().cpu().float().numpy()
        obs, _, dones, _, _ = env.step(mu)
        if bool(dones.reshape(-1)[0]):
            print("ProtoMotions ended the episode after %d decisions" % (k + 1))
            break
    print("library beside ProtoMotions over %d decisions, largest differences:" % (k + 1))
    print("  inputs %.3g, normalized %.3g, output %.3g, joint targets %.3g rad" % (
        worst["seen"], worst["normalized"], worst["action"], worst["targets"]))
    print("  the motion ProtoMotions shows the network against the file, moved by (%.3f, %.3f, %.4f) m: places %.3g "
          "m, rotations %.3g degrees, velocities %.3g m/s, angular velocities %.3g rad/s (rotations: the blending of two "
          "frames that hardly differ, see motion_frames)" % (*shift, *worst["motion"]))
    if np.any(went != 0.0):
        print("  the motion went %.2f m after its figure over the ground until then" % float(np.linalg.norm(went)))
    print("  in ProtoMotions the figure %s" % (
        "stays within 0.5 m of the motion" if lost is None else "lies more than 0.5 m from the motion after %d "
        "decisions, %.2f s" % (lost, lost / hertz_rate)))
    if dump:
        np.save(dump, np.asarray(poses, np.float32))
    return worst


def main():
    args = parse()
    nebenan_simulator.register()
    view, env, agent = build(args)
    sim = env.simulator._sim
    hertz_rate = float(view.robot.control_hz)
    if abs(env.dt * hertz_rate - 1.0) > 1.0e-6:
        sys.exit("the environment steps %.6f s, not one decision of %g a second" % (env.dt, hertz_rate))
    ctx = env.context
    anchor = int(ctx["current.anchor_idx"])
    if int(ctx["mimic.anchor_idx"]) != anchor:
        sys.exit("the network sees the bodies and the motion from two different anchor bodies")
    net = network(agent)
    offset, scale = actions(view)
    # ProtoMotions starts an episode with the figure this high above the first frame of the motion
    lift = float(view.env.ref_respawn_offset)
    residual = bool(getattr(env.simulator.config.sim, "residual", False))
    data = write_network(args.out, net, offset, scale, env.simulator, hertz_rate, lift, anchor, residual)
    poses = poses_seen(len(net["mean"]), len(env.simulator.spring_hertz), len(offset))
    steps = tuple(env.control_manager.components["mimic"].config.future_steps)[:poses]
    if steps != tuple(range(1, poses + 1)) or (LATER_KEY in net["keys"]) != (poses > 1):
        os.remove(args.out)
        sys.exit("the network sees its motion %s decisions ahead, the library shows it 1 to %d" % (steps, MOST_POSES))
    if residual:
        print("the network gives corrections on the motion: version 4")
    print("the network sees %d pose%s of its motion" % (poses, "" if poses == 1 else "s"))
    print("network %s: %d inputs, layers %s, %d joint coordinates, %.1f MB" % (
        args.out, net["layers"][0][0].shape[0], [w.shape[1] for w, _ in net["layers"]], len(offset),
        len(data) / 1.0e6))
    if sim.load_tracker(data) == 0:
        sys.exit("the library does not take the network it was written for")

    motions = env._motion.motion_lib.num_motions()
    if not 0 <= args.motion < motions:
        sys.exit("the motion file has %d motions, not motion %d" % (motions, args.motion))
    frames = motion_frames(env, args.motion, hertz_rate)
    obs, shift, ground = start(env, args.motion, frames, anchor)
    if args.motion_out:
        # the ground where it lies under the motion as the file has it
        write_motion(args.motion_out, frames, hertz_rate, ground - float(shift[2]))
        print("motion %s: motion %d of %d, %d frames, %.2f s, the ground at %.4f m" % (
            args.motion_out, args.motion, motions, len(frames), (len(frames) - 1) / hertz_rate, ground - shift[2]))
    if args.check > 0:
        if args.dump:
            hold_motion(env)
        check(env, agent, sim, net, frames, obs, shift, args.check, offset, scale, hertz_rate, args.dump)
    if hasattr(env.simulator, "shutdown"):
        env.simulator.shutdown()


if __name__ == "__main__":
    main()
