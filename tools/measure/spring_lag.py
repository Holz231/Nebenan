"""spring_lag.py: how late the springs of the training let a figure follow its recording, C8 in docs/Roadmap.md, and
what three cures bring: less damping, more stiffness, and a lead, the targets of the joints moved on at the speed the
recording has there. Nothing is trained. Run from the root of a checkout of ProtoMotions, in its environment:

  python -I <Nebenan>/tools/measure/spring_lag.py libnebenan_sim.so motions.pt
      [--tracker tracker.bin [--lead 0.1 [--speed poses]] [--follow] [--learned motions.pt]] [--steered] [--seed 5]

motions.pt are pieces of 100STYLE as to_proto.py packs them, tracker.bin a network of export_tracker.py. A network of
corrections that gives out nothing leaves the figure to its springs, which pull every joint to where the recording has
it one decision ahead. Without a network the tool prints, for pieces of 4 s, half of them walking and half running,
- in the air, without gravity: how far hands and feet are from the recording, seen from the pelvis, and how late the
  joints are, for several springs;
- how long a correction of 20 degrees takes to arrive, by 63 and by 90 percent;
- in the air, whether the joints come to rest where their targets stand still: how fast they still turn after 1 and 3 s;
- on the ground: after what time half the figures have lost their recording, a body other than the arms over 0.5 m away.
With a network, which has the springs of its own file, it prints how many pieces the network keeps on the ground, how
far hands and feet are, how far the body goes to and fro faster than about five times a second, beside the recordings,
and the lead the network gives by itself: how much it turns each joint further, in milliseconds of the speed of the
joint, the slope of a line through both. --lead moves the targets of all joints on by so many seconds, on top of what
the network gives, at the speed the recording has around the target, or with --speed poses at that between the pose it
has now and the target, which are what a game knows. --learned leaves out the pieces of the motion file the network was
trained on and what mirrors them.
Two switches go from a recording toward the game: with --follow the recording goes after the figure over the ground, as
the animation does in the library, and a piece is not lost because the figure stands elsewhere; with --steered
motions.pt are recordings of the steered game, bank.pt of training8d.sh, half of them steered at random."""
import argparse
import math
import os
import re
import struct
import sys

import numpy as np
import torch

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'protomotions', 'sim'))
sys.path.insert(0, os.getcwd())
from nebenan.env import Sim  # noqa: E402
from protomotions.robot_configs.factory import robot_config  # noqa: E402

FRAMES, SETTLE, RATE = 120, 20, 30.0
# Of a step of a sixtieth of a second, as in the game, see nbGetSubStepCount. The numbers of docs/Roadmap.md and
# docs/Optimierungen.md until 26 December 2026 are those with 4
SUBSTEPS = 8
ARMS = 'upper_arm|forearm|hand'
# How the animation goes after the bones: NB_TRACK_PULL, NB_TRACK_PULL_SHORT, NB_TRACK_PULL_NEAR and NB_TRACK_PULL_FAR,
# in two steps of the world a decision; and the decisions until the network is shown a pose that went so, as the
# animation runs NB_TRACK_LEAD decisions ahead of the pose the bones go after, and that one ahead of them
PULL, PULL_SHORT, PULL_NEAR, PULL_FAR, PULL_STEPS, PULL_WAITS = 0.4, 0.1, 0.3, 0.45, 2, 3
KINDS = {False: (('walking', '_(FW|BW|SW)'), ('running', '_(FR|BR|SR)')),
         True: (('steered at random', '_random_'), ('steered as by a gamepad', '_(pad|hard)_'))}
JOINTS = {'hip': 'thigh', 'knee': 'shin', 'ankle': 'foot', 'trunk': 'belly|ribs|lower_chest|chest',
          'neck': 'neck|head', 'shoulder': 'upper_arm', 'elbow': 'forearm', 'wrist': 'hand'}
