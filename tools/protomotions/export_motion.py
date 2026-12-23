"""export_motion.py [--from=s] [--to=s] [--floor] [--check=packages] file.bvh|file.c3d|file.amc model.xml out.npz:
a motion of a BVH file, as tools/mannequin/make_clip.py reads it, of a C3D file of the CrowdDNA dataset, as
tools/mannequin/markers.py makes joints of its markers, or of an AMC file of CMU, as tools/mannequin/asf_amc.py reads
it with the ASF file of its subject beside it, on the model of export_mjcf.c: for a trainer that takes its motions as
the place of the root and the rotation of every body against its parent, as ProtoMotions does, see README.md here.
Reads the files only, runs nothing from them.

The motion goes onto the 19 bones as make_clip.py does it, at 30 frames per second, with --from and --to only that part
of it in seconds. A wrist of 100STYLE whose sensor drifts is held, see hold_drifting. Then what lies past the limits of
hips, trunk, neck and wrists is taken from them, see joints_within, thighs that twist past their limits are turned back,
see legs_untwist, the legs turned apart, see legs_out, elbows past their limits turned back, see elbows_within, and the
arms turned out of the body of the figure, see arms_out. The motion is written in the axes of the model, x ahead and z
up. With --floor the lowest point of the whole body stands on the ground in every frame, for a motion that lies, kneels
or falls, see make_clip.floor; without, the soles stand on it on average. In out.npz:
  fps         frames per second
  bodies      the names of the bodies, in the order of the model
  joints      the names of the hinges, in the order of the model
  root_pos    [frames, 3], the place of the root in meters
  root_quat   [frames, 4], its rotation, x y z w
  local_rot   [frames, bodies, 3, 3], the rotation of every body against its parent as a matrix, the rest pose of the
              model taken out: what its joint is turned by, in the frame of the body; for the root, its rotation in
              the world. What ProtoMotions calls joint_rot_mats, see to_proto.py
  qpos        [frames, 7 + hinges], the same as the coordinates of MuJoCo: the root, its rotation w x y z, and the angle
              of every hinge, a ball joint as the three angles of its hinges in a row, about x, then y, then z
  past        [hinges], the most each hinge lies past its range in the motion, in radians, 0 within it
With --check and the directory MuJoCo is installed in, see check_mjcf.py, the model takes qpos frame by frame, and the
most its bodies lie beside the bones as make_clip.py has them is printed. Run with python3 -I, needs numpy."""
import ctypes
import json
import os
import sys
import xml.etree.ElementTree as ET

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'mannequin'))
import make_clip as mc  # noqa: E402
sys.path.insert(0, HERE)
from skip_frames import DRIFT  # noqa: E402

# The arms of a motion turn out of the body of the figure where they lie deeper than this in a bone, in meters, see
# arms_out
ARMS_TOLERANCE = 0.005
# The arm bones, upper arm, forearm and hand, left and right, see nbHumanoidBone
ARM_BONES = (7, 8, 9, 10, 11, 12)
# The upper arms and forearms, which turn where an elbow lies past a limit, see elbows_within
ELBOW_TURNED_BONES = (7, 8, 10, 11)
# The legs of a motion turn apart where a bone of one lies deeper than this in a bone of the other, in meters, see
# legs_out; the thighs and the feet turn, see nbHumanoidBone
LEGS_TOLERANCE = 0.005
LEG_TURNED_BONES = (13, 15, 16, 18)
FOOT_BONES = (15, 18)
# The hands, see nbHumanoidBone; a hand counts as past the turn of its wrist from this on, in radians, and a turn of
# half round about the bone itself, which lies along y in the library, x y z w, see hands_round
HAND_BONES = (9, 12)
HAND_PAST = float(np.radians(5.0))
HALF_ROUND = np.array([0.0, 1.0, 0.0, 0.0])
# A hand lies lower than the rest of the body from this on, in meters, see hands_flat
HAND_LOWER = 0.001
# A foot stands while a corner of its sole is slower than this share of the speed of the pelvis, or this speed
STAND_SHARE = 0.5
STAND_SPEED = 0.2
# and its lowest corner is less than this above the ground, which is the height of the lower sole in the lowest quarter
# of the frames within this time
STAND_HEIGHT = 0.04
GROUND_SPAN = 1.0
_library = None


def turn(v):
    """A vector of the library in the axes of the model"""
    return np.array([v[2], v[0], v[1]])


def matrix(q):
    """The rotation matrix of a quaternion x y z w"""
    return np.column_stack([mc.qrot(q, np.eye(3)[k]) for k in range(3)])


def model_joints(path):
    """The bodies of the model in its order, and for each the names, axes and ranges of its hinges"""
    bodies = []

    def walk(node):
        for body in node.findall('body'):
            hinges = [(j.get('name'), np.array([float(x) for x in j.get('axis').split()]),
                       [float(x) for x in j.get('range').split()]) for j in body.findall('joint')]
            bodies.append((body.get('name'), hinges))
            walk(body)
    walk(ET.parse(path).getroot().find('worldbody'))
    return bodies


