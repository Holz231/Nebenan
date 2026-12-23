"""limit_motions.py repo file.pt [before.pt]: the joints of a motion file of ProtoMotions as training8.sh lays it
against the limits of the figure as the library measures them (nbCheckPoseJoint through nbsim_joints_past), per kind of
motion, the folder it was packed from: in how many frames any joint lies past its limits by more than 0.01, what
rounding adds, 2, 5 and 10 degrees, and per joint in how many by more than 5. With a second file the same for it, and
how many frames differ. Needs the torch of ProtoMotions and libnebenan_sim.so; python -I.

On 23 December 2026, before and after the hips, the trunk, the neck and the hands stay within their limits: a joint past
by more than 5 degrees in 2.04 and 0.76 % of the 3,226,222 frames of 8d, past at all in 8.97 and 1.94 %. What is left
are the upper arms of ArmsBehindBack, the feet and thighs to the side. See "Übrige Gelenke an ihre Grenzen" in
docs/Roadmap.md."""
import ctypes
import os
import sys

import numpy as np
import torch

sys.path.insert(0, os.path.join(sys.argv[1], 'tools', 'protomotions'))
import export_motion as em  # noqa: E402

NAMES = ['pelvis', 'belly', 'ribs', 'lower chest', 'chest', 'neck', 'head', 'upper arm L', 'forearm L', 'hand L',
         'upper arm R', 'forearm R', 'hand R', 'thigh L', 'shin L', 'foot L', 'thigh R', 'shin R', 'foot R']
STEPS = (0.01, 2.0, 5.0, 10.0)
BLOCK = 200000
FLOATS = ctypes.POINTER(ctypes.c_float)


def kind_of(name):
    """The kind of a motion from the folder training8.sh packed it from, <kind>_motions"""
    folder = os.path.basename(os.path.dirname(str(name)))
    return folder[:-len('_motions')] if folder.endswith('_motions') else 'all'


def times(a, b):
    """Rotations a times b, x y z w"""
    v, w, u, s = a[..., :3], a[..., 3:], b[..., :3], b[..., 3:]
    return np.concatenate([w * u + s * v + np.cross(v, u), w * s - (v * u).sum(axis=-1, keepdims=True)], axis=-1)


def past_of(world, bones):
    """Per frame and bone how far it lies past, in degrees, from the rotations of the bodies in the world in the axes of
    the model, x ahead and z up, x y z w"""
    world = world[:, :, [1, 2, 0, 3]].astype(np.float64)
    pose = np.zeros(world.shape, np.float32)
    pose[:, 0, 3] = 1.0
    back = np.array([-1.0, -1.0, -1.0, 1.0])
    for i, bone in enumerate(bones):
        if i > 0:
            rest = np.array(bone['q'], dtype=np.float64)
            pose[:, i] = times(rest * back, times(world[:, bone['parent']] * back, world[:, i]))
    past = np.zeros((len(pose), 19, 2), np.float32)
    em.sim_library().nbsim_joints_past(pose.ctypes.data_as(FLOATS), len(pose), past.ctypes.data_as(FLOATS))
    return np.degrees(past.max(axis=2))


def main():
    bones = em.bones_of()
    files = [torch.load(p, weights_only=False, map_location='cpu', mmap=True) for p in sys.argv[2:4]]
    for path, d in zip(sys.argv[2:4], files):
        frames = d['motion_num_frames'].numpy().astype(int)
        kinds = np.repeat([kind_of(n) for n in d['motion_files']], frames)
        past = np.concatenate([past_of(d['grs'][i:i + BLOCK].numpy(), bones) for i in range(0, len(kinds), BLOCK)])
        print(path)
        for kind in list(dict.fromkeys(kinds)) + ['']:
            of = past[kinds == kind] if kind else past
            most = of[:, 1:].max(axis=1)
            print('  %-6s %8d frames, a joint past by more than %s' % (
                kind or 'all', len(of), ', '.join('%g: %6.3f %%' % (s, 100.0 * (most > s).mean()) for s in STEPS)))
            joints = (of > 5.0).sum(axis=0)
            print('         by more than 5: %s' % ', '.join(
                '%s %d' % (NAMES[i], joints[i]) for i in np.argsort(-joints) if joints[i] > 0))
    if len(files) == 2:
        a, b = (d['grs'] for d in files)
        other = sum(int(((a[i:i + BLOCK] - b[i:i + BLOCK]).abs().amax(dim=(1, 2)) > 1.0e-4).sum())
                    for i in range(0, len(a), BLOCK))
        print('frames with a body turned other: %d of %d (%.2f %%)' % (other, len(a), 100.0 * other / len(a)))


if __name__ == '__main__':
    main()
