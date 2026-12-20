"""The skeleton of an ASF file and the motion of an AMC file, as the CMU motion capture database writes them
(mocap.cs.cmu.edu), as a scene that make_clip.py retargets like a BVH file. Reads the files only, needs numpy.

An ASF file names every bone with its direction and length in the world of the bind pose and the axes it turns about;
an AMC file gives per frame the place and turn of the root and the angles of every bone. A bone turns in the world as
its parent does and then by its angles about its own axes: C M C^-1, with C the turn of its axes and M that of its
angles, both about x, then y, then z of the world. Its end lies its length along its direction from where its parent
ends. Here a joint of the scene is where a bone starts, turned as the bone, the way a joint of BVH is: so the hip is
where lfemur starts, and the joint ahead of it is where ltibia starts, the knee.

The world of CMU is y up, its figures stand in their bind pose with the arms out to the sides and face +z, their left
along +x. Lengths are in inches over the scale of :units length; the scene gives them in meters."""
import os

import numpy as np

from make_clip import qconj, qmul, qrot, slerp, unit

INCH = 0.0254


def axis_turn(angles, order):
    """The turn of angles in degrees about the axes of the world in the order given, the first applied first"""
    q = np.array([0.0, 0.0, 0.0, 1.0])
    for value, axis in zip(angles, order):
        half = 0.5 * np.radians(value)
        e = np.zeros(3)
        e['XYZ'.index(axis.upper())] = np.sin(half)
        q = qmul(np.append(e, np.cos(half)), q)
    return unit(q)


def asf_of(amc_path):
    """The ASF file of an AMC file of CMU: 104_13.amc goes with 104.asf in the same folder"""
    folder, name = os.path.split(amc_path)
    return os.path.join(folder, name.split('_')[0] + '.asf')


class Asf:
    """The bones of an ASF file: for each its name, parent, direction, length, axes and the channels it turns by"""

    def __init__(self, path):
        lines = [line.split('#')[0].strip() for line in open(path, encoding='latin-1')]
        self.scale, self.names, self.parent, self.direction, self.length = 1.0, ['root'], [-1], [np.zeros(3)], [0.0]
        self.axis, self.dof = [np.array([0.0, 0.0, 0.0, 1.0])], [[]]
        self.root_order, section, bone = [], None, None
        for line in lines:
            if not line:
                continue
            words = line.split()
            if words[0].startswith(':'):
                section = words[0]
                if section == ':units':
                    continue
                if section == ':root':
                    continue
                continue
            if section == ':units' and words[0] == 'length':
                self.scale = INCH / float(words[1])
            elif section == ':root':
                if words[0] == 'order':
                    self.root_order = [w.upper() for w in words[1:]]
                elif words[0] == 'axis':
                    self.root_axis = words[1].upper()
                elif words[0] == 'orientation':
                    self.axis[0] = axis_turn([float(w) for w in words[1:4]], getattr(self, 'root_axis', 'XYZ'))
            elif section == ':bonedata':
                if words[0] == 'begin':
                    bone = {'dof': []}
                elif words[0] == 'end':
                    self.names.append(bone['name'])
                    self.parent.append(-1)
                    self.direction.append(unit(np.array(bone['direction'])))
                    self.length.append(bone['length'] * self.scale)
                    self.axis.append(axis_turn(bone['axis'][:3], bone['axis'][3]))
                    self.dof.append(bone['dof'])
                    bone = None
                elif bone is not None and words[0] == 'name':
                    bone['name'] = words[1]
                elif bone is not None and words[0] == 'direction':
                    bone['direction'] = [float(w) for w in words[1:4]]
                elif bone is not None and words[0] == 'length':
                    bone['length'] = float(words[1])
                elif bone is not None and words[0] == 'axis':
                    bone['axis'] = [float(w) for w in words[1:4]] + [words[4]]
                elif bone is not None and words[0] == 'dof':
                    bone['dof'] = [w.lower() for w in words[1:]]
            elif section == ':hierarchy' and words[0] not in ('begin', 'end'):
                up = self.names.index(words[0])
                for child in words[1:]:
                    self.parent[self.names.index(child)] = up
        # parents before their children, as the hierarchy may list them in any order
        self.order, seen = [], set()

        def visit(i):
            if i in seen:
                return
            if self.parent[i] >= 0:
                visit(self.parent[i])
            seen.add(i)
            self.order.append(i)
        for i in range(len(self.names)):
            visit(i)