def angles(rotation, hinges):
    """The angles of the hinges of a body in a row that turn it as the matrix does: one hinge about its axis, three
    about three axes at right angles, the first, then the second, then the third"""
    if len(hinges) == 1:
        axis = hinges[0][1]
        r = rotation
        twice = np.array([r[2, 1] - r[1, 2], r[0, 2] - r[2, 0], r[1, 0] - r[0, 1]])
        return [float(np.arctan2(0.5 * np.dot(twice, axis), 0.5 * (np.trace(r) - 1.0)))]
    frame = np.column_stack([h[1] for h in hinges])
    r = frame.T @ rotation @ frame
    first = [float(np.arctan2(-r[1, 2], r[2, 2])), float(np.arcsin(np.clip(r[0, 2], -1.0, 1.0))),
             float(np.arctan2(-r[0, 1], r[0, 0]))]
    # The same turn as the first plus half a turn, half a turn less the second, the third plus half a turn: an arm
    # raised ahead above the shoulder has its second angle past 90 degrees, which the first way cannot give. Before,
    # in CrowdDNA a right arm held ahead with the hand at the face (S10_NI_PL180_1) lay 140 degrees past the range of
    # its first hinge, while the other way lies within all three. The way that lies less far past the ranges, the
    # first where both lie as far.
    other = [float((a + np.pi) % (2.0 * np.pi) - np.pi) for a in (first[0] + np.pi, np.pi - first[1], first[2] + np.pi)]

    def beyond(values):
        return sum(max(h[2][0] - v, v - h[2][1], 0.0) for v, h in zip(values, hinges))
    return other if beyond(other) < beyond(first) else first


def spread(frames, bodies, chains):
    """Spreads how each chain of bones, one after the other and at rest without a turn against each other, is turned
    from its first to its last over its bones, from the first on: the last bone stays turned in the world as the file
    has it, and every bone turns about the same axis as the whole chain, the first as far as its limits let it about
    that axis, the next by what is left as far as its limits let it, and so on; past what all of them let it, each by
    its share of the angle. Its limits are those the library checks a joint against (nbCheckPoseJoint): the swing about
    x and y of the model within the ellipse of their ranges, the twist about z, along the bone, within its range. For a
    file whose skeleton bends its back in other joints than the figure does: in CMU the lower back takes most of the
    bend of the spine, and the head that of the upper neck, so that 55 % of the frames to get up took the belly and 57 %
    the head more than 5 degrees past their range, while the whole bend from the pelvis to the chest stayed within that
    of the four bones of the trunk.

    Measured on the 13 trials of export_cmu.py, 2433 frames, 15 December 2026: past their range by more than 5 degrees
    afterwards only the ribs, in 0.6 % of the frames, and neck in 0.1 %. Filled from the first bone on, the bend stays
    as low as the file has it: the hands lie 7.4 and 5.8 cm from the wrists of the file in the median, scaled to the
    figure, instead of 5.4 and 4.5 without the spread; spread over the bones by their ranges, 10.5 and 8.7, as the
    chest lay higher and further back. Every bone turns about one axis, so the spread changes as smoothly as the chain:
    spread angle by angle about the three hinges instead, the chest of 77_18, bent forward by 97 degrees, turned by
    103 degrees within a frame where the two ways to give those angles changed places.

    Until 20 December 2026 every bone went as far as each of its three hinges let it, the corner of a box, where the
    library takes the swing in an ellipse: the belly bent 25 degrees forward and 9 to the side where it may bend 25
    forward or 10 to the side. Of the 3920 frames of the bank to get up a joint lay more than 5 degrees past its limits
    in 19.2 %, now in 14.8 %: the belly in 3.01 % then and 0.26 % now, the ribs 1.68 and 1.02 %, the lower chest 0.36
    and none, the neck 2.14 and 0.41 %, where the head above it had room. What is left lies past what the bones let
    together: in 77_18 the trunk bends 75 to 92 degrees forward where the four bones reach 62 to 75. The chest keeps its
    turn in the world and lies up to 47 mm elsewhere, and the hands lie 7.6 and 6.8 cm from the wrists of the file in
    the median instead of 7.5 and 6.6. See "Aufsteh-Aufnahmen über den Grenzen" in docs/Roadmap.md."""
    for chain in chains:
        hinges = [bodies[i][1] for i in chain]
        if any(len(hs) != 3 for hs in hinges) or any(
                not np.allclose(hs[k][1], np.eye(3)[k]) for hs in hinges for k in range(3)):
            raise ValueError('a chain to spread is of bones with hinges about x, y and z of the model')
        low = np.array([[hs[k][2][0] for k in range(3)] for hs in hinges])
        high = np.array([[hs[k][2][1] for k in range(3)] for hs in hinges])
        for f in frames:
            total = np.array([0.0, 0.0, 0.0, 1.0])
            for i in chain:
                total = mc.unit(mc.qmul(total, f['rotations'][i]))
            if total[3] < 0.0:
                total = -total
            axis = turn(total[:3])
            length = float(np.linalg.norm(axis))
            if length < 1e-9:
                continue
            axis = axis / length
            angle = 2.0 * float(np.arctan2(length, total[3]))
            # how far each bone turns about the axis before it reaches its limits: the swing about x and y within the
            # ellipse of their ranges, the twist about z within its range
            reach = np.zeros(len(chain))
            for n in range(len(chain)):
                ends = [high[n, k] if axis[k] >= 0.0 else -low[n, k] for k in range(3)]
                swing = (axis[0] / ends[0]) ** 2 + (axis[1] / ends[1]) ** 2
                reach[n] = 1.0 / np.sqrt(swing) if swing > 1e-12 else np.inf
                if abs(axis[2]) > 1e-6:
                    reach[n] = min(reach[n], ends[2] / abs(axis[2]))
            left, done = angle, np.array([0.0, 0.0, 0.0, 1.0])
            for n, i in enumerate(chain[:-1]):
                take = min(left, reach[n]) if angle <= reach.sum() else angle * reach[n] / reach.sum()
                left -= take
                f['rotations'][i] = mc.unit(mc.qpow(total, take / angle))
                done = mc.unit(mc.qmul(done, f['rotations'][i]))
            f['rotations'][chain[-1]] = mc.unit(mc.qmul(mc.qconj(done), total))


