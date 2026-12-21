"""range_reset.py motions.pt recipe envs rounds: whether the ranges of the model of the training, a box of three hinges
where the library has its limits of twist and swing, cut poses in training. Builds the environment of the recipe for
the robot nebenan with the simulator nebenan on the CPU, as smoke_env.py does, and prints every place the ranges reach
in it: the noise of a reset, which clamps the joint coordinates to them, resets from a fall, terminations and rewards,
and the action, whose scale comes from them. Then resets all figures rounds times where the motion library puts them
and compares the joint coordinates of the simulator right after the reset with those of the motion, split by whether a
joint of the frame lies past its range: in the coordinates of ProtoMotions (a ball joint as its rotation vector, so
that the ranges are compared with them as the clamp of a reset would), and as the three hinges x, y and z of the
model one after the other (as range_npz.py measures). Beside it what a clamp to the ranges would have changed, the
size this comparison would show if one cut. The starts are drawn without a fixed seed, so the counts differ from
run to run. Run through sim/run.py from the root of a checkout of ProtoMotions, as
  NEBENAN_SIM_LIBRARY=<Nebenan>/build-sim/bin/libnebenan_sim.so .venv/bin/python <Nebenan>/tools/protomotions/sim/run.py
      <Nebenan>/tools/measure/range_reset.py ~/v8d/bank.pt <Nebenan>/tools/protomotions/mimic_match8.py 256 8

21 December 2026, recipe mimic_match8.py, the four kinds of the motions of 8d (cmu, crowd, style, bank), 256 figures
set 8 times each, 8192 starts: no noise at a reset, no resets from a fall, only the termination at 0.5 m and rewards on
bodies, the offset of the action 0 and the simulator residual. In 1762 starts a joint lay past its range as hinges, in
870 in the coordinates of ProtoMotions; the simulator was at most 0.00003 degrees from the motion there as in all
others, where a clamp to the ranges would have turned a joint by up to 66 degrees (the left hand in 100STYLE). See
"Kugelgelenke nach einem Sprung der Bank" in docs/Roadmap.md."""
import sys

import torch

from protomotions.envs import component_manager
from protomotions.tests.support import recipe_stages as stages
from protomotions.utils.config_builder import build_experiment

component_manager.TORCH_COMPILE_AVAILABLE = False
SLACK = 1.0e-4
DEG = 180.0 / 3.141592653589793


def quat_of_vector(v):
    """Rotation vectors [..., 3] as quaternions x y z w"""
    angle = v.norm(dim=-1, keepdim=True)
    small = angle < 1.0e-8
    factor = torch.where(small, torch.full_like(angle, 0.5), torch.sin(0.5 * angle) / angle.clamp_min(1.0e-12))
    return torch.cat([v * factor, torch.cos(0.5 * angle)], dim=-1)


def apart(a, b):
    """The angle between two rotations given as quaternions x y z w"""
    return 2.0 * torch.acos((a * b).sum(-1).abs().clamp(max=1.0))


def euler_xyz(q):
    """The angles of the hinges x, y, z one after the other, R = Rx Ry Rz, as extract_qpos_from_transforms has them"""
    x, y, z, w = q.unbind(-1)
    r00 = 1.0 - 2.0 * (y * y + z * z)
    r01 = 2.0 * (x * y - z * w)
    r02 = 2.0 * (x * z + y * w)
    r12 = 2.0 * (y * z - x * w)
    r22 = 1.0 - 2.0 * (x * x + y * y)
    return torch.stack([torch.atan2(-r12, r22), torch.asin(r02.clamp(-1.0, 1.0)), torch.atan2(-r01, r00)], dim=-1)


def joints_of(info):
    """(name, coordinates) of every joint in the order of the coordinates, as build_pd_action_offset_scale counts"""
    out, start = [], 0
    for body in sorted(info.hinge_axes_map):
        n = len(info.hinge_axes_map[body])
        out.append((info.body_names[body], list(range(start, start + n))))
        start += n
    return out