# What the springs are tried with: the lead of their targets in seconds, and what Figures.sim takes
SPRINGS = (('as in nebenan.py', 0.0, {}), ('the target 0.1 s on', 0.1, {}),
           ('half the damping', 0.0, dict(damping=0.5)),
           ('half the damping, the target 0.05 s on', 0.05, dict(damping=0.5)),
           ('damping ratio 2', 0.0, dict(ratio=2.0)), ('damping ratio 1', 0.0, dict(ratio=1.0)),
           ('twice the stiffness, half the damping', 0.0, dict(stiffness=2.0, damping=0.5)),
           ('twice the stiffness', 0.0, dict(stiffness=2.0)),
           ('half the stiffness, a quarter of the damping', 0.0, dict(stiffness=0.5, damping=0.25)),
           ('half the stiffness, half the damping', 0.0, dict(stiffness=0.5, damping=0.5)))


# Rotations as x y z w
def mul(a, b):
    ax, ay, az, aw = np.moveaxis(a, -1, 0)
    bx, by, bz, bw = np.moveaxis(b, -1, 0)
    return np.stack([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz], -1)


def conj(q):
    return q * np.array([-1, -1, -1, 1], q.dtype)


def vector(q):
    """The rotation vector of a rotation, the short way"""
    q = np.where(q[..., 3:] < 0, -q, q)
    size = np.linalg.norm(q[..., :3], axis=-1, keepdims=True)
    return q[..., :3] * np.where(size < 1e-8, 2.0, 2.0 * np.arctan2(size, q[..., 3:]) / np.maximum(size, 1e-8))


def rotation(v):
    """The rotation of a rotation vector"""
    v = v.astype(np.float64)
    angle = np.linalg.norm(v, axis=-1, keepdims=True)
    share = np.where(angle < 1e-8, 0.5, np.sin(angle / 2) / np.maximum(angle, 1e-8))
    return np.concatenate([v * share, np.cos(angle / 2)], -1)


def from_pelvis(places, rotations):
    """The places of the bodies in the frame of the pelvis"""
    away = places - places[..., :1, :]
    back = conj(rotations[..., :1, :]) * np.ones_like(rotations)
    return mul(mul(back, np.concatenate([away, np.zeros_like(away[..., :1])], -1)), conj(back))[..., :3]


def own_springs(tracker):
    """The springs a network was trained with, out of its file: cycles a second, damping ratio, most torque, armature"""
    _, bones, _, _, _, layers = struct.unpack_from('<6i', tracker, 8)
    sizes = struct.unpack_from('<%di' % (layers + 1), tracker, 32)
    numbers = 4 * bones + sum((a + 1) * b for a, b in zip(sizes, sizes[1:]))
    return np.frombuffer(tracker, '<f4', 4 * bones, len(tracker) - 4 * numbers).reshape(4, bones).copy()


def pieces(motions):
    """The names of the motions of a file, a mirror image under the name of what it mirrors"""
    return [os.path.splitext(os.path.basename(str(f)))[0].replace('_mirror', '') for f in motions['motion_files']]