def sim_library():
    """The simulator of the library as a shared library, see sim/CMakeLists.txt: where NEBENAN_SIM_LIBRARY says, or as
    built in build-sim of this repo"""
    global _library
    if _library is None:
        # Ninja with MSVC, MinGW, and Visual Studio, which puts it in a folder of the configuration
        names = ['nebenan_sim.dll', 'libnebenan_sim.dll', os.path.join('Release', 'nebenan_sim.dll')] \
            if os.name == 'nt' else ['libnebenan_sim.so']
        built = [os.path.join(HERE, '..', '..', 'build-sim', 'bin', name) for name in names]
        path = os.environ.get('NEBENAN_SIM_LIBRARY') or next((p for p in built if os.path.exists(p)), built[0])
        if not os.path.exists(path):
            raise FileNotFoundError('%s is not built: cmake -S . -B build-sim -DNEBENAN_PROTOMOTIONS_SIM=ON '
                                    '-DNEBENAN_TESTS=OFF -DNEBENAN_BENCHMARK=OFF -DNEBENAN_DEMO=OFF and '
                                    'cmake --build build-sim --target nebenan_sim, or set NEBENAN_SIM_LIBRARY' % path)
        _library = ctypes.CDLL(os.path.abspath(path))
        _library.nbsim_arms_out.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.c_int, ctypes.c_float,
                                            ctypes.POINTER(ctypes.c_float)]
        _library.nbsim_arms_out.restype = None
        _library.nbsim_legs_out.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.POINTER(ctypes.c_uint8), ctypes.c_int,
                                            ctypes.c_float, ctypes.POINTER(ctypes.c_float)]
        _library.nbsim_legs_out.restype = None
        _library.nbsim_legs_untwist.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.c_int, ctypes.POINTER(ctypes.c_float)]
        _library.nbsim_legs_untwist.restype = None
        _library.nbsim_feet_within.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.c_int, ctypes.POINTER(ctypes.c_float)]
        _library.nbsim_feet_within.restype = None
        _library.nbsim_elbows_within.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.c_int,
                                                 ctypes.POINTER(ctypes.c_float)]
        _library.nbsim_elbows_within.restype = None
        _library.nbsim_joints_within.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.POINTER(ctypes.c_float),
                                                 ctypes.c_int, ctypes.c_int, ctypes.POINTER(ctypes.c_float)]
        _library.nbsim_joints_within.restype = None
        _library.nbsim_joints_past.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.c_int,
                                               ctypes.POINTER(ctypes.c_float)]
        _library.nbsim_joints_past.restype = None
    return _library


def arms_out(frames, tolerance=ARMS_TOLERANCE):
    """Turns the arms of the frames of make_clip.retarget, one motion, out of the body of the figure, in place, as the
    library does it, nbHumanoidArmsOut: where an upper arm, forearm or hand lies deeper than the tolerance in a bone of
    the figure that no joint joins it to, the shoulder and the elbow turn as little as they can, never farther past the
    limits of their joints, chosen over all frames together and smoothed. A recorded person has a thinner body and arms
    than the bones of the figure, and a hand that lay on the body, in a pocket or on the other arm leaves the arm in a
    bone, where the figure collides and cannot follow. Only the upper arms and forearms the library turned change, every
    other number stays as it was. Returns the arms turned, counted per frame and side, the most and the sum of their
    turns in radians, and the arms still in a bone, see nbArmsOutResult. Measured on 16 and 19 December 2026, see the
    roadmap."""
    if not frames:
        return 0, 0.0, 0.0, 0
    data = np.array([[list(r) for r in f['rotations']] for f in frames], dtype=np.float32)
    if data.shape[1:] != (19, 4):
        raise ValueError('the frames are not of the 19 bones of the library')
    was = data.copy()
    result = np.zeros(4, dtype=np.float32)
    sim_library().nbsim_arms_out(data.ctypes.data_as(ctypes.POINTER(ctypes.c_float)), len(frames),
                                 ctypes.c_float(tolerance), result.ctypes.data_as(ctypes.POINTER(ctypes.c_float)))
    if result[3] < 0.0:
        raise MemoryError('nbsim_arms_out found no memory for %d frames' % len(frames))
    for f, now, before in zip(frames, data, was):
        for i in ARM_BONES:
            if not np.array_equal(now[i], before[i]):
                f['rotations'][i] = np.array(now[i], dtype=float)
    return int(result[0]), float(result[1]), float(result[2]), int(result[3])