class AmcScene:
    """The motion of an AMC file on the skeleton of its ASF file, as make_clip.BvhScene has a BVH file"""

    # Where an arm is straight, the recording cannot tell how its upper arm turns about itself and puts that turn into
    # the shoulder, the wrist turning it back: the arms take the plane of the elbow from the hand, see
    # make_clip.limb_aheads
    arms_by_hand = True
    # So a straight leg: lying on the back, a person lets the whole leg roll outward, and the recording puts that roll
    # into the foot, its knee being a hinge; the legs take the plane of the knee from the foot, see make_clip.limb_aheads
    legs_by_foot = True
    # The hands, lhand and rhand, bend the wrist forward and back (rx) and tilt it to the side (rz), after lwrist and
    # rwrist turned them with the forearm. The tilt is left out: in the 13 trials of export_cmu.py it lies past the 45
    # degrees the skeleton itself gives it in 17 % of the frames of a hand, stands at an end of 90 degrees and goes to
    # the other end within one frame in three trials of getting up (140_01, 77_16, 77_17), and stays at 47 to 70
    # degrees through a walk (91_59, right). Taken as it is, a hand of the figure lay past the 35 and 30 degrees its
    # wrist tilts by in 26 and 41 % of the frames, left and right. The bend stays within 64 degrees back and 37 forward.
    # Where the body of the file lies stays as the file has it, see as_file of world: export_cmu.touching asks it
    # whether the body touches its ground, and with the tilt out the fingers of 77_16 lie 9 cm under the ground of
    # the file, not 6, so that the feet of the standing body no longer counted as on it.
    hands = ('lhand', 'rhand')
    # A single frame of a hand whose bend lies away from the frame before it and from the one after it by more than
    # this, in radians a second, the same way from both, takes the middle between them: the right hand of 77_17 goes
    # 45 degrees and back in frame 231. The speed is GLITCH of export_cmu.py, which cuts a trial where a bone stays
    # away.
    hand_spike = 50.0

    def __init__(self, asf_path, amc_path, rate=120.0):
        self.asf = asf = Asf(asf_path)
        self.js = {}
        self.name = {name: i for i, name in enumerate(asf.names)}
        self.frame_time = 1.0 / rate
        self.moves, self.turns, self.file_turns = [], [], []
        frames, frame = [], None
        for line in open(amc_path, encoding='latin-1'):
            words = line.split()
            if not words or words[0].startswith(('#', ':')):
                continue
            if len(words) == 1 and words[0].isdigit():
                frame = {}
                frames.append(frame)
                continue
            if frame is not None:
                frame[words[0]] = [float(w) for w in words[1:]]
        hands = [self.name[bone] for bone in self.hands if bone in self.name]
        for frame in frames:
            self.file_turns.append({i: self._turn(i, frame.get(asf.names[i], [])) for i in hands})
        self._hands(frames)
        for frame in frames:
            self._add(frame)
        if not self.moves:
            raise ValueError('%s has no frames' % amc_path)
        self.duration = (len(self.moves) - 1) * self.frame_time

    def _hands(self, frames):
        """Takes out of the frames of the file, in place, the tilt of the hands to the side, and the bend of a hand in a
        single frame that lies away from both frames beside it, see hands and hand_spike"""
        most = float(np.degrees(self.hand_spike * self.frame_time))
        for bone in self.hands:
            if bone not in self.name:
                continue
            axes = [d[1].lower() for d in self.asf.dof[self.name[bone]]]
            rows = [f[bone] for f in frames if len(f.get(bone, ())) == len(axes)]
            for k, axis in enumerate(axes):
                if axis == 'z':
                    for row in rows:
                        row[k] = 0.0
                elif axis == 'x' and len(rows) == len(frames):
                    was = [row[k] for row in rows]
                    for j in range(1, len(was) - 1):
                        before, after = was[j] - was[j - 1], was[j + 1] - was[j]
                        if abs(before) > most and abs(after) > most and before * after < 0.0:
                            rows[j][k] = 0.5 * (was[j - 1] + was[j + 1])

    def _add(self, frame):
        """The place of the root and the turn of every bone against its parent, C M C^-1, of a frame"""
        asf = self.asf
        values = frame.get('root', [0.0] * 6)
        move, angles, order = np.zeros(3), [], []
        for channel, value in zip(asf.root_order, values):
            if channel.startswith('T'):
                move['XYZ'.index(channel[1])] = value * asf.scale
            else:
                angles.append(value)
                order.append(channel[1])
        turns = []
        for i, name in enumerate(asf.names):
            if i == 0:
                c = asf.axis[i]
                turns.append(unit(qmul(qmul(c, axis_turn(angles, order)), qconj(c))))
            else:
                turns.append(self._turn(i, frame.get(name, [])))
        self.moves.append(move)
        self.turns.append(turns)

    def _turn(self, i, values):
        """The turn of a bone against its parent by the angles of a frame, C M C^-1"""
        c = self.asf.axis[i]
        m = axis_turn([v for v in values], [d[1] for d in self.asf.dof[i][:len(values)]])
        return unit(qmul(qmul(c, m), qconj(c)))

    def world(self, time, as_file=False):
        """Position and rotation of every joint, where its bone starts, at a time of the motion, or in the bind pose for
        None. With as_file the hands turn as the file has them, with their tilt to the side, see hands."""
        asf = self.asf
        count = len(asf.names)
        if time is None:
            move, turns = np.zeros(3), [np.array([0.0, 0.0, 0.0, 1.0])] * count
        else:
            at = min(max(time / self.frame_time, 0.0), len(self.moves) - 1.0)
            j = min(int(at), len(self.moves) - 2) if len(self.moves) > 1 else 0
            share = at - j
            after = min(j + 1, len(self.moves) - 1)
            move = self.moves[j] + share * (self.moves[after] - self.moves[j])
            turns = [slerp(a, b, share) for a, b in zip(self.turns[j], self.turns[after])]
            if as_file:
                for i in self.file_turns[j]:
                    turns[i] = slerp(self.file_turns[j][i], self.file_turns[after][i], share)
        start, end, q = [None] * count, [None] * count, [None] * count
        for i in asf.order:
            up = asf.parent[i]
            if up < 0:
                q[i] = turns[i]
                start[i] = end[i] = move
            else:
                q[i] = unit(qmul(q[up], turns[i]))
                start[i] = end[up]
                end[i] = start[i] + qrot(q[i], asf.direction[i] * asf.length[i])
        return start, q
