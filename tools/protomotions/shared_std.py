"""shared_std.py: makes a checkpoint with exploration per motion (StdMode.PER_MOTION, mimic_match6.py) ready for a warm
start on other motions. Its rows of log standard deviations belong to the motions it learned on, and ProtoMotions
refuses them for a different motion file. This writes a copy whose log standard deviation is one vector, the mean of the
rows, and drops the index of the motions; ProtoMotions then gives every new motion that vector to start from. The
network and the critic are untouched.

    python -I shared_std.py IN.ckpt OUT.ckpt"""
import sys

import torch


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1
    checkpoint = torch.load(sys.argv[1], map_location='cpu', weights_only=False)
    model = dict(checkpoint['model'])
    rows = model['_actor.logstd']
    if rows.ndim != 2:
        print(f'the log standard deviation is not per motion: {tuple(rows.shape)}')
        return 1
    model['_actor.logstd'] = rows.mean(dim=0)
    out = {key: value for key, value in checkpoint.items() if key != 'motion_index'}
    out['model'] = model
    torch.save(out, sys.argv[2])
    shared = model['_actor.logstd']
    print(f'{rows.shape[0]} rows of {rows.shape[1]} made one: from {float(rows.min()):.3f} to {float(rows.max()):.3f}, '
          f'now from {float(shared.min()):.3f} to {float(shared.max()):.3f}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