def legs_untwist(frames):
    """Turns back the thighs of the frames of make_clip.retarget, one motion, that twist past their limits about
    themselves, in place, as the library does it, nbHumanoidLegsUntwist: a nearly straight knee takes its plane from the
    foot, see make_clip.limb_aheads, and a leg turned far against the pelvis then turns it all in the thigh; such a leg
    turns about the line from its hip to its ankle, the foot kept in the world, so the foot takes the rest, as far as it
    can within its limits. Only the thighs and the feet the library turned change, every other number stays as it was.
    Turn the legs back before turning them apart, see legs_out. Returns the legs turned, counted per frame and side, the
    most and the sum of their turns in radians and the legs whose thigh still twists past its limits, see
    nbLegsUntwistResult. Since 19 December 2026, see "Überschuss der Oberschenkel an den Fuß" in the roadmap."""
    if not frames:
        return 0, 0.0, 0.0, 0
    data = np.array([[list(r) for r in f['rotations']] for f in frames], dtype=np.float32)
    if data.shape[1:] != (19, 4):
        raise ValueError('the frames are not of the 19 bones of the library')
    was = data.copy()
    result = np.zeros(4, dtype=np.float32)
    sim_library().nbsim_legs_untwist(data.ctypes.data_as(ctypes.POINTER(ctypes.c_float)), len(frames),
                                     result.ctypes.data_as(ctypes.POINTER(ctypes.c_float)))
    if result[3] < 0.0:
        raise MemoryError('nbsim_legs_untwist found no memory for %d frames' % len(frames))
    for f, now, before in zip(frames, data, was):
        for i in LEG_TURNED_BONES:
            if not np.array_equal(now[i], before[i]):
                f['rotations'][i] = np.array(now[i], dtype=float)
    return int(result[0]), float(result[1]), float(result[2]), int(result[3])


def feet_within(frames):
    """Turns back the feet of the frames of make_clip.retarget, one motion, that lie past the limits of their ankles,
    in place, as the library does it, nbHumanoidFeetWithin: the swing about its own axis to the edge of its limits, as
    they stand for the bend of the knee, the twist to its range. Lying on the front with the toes tucked under and
    kneeling on the heels, the skeleton of a recording puts into the ankle what the toes and the foot of a person take:
    of the 3920 frames of the bank to get up of CMU a foot lay more than 5 degrees past its limits in 10.8 %, by up to 31
    degrees, and a figure the trainer put into such a frame had its feet thrown back by 9 degrees in the mean within a
    thirtieth of a second. Only the feet the library turned change, every other number stays as it was. Turn the feet
    back last, after legs_untwist and legs_out, which turn them with the legs, and before the motion is put on its
    ground. Returns the feet turned, counted per frame and side, and the most and the sum of their turns in radians, see
    nbFeetWithinResult. Since 20 December 2026, see "Füße an die Grenzen ihrer Knöchel" in the roadmap."""
    if not frames:
        return 0, 0.0, 0.0
    data = np.array([[list(r) for r in f['rotations']] for f in frames], dtype=np.float32)
    if data.shape[1:] != (19, 4):
        raise ValueError('the frames are not of the 19 bones of the library')
    was = data.copy()
    result = np.zeros(4, dtype=np.float32)
    sim_library().nbsim_feet_within(data.ctypes.data_as(ctypes.POINTER(ctypes.c_float)), len(frames),
                                    result.ctypes.data_as(ctypes.POINTER(ctypes.c_float)))
    if result[3] < 0.0:
        raise MemoryError('nbsim_feet_within found no memory for %d frames' % len(frames))
    for f, now, before in zip(frames, data, was):
        for i in FOOT_BONES:
            if not np.array_equal(now[i], before[i]):
                f['rotations'][i] = np.array(now[i], dtype=float)
    return int(result[0]), float(result[1]), float(result[2])


def elbows_within(frames):
    """Turns back the elbows of the frames of make_clip.retarget, one motion, that stretch past their limit, 5 degrees
    past straight, or bend past it, 145, in place, as the library does it, nbHumanoidElbowsWithin: the elbow to that
    limit about its hinge, and the upper arm about the shoulder by the shortest way that puts the wrist back on the
    line from the shoulder it lay on, no farther past the limits of the shoulder than it lay; the hand keeps its
    rotation against the forearm. The elbow of the figure does not give, and one that follows such a frame pulls
    against its limit. In the banks of the 36 styles of 100STYLE an elbow lay past the limit in 4.4 % of the 704 335
    frames and more than 5 degrees past it in 0.74 %, by up to 23.5, as the files of the recordings have it (LeanBack
    in 7.3 % of its frames, CrowdAvoidance in 5.3 %); in the bank to get up of CMU in 3.0 and 1.8 % of the 3920
    frames, by up to 13.2, where a nearly straight arm took the plane of its elbow from the hand, see
    make_clip.limb_aheads. Turned back so, a wrist moves by 0.5 mm in the median and by 17 mm at most; with the elbow
    alone turned back it would move by up to 112 mm. In the recordings of CrowdDNA no elbow stretches past the limit.
    An elbow lay bent past 145 degrees in 0.29  % of the frames of the styles, by up to 5.8 degrees, and in 33 frames
    of CrowdDNA by up to 3.4. Only the upper arms and forearms the library turned change, every other number stays as
    it was. Turn the elbows back before turning the arms out, see arms_out, which finds the least turns from where
    the arms then lie. Returns the elbows turned, counted per frame and side, the most and the sum of their turns in
    radians, and the arms whose shoulder held the upper arm, see nbElbowsWithinResult. Since 21 December 2026, the
    bent ones since the 22nd, on the decision of the user, see "Überstreckte Ellbogen" and "Zu weit gebeugte
    Ellbogen" in the roadmap."""
    if not frames:
        return 0, 0.0, 0.0, 0
    data = np.array([[list(r) for r in f['rotations']] for f in frames], dtype=np.float32)
    if data.shape[1:] != (19, 4):
        raise ValueError('the frames are not of the 19 bones of the library')
    was = data.copy()
    result = np.zeros(4, dtype=np.float32)
    sim_library().nbsim_elbows_within(data.ctypes.data_as(ctypes.POINTER(ctypes.c_float)), len(frames),
                                      result.ctypes.data_as(ctypes.POINTER(ctypes.c_float)))
    if result[3] < 0.0:
        raise MemoryError('nbsim_elbows_within found no memory for %d frames' % len(frames))
    for f, now, before in zip(frames, data, was):
        for i in ELBOW_TURNED_BONES:
            if not np.array_equal(now[i], before[i]):
                f['rotations'][i] = np.array(now[i], dtype=float)
    return int(result[0]), float(result[1]), float(result[2]), int(result[3])


