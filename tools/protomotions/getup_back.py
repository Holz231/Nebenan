"""getup_back.py: takes the pieces out of the motions of getting up that begin on the back, to let a network learn them
alone before the mixture of training 9 (E11 R3 in docs/Roadmap.md): there they are 2 of 100 motions, and no short
run learned them. The network of training 8d gets up from there already and needs no such stage (31 December 2026).
training9.sh writes them beside its motion file with this. In the environment of ProtoMotions:

  ~/ProtoMotions/.venv/bin/python -I tools/protomotions/getup_back.py GETUP.pt BACK.pt
      [--unseen UNSEEN.pt] [--learned LEARNED.pt]

GETUP.pt is what training9.sh packs of getting up alone, getup.pt in its WORK. A piece counts as on the back if the
front of the pelvis points up half a second in, when the pose the ragdoll took has faded into the recording; only the
first piece of a fall does, a later one begins on the way up. With --unseen a third of the falls goes there instead,
with their mirror images, for tools/measure/getup_net.py to measure on; with --learned none of them from a file a
network has learned already. BACK.sources is written too, mimic_match8.py asks for it."""
import argparse
import os
import re

import numpy as np
import torch

# The frames at 30 Hz until the pose the ragdoll took has faded into the recording
FADED = 15


def belly_up(turned):
    """How far the front of the pelvis points up, from 1 on the back to -1 on the belly, of rotations x y z w: the x
    axis of a body of the model points ahead"""
    x, y, z, w = (turned[..., i] for i in range(4))
    return 2.0 * (x * z - w * y)


def write(path, motions, which):
    """The motions of which alone, in the order given"""
    count, first = (motions[key].numpy().astype(int) for key in ('motion_num_frames', 'length_starts'))
    frames = np.concatenate([np.arange(first[i], first[i] + count[i]) for i in which])
    out = {}
    for key, value in motions.items():
        if key == 'motion_files':
            out[key] = tuple(value[i] for i in which)
        elif key == 'length_starts':
            starts = np.concatenate([[0], np.cumsum(count[which])[:-1]])
            out[key] = torch.tensor(starts, dtype=value.dtype)
        else:
            out[key] = value[frames if len(value) == count.sum() else which].clone()
    torch.save(out, path)
    print('%s: %d pieces, %.1f min' % (path, len(which), len(frames) / 30.0 / 60.0))


def names_of(motions):
    return [os.path.basename(str(name)) for name in motions['motion_files']]


def fall(name):
    """The fall a piece is from, the same for its mirror image"""
    return re.match(r'(.+_getup_\d+)', name)[1]


def main():
    parser = argparse.ArgumentParser(description='the pieces of getting up that begin on the back')
    parser.add_argument('motions')
    parser.add_argument('out')
    parser.add_argument('--unseen')
    parser.add_argument('--learned')
    args = parser.parse_args()
    motions = torch.load(args.motions, map_location='cpu', weights_only=False)
    names = names_of(motions)
    count, first = (motions[key].numpy().astype(int) for key in ('motion_num_frames', 'length_starts'))
    up = belly_up(motions['grs'].numpy()[:, 0])
    back = [i for i, name in enumerate(names)
            if name.endswith('_p00.motion') and count[i] > FADED + 1 and up[first[i] + FADED + 1] > 0.5]
    falls, left = sorted({fall(names[i]) for i in back}), set()
    if args.unseen:
        learned = set()
        if args.learned:
            known = torch.load(args.learned, map_location='cpu', weights_only=False, mmap=True)
            learned = {match[1] for match in (re.match(r'(.+_getup_\d+)', name) for name in names_of(known)) if match}
        free = [name for name in falls if name not in learned]
        left = set(np.random.default_rng(27).choice(free, len(falls) // 3, replace=False))
        write(args.unseen, motions, np.array([i for i in back if fall(names[i]) in left]))
    write(args.out, motions, np.array([i for i in back if fall(names[i]) not in left]))
    with open(os.path.splitext(args.out)[0] + '.sources', 'w', encoding='utf-8') as file:
        file.write('getup\n')


if __name__ == '__main__':
    main()
