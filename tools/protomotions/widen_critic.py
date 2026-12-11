"""widen_critic.py OLD.ckpt NEW.ckpt EXTRA: a checkpoint of mimic_match.py made ready for a warm start of
mimic_match6.py, whose critic reads EXTRA more numbers behind its old inputs (critic_future_poses, 1026 for the robot
nebenan). The first layer of the critic gets EXTRA columns of zeros and its normalization a mean of 0 and a variance of
1 for them: at the start it judges as before and learns to use what it sees ahead. The network that acts stays as it
is. Only the weights count in a warm start; the rest of the checkpoint is copied as it is."""
import sys

import torch


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    old, new, extra = sys.argv[1], sys.argv[2], int(sys.argv[3])
    checkpoint = torch.load(old, map_location='cpu', weights_only=False)
    model = dict(checkpoint['model'])
    weight = model['_critic.mlp.0.weight']
    mean = model['_critic.norm.running_obs_norm.mean']
    if weight.shape[1] != mean.shape[0]:
        raise SystemExit('%s: the critic reads %d numbers, its normalization knows %d' % (old, weight.shape[1], mean.shape[0]))
    model['_critic.mlp.0.weight'] = torch.cat([weight, weight.new_zeros(weight.shape[0], extra)], dim=1)
    for name, fill in (('mean', 0.0), ('var', 1.0)):
        key = '_critic.norm.running_obs_norm.' + name
        model[key] = torch.cat([model[key], model[key].new_full((extra,), fill)])
    torch.save(dict(checkpoint, model=model), new)
    print('%s: the critic reads %d numbers instead of %d' % (new, weight.shape[1] + extra, weight.shape[1]))


if __name__ == '__main__':
    main()