def joints_within(frames, parts=7):
    """Takes from the frames of make_clip.retarget what lies past the limits of hips, trunk, neck and wrists, in place:
    the pelvis tilts forward where a thigh stretches back past its hip, legs as they were and the back bending instead
    (nbHumanoidHipsWithin), a bone of trunk or neck hands what is too much for it to the next ones, chest and head
    turned as they were (nbHumanoidTrunkWithin), and a hand past its wrist turns back to the edge
    (nbHumanoidHandsWithin). parts tells which: 1 the hips, 2 trunk and neck, 4 the hands, summed. Before legs_untwist,
    legs_out, elbows_within and arms_out, which look at how thighs, chest and hands lie. A bone that stays within keeps
    its rotation as it is. Returns 11 numbers, angles in radians: the poses tilted, the most and the sum of their tilts
    and the poses held back; the chains of trunk and neck shared, the most a bone of them turns, the sum of those and
    the chains with a bone still past; the hands turned back, the most and the sum of their turns. See "Übrige Gelenke
    an ihre Grenzen" in docs/Roadmap.md."""
    if not frames:
        return np.zeros(11)
    data = np.array([[list(r) for r in f['rotations']] for f in frames], dtype=np.float32)
    if data.shape[1:] != (19, 4):
        raise ValueError('the frames are not of the 19 bones of the library')
    roots = np.array([list(f['root_p']) + list(f['root_q']) for f in frames], dtype=np.float32)
    was, stood = data.copy(), roots.copy()
    result = np.zeros(11, dtype=np.float32)
    sim_library().nbsim_joints_within(data.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
                                      roots.ctypes.data_as(ctypes.POINTER(ctypes.c_float)), len(frames), parts,
                                      result.ctypes.data_as(ctypes.POINTER(ctypes.c_float)))
    if result[0] < 0.0:
        raise MemoryError('nbsim_joints_within found no memory for %d frames' % len(frames))
    for f, now, before, root, at in zip(frames, data, was, roots, stood):
        for i in range(1, 19):
            if not np.array_equal(now[i], before[i]):
                f['rotations'][i] = np.array(now[i], dtype=float)
        if not np.array_equal(root, at):
            f['root_p'], f['root_q'] = np.array(root[:3], dtype=float), np.array(root[3:], dtype=float)
    return result


def joints_past(rotations):
    """How far every joint of one pose lies past its limits as the library measures it, nbCheckPoseJoint: the rotations
    of the 19 bones against their rest pose as make_clip.retarget has them in a frame; per bone the swing and the twist
    in radians, negative within them, [19, 2]"""
    data = np.ascontiguousarray(np.array([list(r) for r in rotations], dtype=np.float32))
    if data.shape != (19, 4):
        raise ValueError('the pose is not of the 19 bones of the library')
    past = np.zeros((19, 2), dtype=np.float32)
    sim_library().nbsim_joints_past(data.ctypes.data_as(ctypes.POINTER(ctypes.c_float)), 1,
                                    past.ctypes.data_as(ctypes.POINTER(ctypes.c_float)))
    return past