def differences(joints, ref, got, lower, upper):
    """Per joint [samples]: how far the simulator is from the motion (radians), how far the motion lies past the range
    in coordinates of ProtoMotions and as hinges x y z, and how far a clamp to the ranges would have turned it"""
    rows = []
    for name, idx in joints:
        a, b, low, high = ref[:, idx], got[:, idx], lower[idx], upper[idx]
        past_coords = torch.maximum(low - a, a - high).clamp_min(0.0).max(dim=-1).values
        clamped = torch.maximum(torch.minimum(a, high), low)
        if len(idx) == 1:
            off = torch.remainder(a[:, 0] - b[:, 0] + 3.141592653589793, 6.283185307179586) - 3.141592653589793
            off = off.abs()
            past_hinges = past_coords
            cut = (a[:, 0] - clamped[:, 0]).abs()
        else:
            qa = quat_of_vector(a)
            off = apart(qa, quat_of_vector(b))
            e = euler_xyz(qa)
            past_hinges = torch.maximum(low - e, e - high).clamp_min(0.0).max(dim=-1).values
            cut = apart(qa, quat_of_vector(clamped))
        rows.append((name, off, past_coords, past_hinges, cut))
    return rows


def main():
    motion_file, recipe, envs, rounds = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
    argv = stages.training_argv(recipe, motion_file, robot_name='nebenan')
    argv[argv.index('--simulator') + 1] = 'nebenan'
    argv[argv.index('--num-envs') + 1] = str(envs)
    configs = build_experiment(argv)
    env = stages.build_env(configs)
    robot, envcfg = configs.robot, configs.env
    info = robot.kinematic_info
    print('reset noise (clamps to the ranges where set):', robot.reset_noise)
    print('resets from a fall (draw coordinates within the ranges where on):', env._recovery.enabled)
    print('terminations:', sorted(envcfg.termination_components))
    print('rewards:', sorted(envcfg.reward_components))
    action = envcfg.action_config
    print('action:', getattr(action.fn, '__name__', action.fn),
          {k: v for k, v in action.params.items() if not torch.is_tensor(v)})
    offset, scale = action.params['pd_action_offset'].cpu(), action.params['pd_action_scale'].cpu()
    print('offset of the action all 0:', bool((offset == 0).all()),
          '; residual simulator:', getattr(env.simulator.config.sim, 'residual', None))
    lower, upper = info.dof_limits_lower.cpu().float(), info.dof_limits_upper.cpu().float()
    joints = joints_of(info)
    print('joint: range per coordinate in degrees | most turn of the action per coordinate in degrees')
    for name, idx in joints:
        box = ' '.join('%6.1f..%5.1f' % (lower[i] * DEG, upper[i] * DEG) for i in idx)
        print('  %-14s %-44s | %s' % (name, box, ' '.join('%5.1f' % (scale[i] * DEG) for i in idx)))

    manager = env._motion.motion_manager
    library = manager.motion_lib
    refs, gots = [], []
    for _ in range(rounds):
        env.reset()
        state = library.get_motion_state(manager.motion_ids.clone(), manager.motion_times.clone())
        refs.append(state.dof_pos.cpu().float())
        gots.append(env.simulator.get_dof_state().dof_pos.cpu().float())
    # in double precision: the angle between two rotations of float has a step of 0.04 degrees near 0
    ref, got = torch.cat(refs).double(), torch.cat(gots).double()
    rows = differences(joints, ref, got, lower.double(), upper.double())
    count = ref.shape[0]
    any_coords = torch.zeros(count, dtype=torch.bool)
    any_hinges = torch.zeros(count, dtype=torch.bool)
    worst = torch.zeros(count)
    for _, off, past_coords, past_hinges, _ in rows:
        any_coords |= past_coords > SLACK
        any_hinges |= past_hinges > SLACK
        worst = torch.maximum(worst, off)
    print('%d resets of %d figures, %d frames: a joint past its range in coordinates of ProtoMotions in %d, as hinges '
          'x y z in %d' % (rounds, envs, count, int(any_coords.sum()), int(any_hinges.sum())))
    for label, mask in (('within all ranges', ~any_hinges & ~any_coords), ('past a range as hinges', any_hinges),
                        ('past a range in coordinates', any_coords)):
        if mask.any():
            print('  %-28s %5d frames: the simulator from the motion after the reset at most %.5f degrees' % (
                label, int(mask.sum()), float(worst[mask].max()) * DEG))
    print('joint: frames past (coordinates, hinges), most past as hinges, most a clamp would turn, most the simulator '
          'is off in frames past')
    for name, off, past_coords, past_hinges, cut in rows:
        mask = (past_coords > SLACK) | (past_hinges > SLACK)
        print('  %-14s %5d %5d  %6.1f  %6.1f  %.5f' % (
            name, int((past_coords > SLACK).sum()), int((past_hinges > SLACK).sum()), float(past_hinges.max()) * DEG,
            float(cut.max()) * DEG, float(off[mask].max()) * DEG if mask.any() else 0.0))


if __name__ == '__main__':
    main()
