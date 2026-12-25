"""motion_subset.py motions.pt out.pt share seed: a share of the motions of a file that to_proto.py and merge_motions.py
of tools/protomotions packed, drawn by chance and of every kind the same share, with what lies beside the file: the
pushes of the motions it keeps, and the kinds. For trainings that only compare two recipes: they need less time to come
round to every motion, and the motions left out measure what a network does with what it has not learned. Run from the
root of a checkout of ProtoMotions, in its environment."""
import json
import os
import shutil
import sys

import numpy as np
import torch


def stem(path):
    return os.path.splitext(os.path.basename(str(path)))[0]


def main():
    source, out, share, seed = sys.argv[1], sys.argv[2], float(sys.argv[3]), int(sys.argv[4])
    motions = torch.load(source, map_location='cpu', weights_only=False, mmap=True)
    files = motions['motion_files']
    kinds = [os.path.basename(os.path.dirname(str(f))) for f in files]
    random, keep = np.random.default_rng(seed), []
    for kind in dict.fromkeys(kinds):
        of_kind = [i for i, k in enumerate(kinds) if k == kind]
        keep += random.choice(of_kind, round(len(of_kind) * share), replace=False).tolist()
    keep.sort()

    # A tensor has a row for every frame of all motions, one after the other, or one for every motion
    first, frames = motions['length_starts'].tolist(), motions['motion_num_frames'].tolist()
    assert first == np.cumsum([0] + frames[:-1]).tolist()
    drawn = {}
    for key, value in motions.items():
        if key == 'motion_files':
            drawn[key] = tuple(value[i] for i in keep)
        elif key == 'length_starts':
            drawn[key] = torch.tensor(np.cumsum([0] + [frames[i] for i in keep[:-1]]), dtype=value.dtype)
        elif len(value) == sum(frames):
            drawn[key] = torch.cat([value[first[i]:first[i] + frames[i]] for i in keep])
        else:
            assert len(value) == len(files), key
            drawn[key] = value[keep].clone()
    torch.save(drawn, out)

    here, there = os.path.splitext(source)[0], os.path.splitext(out)[0]
    pushed = 0
    if os.path.exists(here + '.pushes.json'):
        with open(here + '.pushes.json') as file:
            pushes = json.load(file)
        names = {stem(f) for f in drawn['motion_files']}
        pushes = {name: value for name, value in pushes.items() if name in names}
        pushed = len(pushes)
        with open(there + '.pushes.json', 'w') as file:
            json.dump(pushes, file)
    if os.path.exists(here + '.sources'):
        shutil.copy(here + '.sources', there + '.sources')
    print('%d of %d motions, %.1f h, %d with pushes' % (len(keep), len(files), sum(frames[i] for i in keep) / 108000,
                                                        pushed))


if __name__ == '__main__':
    main()