def hands_flat(frames, bones, support=None):
    """Turns up the hands of the frames of make_clip.retarget, one motion, that lie lower than the rest of the body
    where it touches its ground, in place. support is one flag a keyframe for whether the body of the file touches its
    ground there, as make_clip.floor takes them; without it every keyframe counts. In such a keyframe a hand that
    points down and whose lowest point lies more than HAND_LOWER under that of every bone that is no hand turns about
    its wrist, in the upright plane it points in, until it lies no lower, or level, whichever comes first, and no
    farther than the limits of its wrist let it, as the library measures them, nbCheckPoseJoint; a hand that is past
    them already turns only where the whole turn brings it within them, else it stays as it is.

    A person propped on a hand has it flat on the ground, the wrist bent back under the weight of the body. The files
    of CMU bend the hand less and tilt it to the side instead, by up to 90 degrees, which no wrist does and the figure
    does not take, see hands in asf_amc.py: the forearm of the figure points as that of the file, 75 degrees down in
    the median of these frames, but its hand by 42 where that of the file, with its tilt, points down by 12. In 472 of
    the 4700 hands and frames of the 15 motions of CMU a hand lay lower than the rest of the body, by 32 mm in the
    median and 125 at most, all in the ten stretches of getting up, and make_clip.floor, which puts the lowest point
    of the body on the ground, lifted the body off it: by 10.2 mm in the mean of the 1315 frames in which it is low
    and touches its ground, by more than 50 mm in 8 % of them. Laying such a hand flat takes a turn of 15 degrees in
    the median and 36 at most. While the wrist of the figure bent 70 degrees back, 92 of them stopped at that limit
    and stayed lower, by up to 80 mm, nearly all in 77_16 and 77_17, and the body was lifted by 2.7 mm in the mean.
    Since the wrist bends 90 back, the same day, one stops at a limit; 19 stay lower by up to 35 mm, 18 of them lying
    level, and the body is lifted by 1.3 mm in the mean, by more than 50 mm in none of those frames.

    Every keyframe on its own: the turn comes and goes as the hand is put down and lifted, by more than 10 degrees
    from one keyframe to the next in 4 places of those motions, at most by 19.4. Only the hands turned change, every
    other number stays as it was; the hand is the last bone of its arm. Turn the hands last, after arms_out, and before
    the motion is put on its ground. Returns per hand turned its keyframe, its bone, the angle it turned by in radians
    and the share that is of the turn that lays it flat, 1 for the whole. Since 20 December 2026, see "Hände flach bis
    zur Grenze des Handgelenks" and "Handgelenk 90° nach hinten" in the roadmap."""
    up = np.array([0.0, 1.0, 0.0])
    others = [i for i in range(len(bones)) if i not in HAND_BONES]
    turned = []
    for k, f in enumerate(frames):
        if support is not None and not support[k]:
            continue
        p, q = mc.pose(bones, f['rotations'], f['root_p'], f['root_q'])
        lows = [mc.lowest_body([b], [p[i]], [q[i]]) for i, b in enumerate(bones)]
        rest = min(lows[i] for i in others)
        for i in HAND_BONES:
            ahead = mc.qrot(q[i], up)
            if bones[i]['shape'] != 0 or rest - lows[i] <= HAND_LOWER or ahead[1] >= 0.0:
                continue
            # the far end of the hand, a capsule along its bone, comes to lie on the rest of the body, level at the most
            to = min(max((rest + bones[i]['radius'] - p[i][1]) / bones[i]['end'][1], -1.0), 0.0)
            angle = float(np.arcsin(to) - np.arcsin(max(ahead[1], -1.0)))
            axis = np.cross(ahead, up)
            if np.linalg.norm(axis) < 1.0e-6:
                axis = np.cross(mc.qrot(q[i], np.array([0.0, 0.0, 1.0])), up)
            axis = mc.unit(axis)
            local = np.array(f['rotations'][i], dtype=float)
            parent = mc.qmul(q[i], mc.qconj(local))

            def turn(share):
                about = np.append(axis * np.sin(0.5 * share * angle), np.cos(0.5 * share * angle))
                return mc.unit(mc.qmul(mc.qconj(parent), mc.qmul(about, q[i])))

            def within(rotation):
                pose = list(f['rotations'])
                pose[i] = rotation
                return float(joints_past(pose)[i].max()) <= 0.0
            share = 1.0
            if not within(turn(1.0)):
                if not within(local):
                    continue
                low, high = 0.0, 1.0
                for _ in range(24):
                    share = 0.5 * (low + high)
                    low, high = (share, high) if within(turn(share)) else (low, share)
                share = low
            if share > 0.0:
                f['rotations'][i] = turn(share)
                turned.append((k, i, share * angle, share))
    return turned


def hands_round(frames, bodies):
    """Turns a hand that the file has half round about its forearm back, in the frames of make_clip.retarget, one
    motion, in place. Where a hand lies more than HAND_PAST past the range its wrist turns by, the hinge of the model
    about the hand itself, in more than half of the frames, and half round in fewer of them, every frame takes it half
    round: the turn with the forearm comes first in the joint of the hand, see nbMakeHumanoidBones, so the half turn
    goes before the rotation of the file. A hand that passes its limit in some frames only stays as it is.

    The left wrist of 90_17 of CMU, slipping, stands at 162 degrees in the file at its start and at 149 to 217 for
    3.4 s, where the same person holds it at 1 and 7 degrees at the start of 90_18 and 90_16, and goes from 169 to 380
    within 50 ms, at up to 156 rad/s, which cuts the trial there, see export_cmu.py; after that it lies at 361 to 379,
    which is 1 to 19. On the figure the hand of its first stretch lay 133 degrees from the forearm in the median, past
    the 90 a wrist turns by in all of its 103 frames by up to 89, and lies at 47 half round and in none past, with 29
    at the start of 90_18 and 22 in the median after the cut. Of the 29 other hands of the 15 stretches of CMU one lies
    past in one frame, the others in none. Only the hand turns, every other number stays to the bit. That the file is
    off by half a turn and not by another angle is taken from these numbers: 155 to 161 degrees against the other
    trials at the start, 160 between its means before and after the jump, 211 across the jump, in which the person
    falls; the file does not say it, and the markers of the trial were not read.

    bodies are those of model_joints. Returns the names of the hands turned. Since 20 December 2026, see "Linke Hand
    von 90_17" in the roadmap."""
    turned = []
    for i in HAND_BONES:
        hinge = [h for h in bodies[i][1] if abs(h[1][2]) > 0.999]
        if len(hinge) != 1 or not frames:
            continue
        low, high = hinge[0][2]

        def past(q, half):
            # the turn about the bone itself, along y in the library and along z in the model
            a = 2.0 * np.arctan2(q[1], q[3]) + (np.pi if half else 0.0)
            a = (a + np.pi) % (2.0 * np.pi) - np.pi
            return max(low - a, a - high) > HAND_PAST
        as_file = sum(past(f['rotations'][i], False) for f in frames)
        half_round = sum(past(f['rotations'][i], True) for f in frames)
        if 2 * as_file > len(frames) and half_round < as_file:
            for f in frames:
                f['rotations'][i] = mc.qmul(HALF_ROUND, np.array(f['rotations'][i], dtype=float))
            turned.append(bodies[i][0])
    return turned