class Figures:
    """Pieces of recordings, each on a figure of its own"""

    def __init__(self, library, path, count, seed, learned=None, speed='around', steered=False):
        self.library, self.config, self.count = library, robot_config('nebenan'), count
        # The frames the speed of a joint is taken between, from the one the lead is for
        self.between = {'around': (-1, 1), 'poses': (-1, 0)}[speed]
        info = self.config.kinematic_info
        self.names, self.dof_names = list(info.body_names), list(info.dof_names)
        self.parents = np.array([max(p, 0) for p in info.parent_indices])
        self.sizes = [0] + [len(axes) for axes in info.hinge_axes_map.values()]
        self.starts = np.cumsum([0] + self.sizes)
        motions = torch.load(path, map_location='cpu', weights_only=False, mmap=True)
        assert abs(float(motions['motion_dt'][0]) * RATE - 1.0) < 1e-3
        files = [os.path.basename(str(f)) for f in motions['motion_files']]
        known = set()
        if learned is not None:
            known = set(pieces(torch.load(learned, map_location='cpu', weights_only=False, mmap=True)))
        new = [name not in known for name in pieces(motions)]
        frames, first = motions['motion_num_frames'].tolist(), motions['length_starts'].tolist()
        random, chosen = np.random.default_rng(seed), []
        for _, gait in KINDS[steered]:
            fit = [i for i, name in enumerate(files) if new[i] and re.search(gait, name)
                   and frames[i] >= FRAMES + 12]
            chosen += list(random.choice(fit, count // 2, replace=False))
        first_half, second_half = slice(0, count // 2), slice(count // 2, count)
        self.gaits = tuple((name, at) for (name, _), at in zip(KINDS[steered], (first_half, second_half)))
        self.place, self.turned, self.speed, self.spin, self.joints, self.joint_speeds = (
            np.stack([motions[key][first[i]:first[i] + FRAMES + 2].numpy() for i in chosen], 1)
            for key in ('gts', 'grs', 'gvs', 'gavs', 'dps', 'dvs'))
        self.local = self.against_parent(self.turned)

    def against_parent(self, turned):
        return mul(conj(turned[..., self.parents, :]), turned)

    def of(self, pattern):
        return [i for i, name in enumerate(self.names) if re.match('(%s)' % pattern, name)]

    def sim(self, count, gravity, damping=1.0, ratio=None, stiffness=1.0):
        """Figures with the springs of nebenan.py, as simulator.py sets them, with damping and stiffness times theirs or
        one damping ratio for all"""
        sim = Sim(self.library, count, worlds=min(8, count), gravity=gravity)
        hertz, ratios, torque, armature = (np.zeros(len(self.names), np.float32) for _ in range(4))
        for bone in range(1, len(self.names)):
            control = self.config.control.control_info[self.dof_names[self.starts[bone]]]
            armature[bone], torque[bone] = control.armature, control.effort_limit
            hertz[bone] = sim.hertz(bone, stiffness * control.stiffness, control.armature)
            own = control.damping * 2.0 * math.pi * hertz[bone] / (2.0 * stiffness * control.stiffness)
            ratios[bone] = own * damping if ratio is None else ratio
        sim.set_springs(hertz, ratios, torque, armature)
        return sim, ratios[1:]

    def on(self, frame, seconds):
        """How far every joint turns in seconds at the speed the recording has at a frame, as coordinates"""
        a, b = frame + self.between[0], frame + self.between[1]
        turn = vector(mul(conj(self.local[a]), self.local[b])) * RATE / (b - a) * seconds
        out = (self.joints[b] - self.joints[a]) * RATE / (b - a) * seconds
        for bone, size in enumerate(self.sizes):
            if size == 3:
                out[:, self.starts[bone]:self.starts[bone + 1]] = turn[:, bone]
        return out.astype(np.float32)

    def beyond(self, frame, coordinates):
        """What whole angles of the joints, as a network of version 1 and 3 gives them, turn the recording on by"""
        out = coordinates - self.joints[frame]
        for bone, size in enumerate(self.sizes):
            if size == 3:
                at = slice(self.starts[bone], self.starts[bone + 1])
                out[:, at] = vector(mul(conj(rotation(self.joints[frame][:, at])), rotation(coordinates[:, at])))
        return out

    def together(self, first, then):
        """Two turns of the joints, one after the other, as one"""
        out = first + then
        for bone, size in enumerate(self.sizes):
            if size == 3:
                at = slice(self.starts[bone], self.starts[bone + 1])
                out[:, at] = vector(mul(rotation(first[:, at]), rotation(then[:, at])))
        return out

    def goes_after(self, drift, farthest):
        """The way a recording goes after its figure over the ground in one decision, as the animation does in the game:
        nbMoveSteered in figure_steer.c with nbTrackPullWeight"""
        weight = np.clip((farthest - PULL_NEAR) / (PULL_FAR - PULL_NEAR), 0.0, 1.0)
        weight = weight * weight * (3.0 - 2.0 * weight)
        rate = (1.0 - weight) / PULL + weight / PULL_SHORT
        share = PULL_STEPS * (1.0 - np.exp(-math.log(2.0) * rate / RATE / PULL_STEPS))
        return share[:, None] * drift * np.array([1.0, 1.0, 0.0])

    def play(self, gravity, lead=0.0, tracker=None, follow=False, **springs):
        """Plays the pieces, on the ground with gravity; returns a dict of arrays, a row a decision"""
        sim, ratios = self.sim(self.count, gravity, **springs)
        whole = False
        if tracker is not None:
            assert sim.load_tracker(tracker) > 0, 'the library does not take this network'
            whole = struct.unpack_from('<i', tracker, 8)[0] in (1, 3)
            own = own_springs(tracker)
            sim.set_springs(*own)
            ratios = own[1][1:]
            motion = np.concatenate([self.place, self.turned, self.speed, self.spin], -1).astype(np.float32)
        sim.reset(np.arange(self.count), self.place[1][:, 0], self.turned[1][:, 0], self.speed[1][:, 0],
                  self.spin[1][:, 0], self.joints[1], self.joint_speeds[1])
        gives, given = (np.zeros((self.count, sim.dofs), np.float32) for _ in range(2))
        kept, alive = np.ones(self.count, bool), []
        moved = np.zeros((self.count, 13), np.float32)  # how far the recordings went after their figures
        waits = [np.zeros((self.count, 3))] * PULL_WAITS  # and how far they are to go in the next decisions
        body = [i for i in range(len(self.names)) if i not in self.of(ARMS)]
        out = {'off': [], 'pose': [], 'given': [], 'speed': [], 'place': []}
        for t in range(1, FRAMES):
            if tracker is not None:
                bodies = np.concatenate([sim.body_pos, sim.body_rot, sim.body_vel, sim.body_spin], -1)
                shown = motion[[min(t + k, len(motion) - 1) for k in range(1, sim.tracker_poses + 1)]]
                for e in range(self.count):
                    _, gives[e], given[e] = sim.tracker_act(bodies[e], shown[:, e] + moved[e], 0.0, gives[e])
            turn = self.beyond(t + 1, given) if whole else given
            sim.set_targets_on(self.turned[t + 1], self.together(self.on(t + 1, lead), turn) if lead else turn)
            sim.step(1.0 / 60.0, SUBSTEPS, 2)
            if gravity:  # in the air the figures drift, and only their pose counts
                away = sim.body_pos - self.place[t + 1] - moved[:, None, :3]
                far = np.linalg.norm(away, axis=-1)
                kept &= far[:, body].max(1) < 0.5
                if follow:
                    moved[:, :3] += waits[0].astype(np.float32)
                    waits = waits[1:] + [self.goes_after(away[:, 0], far.max(1))]
            alive.append(kept.copy())
            if t >= SETTLE:
                out['off'].append(np.linalg.norm(from_pelvis(sim.body_pos, sim.body_rot)
                                                 - from_pelvis(self.place[t + 1], self.turned[t + 1]), axis=-1))
                out['pose'].append(self.against_parent(sim.body_rot.copy()))
                out['given'].append(turn.copy())
                out['speed'].append(self.on(t + 1, 1.0))
                out['place'].append(sim.body_pos.copy())
        sim.close()
        out = {key: np.array(value) for key, value in out.items()}
        return dict(out, kept=np.array(alive), ratios=ratios)

    def ends(self, played, gait):
        """Hands and feet from the recording, the mean over the figures that still have it, in centimeters"""
        kept = played['kept'][SETTLE - 1:, gait]
        return ', '.join('%s %4.1f cm' % (end, 100.0 * played['off'][:, gait][kept][:, self.of(end)].mean())
                         for end in ('hand', 'foot'))

    def shakes(self, played, gait):
        """How far the body goes to and fro faster than about five times a second, in millimeters: the root of the mean
        square of what a cubic through 9 frames leaves of the way of a body, over the figures that keep their recording
        for half a second more, and the same of their recordings"""
        half, kept = 4, played['kept'][SETTLE - 1:, gait]
        weights = np.linalg.pinv(np.vander(np.arange(-half, half + 1), 4))[3]
        rows = len(kept)
        going_on = kept[np.minimum(np.arange(rows) + 15, rows - 1)][half:-half]
        out = []
        for places in (played['place'][:, gait], self.place[SETTLE + 1:SETTLE + 1 + rows, gait]):
            smooth = sum(w * places[i:rows - 2 * half + i] for i, w in enumerate(weights))
            left = np.linalg.norm(places[half:-half] - smooth, axis=-1)[going_on]
            out.append(', '.join('%s %.1f' % (body, 1000.0 * math.sqrt((left[:, self.of(body)] ** 2).mean()))
                                 for body in ('hand', 'foot', 'head', 'pelvis')))
        return '%s mm, the recordings %s' % tuple(out)

    def late(self, played):
        """How late the joints of the running figures are: the recording how many frames back they are closest to"""
        out, rows = [], len(played['pose'])
        for joint, pattern in JOINTS.items():
            bones, gait = self.of(pattern), self.gaits[1][1]
            pose = played['pose'][:, gait][:, :, bones]
            off = []
            for back in range(8):
                recorded = self.local[SETTLE + 1 - back:SETTLE + 1 - back + rows, gait][:, :, bones]
                off.append(np.linalg.norm(vector(mul(conj(pose), recorded)), axis=-1).mean())
            out.append('%s %.0f' % (joint, 1000.0 * np.argmin(off) / RATE))
        return ', '.join(out)

    def answer(self, degrees=20.0, **springs):
        """How long a correction takes to come to 63 and 90 percent, one joint a figure, knees and elbows bent"""
        bones = [self.of(p)[0] for joint, p in JOINTS.items() if joint != 'trunk']
        sim, _ = self.sim(len(bones), False, **springs)
        base = np.zeros((len(bones), sim.dofs), np.float32)
        for bone, size in enumerate(self.sizes):
            if size == 1:
                base[:, self.starts[bone]] = 0.6 * np.sign(np.median(self.joints[:, :, self.starts[bone]]))
        goal = base.copy()
        for e, bone in enumerate(bones):
            sign = np.sign(base[e, self.starts[bone]]) if self.sizes[bone] == 1 else 1.0
            goal[e, self.starts[bone]] += sign * math.radians(degrees)
        zero, upright = np.zeros((len(bones), 3), np.float32), np.tile(np.float32([0, 0, 0, 1]), (len(bones), 1))
        sim.reset(np.arange(len(bones)), zero + np.float32([0, 0, 1]), upright, zero, zero, base, 0 * base)
        sim.set_targets(base)
        for _ in range(90):
            sim.step(1.0 / 60.0, SUBSTEPS, 1)
        start = self.against_parent(sim.body_rot.copy())
        sim.set_targets(goal)
        path = []
        for _ in range(60):
            sim.step(1.0 / 60.0, SUBSTEPS, 1)
            turn = np.linalg.norm(vector(mul(conj(start), self.against_parent(sim.body_rot))), axis=-1)
            path.append([math.degrees(turn[e, bone]) / degrees for e, bone in enumerate(bones)])
        sim.close()
        path = np.array(path)
        times = [1000.0 / 60.0 * (np.argmax(path >= share, axis=0) + 1) for share in (0.63212, 0.9)]
        return '63 %% after %3.0f to %3.0f ms, 90 %% after %3.0f to %3.0f ms, at most %4.1f of %.0f degrees' % (
            times[0].min(), times[0].max(), times[1].min(), times[1].max(), path.max() * degrees, degrees)

    def rests(self, frame=40, before=10, **springs):
        """How fast the joints still turn against each other, 1 and 3 s after their targets stopped at a frame; the
        figures, high above the ground, come out of the pose of a third of a second later"""
        sim, _ = self.sim(self.count, False, **springs)
        still, start = np.zeros((self.count, 3), np.float32), frame + before
        sim.reset(np.arange(self.count), still + np.float32([0, 0, 6]), self.turned[start][:, 0], still, still,
                  self.joints[start], self.joint_speeds[start])
        sim.set_targets_on(self.turned[frame], np.zeros((self.count, sim.dofs), np.float32))
        fast, last = [], self.against_parent(sim.body_rot.copy())
        for _ in range(180):
            sim.step(1.0 / 60.0, SUBSTEPS, 1)
            now = self.against_parent(sim.body_rot.copy())
            fast.append(np.degrees(60.0 * np.linalg.norm(vector(mul(conj(last), now)), axis=-1))[:, 1:])
            last = now
        sim.close()
        fast = np.array(fast)
        return 'the joints turn at %.2f degrees a second in the mean after 1 s, %.2f after 3 s' % (
            fast[54:60].mean(), fast[174:].mean())

    def lead(self, played, gait):
        """What the network gives as a lead, in milliseconds of the speed of a joint, and its share of the output"""
        kept, out = played['kept'][SETTLE - 1:, gait], []
        for joint, pattern in JOINTS.items():
            at = np.concatenate([np.arange(self.starts[b], self.starts[b + 1]) for b in self.of(pattern)])
            speed, given = (played[key][:, gait][kept][:, at] for key in ('speed', 'given'))
            speed, given = speed - speed.mean(0), given - given.mean(0)
            slope = (speed * given).sum() / (speed * speed).sum()
            share = 1.0 - ((given - slope * speed) ** 2).sum() / (given ** 2).sum()
            out.append('%s %.0f ms (%.0f %%)' % (joint, 1000.0 * slope, 100.0 * share))
        return ', '.join(out)


def main():
    parser = argparse.ArgumentParser(description='how late the springs of the training follow a recording')
    parser.add_argument('library')
    parser.add_argument('motions')
    parser.add_argument('--tracker', default=None, help='a network of export_tracker.py')
    parser.add_argument('--lead', type=float, default=0.0, help='seconds the targets go on, with --tracker')
    parser.add_argument('--speed', choices=('around', 'poses'), default='around', help='the speed they go on at')
    parser.add_argument('--follow', action='store_true', help='the recordings go after the figures, with --tracker')
    parser.add_argument('--steered', action='store_true', help='the motions are recordings of the steered game')
    parser.add_argument('--learned', default=None, help='the motions --tracker was trained on, to leave them out')
    parser.add_argument('--pieces', type=int, default=320)
    parser.add_argument('--seed', type=int, default=5)
    args = parser.parse_args()
    figures = Figures(args.library, args.motions, args.pieces, args.seed, args.learned, args.speed, args.steered)
    if args.tracker is not None:
        with open(args.tracker, 'rb') as file:
            played = figures.play(True, args.lead, file.read(), args.follow)
        ratios = played['ratios']
        print('the network has springs of a damping ratio of %.1f to %.1f' % (ratios.min(), ratios.max()))
        for name, gait in figures.gaits:
            kept = played['kept'][-1, gait]
            print('%s: %d of %d pieces kept; %s' % (name, kept.sum(), len(kept), figures.ends(played, gait)))
            print('   to and fro:', figures.shakes(played, gait))
            print('   leads by', figures.lead(played, gait))
        return
    for label, lead, springs in SPRINGS:
        air, ground = figures.play(False, lead, **springs), figures.play(True, lead, **springs)
        lost = [np.median(ground['kept'][:, gait].sum(0)) / RATE for _, gait in figures.gaits]
        print('%s, damping ratio %.1f to %.1f' % (label, air['ratios'].min(), air['ratios'].max()))
        for (name, gait), seconds in zip(figures.gaits, lost):
            print('   in the air, %s: %s; on the ground lost after %.2f s' % (name, figures.ends(air, gait), seconds))
        print('   late in the air, running, in ms:', figures.late(air))
        if not lead:
            print('   a correction:', figures.answer(**springs))
            print('   standing still:', figures.rests(**springs))


if __name__ == '__main__':
    main()