def legs_out(frames, feet, tolerance=LEGS_TOLERANCE):
    """Turns the legs of the frames of make_clip.retarget, one motion, apart, in place, as the library does it,
    nbHumanoidLegsOut: where a thigh, shin or foot lies deeper than the tolerance in a bone of the other leg, the legs
    turn outward at the hips as little as they can, never farther past the limits of the hips and the ankles, a leg
    whose foot stands by one angle as long as it stands, feet per frame whether the left and the right foot stand, see
    stands. A recorded person has thinner legs than the bones of the figure and sets the feet closer, where the figure
    collides and cannot follow. Only the thighs and the feet the library turned change, every other number stays as it
    was. Turn the legs before the arms, see arms_out. Returns the legs turned, counted per frame and side, the most and
    the sum of their turns in radians, the frames whose legs still lie in each other and the turns a hip held, see
    nbLegsOutResult. Measured on 17 December 2026, see the roadmap. A standing leg turns about an axis held in the world,
    from the rotation of the root, root_q of each frame, so that its foot keeps its place where the pelvis turns over it;
    since 19 December 2026, see "Durchsicht vom 19. Dezember 2026" in the roadmap."""
    if not frames:
        return 0, 0.0, 0.0, 0, 0
    data = np.array([[list(r) for r in f['rotations']] for f in frames], dtype=np.float32)
    if data.shape[1:] != (19, 4):
        raise ValueError('the frames are not of the 19 bones of the library')
    # the root's slot, unused by the rest, carries the rotation of the root in the world, x y z w as the others
    data[:, 0] = np.array([f['root_q'] for f in frames], dtype=np.float32)
    stand = np.ascontiguousarray(np.array(feet, dtype=bool).reshape(len(frames), 2), dtype=np.uint8)
    was = data.copy()
    result = np.zeros(5, dtype=np.float32)
    sim_library().nbsim_legs_out(data.ctypes.data_as(ctypes.POINTER(ctypes.c_float)),
                                 stand.ctypes.data_as(ctypes.POINTER(ctypes.c_uint8)), len(frames),
                                 ctypes.c_float(tolerance), result.ctypes.data_as(ctypes.POINTER(ctypes.c_float)))
    if result[3] < 0.0:
        raise MemoryError('nbsim_legs_out found no memory for %d frames' % len(frames))
    for f, now, before in zip(frames, data, was):
        for i in LEG_TURNED_BONES:
            if not np.array_equal(now[i], before[i]):
                f['rotations'][i] = np.array(now[i], dtype=float)
    return int(result[0]), float(result[1]), float(result[2]), int(result[3]), int(result[4])


def soles(frames, bones):
    """Per frame and foot the four corners of its sole"""
    out = np.zeros((len(frames), 2, 4, 3))
    for k, f in enumerate(frames):
        p, q = mc.pose(bones, f['rotations'], f['root_p'], f['root_q'])
        for side, foot in enumerate(mc.FEET):
            center, half = np.array(bones[foot]['center']), np.array(bones[foot]['half'])
            corners = [center + np.array([sx * half[0], sy * half[1], -half[2]]) for sx in (-1.0, 1.0) for sy in (-1.0, 1.0)]
            out[k, side] = [p[foot] + mc.qrot(q[foot], c) for c in corners]
    return out


def stands(frames, bones):
    """Per frame whether the left and the right foot stand: see STAND_SHARE"""
    corners = soles(frames, bones)
    n = len(frames)
    lows = corners[:, :, :, 1].min(axis=2)
    span = int(round(GROUND_SPAN * mc.FPS))
    lower = lows.min(axis=1)
    ground = np.array([np.percentile(lower[max(k - span, 0):k + span + 1], 25) for k in range(n)])
    root = np.array([f['root_p'] for f in frames])
    out = np.zeros((n, 2), dtype=bool)
    for k in range(n):
        before, after = max(k - 1, 0), min(k + 1, n - 1)
        dt = (after - before) / mc.FPS
        pelvis = float(np.hypot(*(root[after, [0, 2]] - root[before, [0, 2]]))) / dt if dt > 0 else 0.0
        limit = max(STAND_SHARE * pelvis, STAND_SPEED)
        for side in range(2):
            moved = (corners[after, side] - corners[before, side]) / dt if dt > 0 else np.zeros((4, 3))
            slowest = float(np.hypot(moved[:, 0], moved[:, 2]).min())
            out[k, side] = slowest < limit and lows[k, side] - ground[k] < STAND_HEIGHT
    for side in range(2):
        out[:, side] = mc.steady(list(out[:, side]), False)
    return out


def bones_of():
    """The bones of the library, as tools/mannequin/dump_bones.c writes them"""
    return json.load(open(os.path.join(HERE, '..', 'mannequin', 'bones.json')))['bones']


# A joint held in place of its drift comes to its held pose and leaves it over this many frames of the file, see
# hold_drifting
DRIFT_BLEND = 60


def hold_drifting(scene, name):
    """Holds a joint of a BVH file of 100STYLE where its sensor drifts, in place, name the file without its end: from
    the first to the last frame DRIFT in skip_frames.py gives, the joint stays in the mean of its rotations against its
    parent in the rest of the cut, blended in and out over DRIFT_BLEND frames. Every other joint and every other file
    stays as it is."""
    if name not in DRIFT:
        return
    joint, first, start, stop, last = DRIFT[name]
    i = scene.name[joint]
    q = np.array([turns[i] for turns in scene.turns])
    at = np.arange(len(q))
    good = q[(at >= first) & (at <= last) & ((at < start) | (at > stop))]
    # q and -q are the same rotation, so the mean is the axis most of them lie along
    held = np.linalg.eigh(good.T @ good)[1][:, -1]
    share = np.clip(np.minimum((at - start) / DRIFT_BLEND, (stop - at) / DRIFT_BLEND), 0.0, 1.0)
    for k in np.flatnonzero(share > 0.0):
        scene.turns[k][i] = mc.unit(mc.slerp(q[k], held if q[k] @ held >= 0.0 else -held, share[k]))


def scene_of(path, calibration=None):
    """The scene of a BVH file, or of a C3D file of CrowdDNA, with calibration the turns of its series as
    markers.calibrate gives them"""
    if path.lower().endswith('.c3d'):
        import markers
        return markers.MarkerScene(path, calibration)
    if path.lower().endswith('.amc'):
        import asf_amc
        return asf_amc.AmcScene(asf_amc.asf_of(path), path)
    scene = mc.BvhScene(path)
    hold_drifting(scene, os.path.splitext(os.path.basename(path))[0])
    return scene


def export(scene, model, out, on_floor=False, support=None, chains=(), within=False, hands=None, flat=None):
    """The motion of a scene on the model, written to out, see the top of the file. With chains the bones of each
    spread over it, see spread; with within the feet past the limits of their ankles turned back to them, see
    feet_within; with hands, a list, a hand the file has half round is turned back and its name added to the list, see
    hands_round; with flat, a list, the hands that lie lower than the rest of the body where it touches its ground, by
    support, are turned up flat and added to the list, see hands_flat. Returns the frames of make_clip.retarget, the
    length of the legs of the library by that of the file, the hinges of the model and their angles per frame, and how
    far each lies past its range at most"""
    bones = bones_of()
    frames, scale, _, _ = mc.retarget(scene, bones)
    bodies = model_joints(model)
    names = [b['name'].replace(' ', '_') for b in bones]
    if [b[0] for b in bodies] != names:
        raise ValueError('the model does not have the bodies of bones.json in their order')
    if hands is not None:
        hands += hands_round(frames, bodies)
    spread(frames, bodies, chains)
    joints_within(frames)
    legs_untwist(frames)
    legs_out(frames, stands(frames, bones))
    elbows_within(frames)
    arms_out(frames)
    if within:
        feet_within(frames)
    touch = support(frames) if support and (on_floor or flat is not None) else None
    if flat is not None:
        flat += hands_flat(frames, bones, touch)
    if on_floor:
        mc.floor(frames, bones, support=touch)
    hinges = [h for _, hs in bodies for h in hs]
    root_pos, root_quat, local, qpos = [], [], [], []
    for f in frames:
        p, q = turn(f['root_p']), np.append(turn(f['root_q'][:3]), f['root_q'][3])
        rotations = [matrix(q)] + [matrix(np.append(turn(r[:3]), r[3])) for r in f['rotations'][1:]]
        row = list(p) + [q[3], q[0], q[1], q[2]]
        for rotation, (_, hs) in zip(rotations[1:], bodies[1:]):
            row += angles(rotation, hs) if hs else []
        root_pos.append(p)
        root_quat.append(q)
        local.append(rotations)
        qpos.append(row)
    qpos = np.array(qpos)
    low, high = np.array([h[2][0] for h in hinges]), np.array([h[2][1] for h in hinges])
    past = np.maximum(np.maximum(low - qpos[:, 7:], qpos[:, 7:] - high), 0.0).max(axis=0)
    np.savez_compressed(out, fps=mc.FPS, bodies=np.array(names), joints=np.array([h[0] for h in hinges]),
                        root_pos=np.array(root_pos), root_quat=np.array(root_quat), local_rot=np.array(local),
                        qpos=qpos, past=past)
    return frames, scale, hinges, qpos, past


def main():
    window = {a.split('=')[0]: a.split('=', 1)[1] for a in sys.argv if a.startswith(('--from=', '--to=', '--check='))}
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) != 3:
        sys.exit('export_motion.py [--from=s] [--to=s] [--floor] [--check=packages] file.bvh|file.c3d|file.amc '
                 'model.xml out.npz')
    scene = scene_of(args[0])
    if '--from' in window or '--to' in window:
        scene = mc.Window(scene, float(window.get('--from', 0.0)), float(window.get('--to', scene.duration)))
    try:
        frames, scale, hinges, qpos, past = export(scene, args[1], args[2], '--floor' in sys.argv)
    except ValueError as e:
        sys.exit(str(e))
    bones, names = bones_of(), [b['name'].replace(' ', '_') for b in bones_of()]
    worst = int(np.argmax(past))
    print('%d frames at %d per second, %.1f s, %d bodies, %d hinges; legs of the library %.3f of those of the file' % (
        len(frames), mc.FPS, (len(frames) - 1) / mc.FPS, len(names), len(hinges), scale))
    print('%d hinges lie past their range somewhere, the most %s by %.1f degrees' % (
        int(np.sum(past > 0.0)), hinges[worst][0], float(np.degrees(past[worst]))))
    if '--check' in window:
        sys.path.insert(0, window['--check'])
        import mujoco
        model = mujoco.MjModel.from_xml_path(args[1])
        data = mujoco.MjData(model)
        most = 0.0
        for f, row in zip(frames, qpos):
            data.qpos[:] = row
            mujoco.mj_kinematics(model, data)
            p, _ = mc.pose(bones, f['rotations'], f['root_p'], f['root_q'])
            most = max(most, max(float(np.linalg.norm(data.xpos[i + 1] - turn(p[i]))) for i in range(len(bones))))
        print('posed by qpos, the bodies of the model lie %.2e m beside the bones of make_clip.py at most' % most)


if __name__ == '__main__':
    main()
