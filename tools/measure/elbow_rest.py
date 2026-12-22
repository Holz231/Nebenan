"""elbow_rest.py file.pt: where the elbows past their range to stretch sit in a motion file of ProtoMotions as
training8.sh lays it, per kind of motion: whether the forearm turns against the upper arm about the hinge at all (how
far off it, and whether the angle the rotations give is the dps of the file), and in the motions played after the banks
which styles and ways of steering hold them, how long their runs are and where the farthest are. Needs the torch of
ProtoMotions; python -I.

21 December 2026, ~/nebenan_t8d.pt of 8c3de00. In every kind of motion the forearm turns against the upper arm about
its hinge alone (off it by 0.1 degrees at most) and the angle the rotations give is the dps of the file: the packing
adds nothing. In the motions played after the banks 13 944 elbows of 13 900 frames lie past the range to stretch, in
1458 of the 4032 motions and in all three ways of steering (pad 4630 frames, hard 5246, random 4024); most in Angry
(3074), Elated (1938), Stiff (1714), Punch (1388), Rushed (1346) and LeanBack (1076). They come in 3940 runs of 3
frames in the median, 95.8 % of them of 8 frames or fewer, the longest of 28; the library fades its offset after a jump
of the bank over 0.25 s, 7.5 of these frames (NB_MATCH_FADE). The 124 elbows more than 90 degrees past are all in
Punch, at -179.5 degrees: bent past half a turn, see elbow_jumps.py. That the fading offset is the cause was measured
the same day, see rest_log.py.
See "Überstreckte Ellbogen" in docs/Roadmap.md."""
import os
import sys
from collections import Counter

import torch

DEG = 57.29578
LOWER, SLACK = -0.087, 1.0e-4
# upper arm, forearm and the hinge of the elbow among the 46 of the model, left and right
ARMS = ((7, 8, 21), (10, 11, 28))
STEERED = ('_pad_', '_hard_', '_random_')


def conj(q):
    return torch.cat((-q[..., :3], q[..., 3:]), dim=-1)


def mul(a, b):
    ax, ay, az, aw = a.unbind(-1)
    bx, by, bz, bw = b.unbind(-1)
    return torch.stack((aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                        aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz), dim=-1)


def kind_of(name):
    """The kind of a motion from the folder training8.sh packed it from, <kind>_motions"""
    folder = os.path.basename(os.path.dirname(str(name)))
    return folder[:-len('_motions')] if folder.endswith('_motions') else 'all'


def main():
    d = torch.load(sys.argv[1], weights_only=False, map_location='cpu', mmap=True)
    starts = [int(s) for s in d['length_starts'].tolist()]
    frames = [int(n) for n in d['motion_num_frames'].tolist()]
    stats = {}
    names, runs, styles, steered, far = Counter(), Counter(), Counter(), Counter(), Counter()
    worst = []
    for m, (s, n) in enumerate(zip(starts, frames)):
        name = str(d['motion_files'][m])
        base = os.path.basename(name)
        kind = kind_of(name)
        r = stats.setdefault(kind, Counter())
        g = d['grs'][s:s + n].double()
        dps = d['dps'][s:s + n].double()
        r['frames'] += n
        past_any = torch.zeros(n, dtype=torch.bool)
        for upper, fore, dof in ARMS:
            # the forearm against the upper arm: how far it turns about another axis than the hinge, y, and the angle
            # about the hinge
            q = mul(conj(g[:, upper]), g[:, fore])
            x, y, z, w = (q / q.norm(dim=-1, keepdim=True)).unbind(-1)
            off = 2.0 * torch.atan2(torch.sqrt(x * x + z * z), torch.sqrt(y * y + w * w)) * DEG
            twist = 2.0 * torch.atan2(y, w)
            twist = torch.where(twist > torch.pi, twist - 2 * torch.pi, twist)
            twist = torch.where(twist < -torch.pi, twist + 2 * torch.pi, twist)
            a = dps[:, dof]
            past = a < LOWER - SLACK
            past20 = a < LOWER - 20.0 / DEG
            r['off1'] += int((off > 1).sum())
            r['past'] += int(past.sum())
            r['past_off1'] += int((past & (off > 1)).sum())
            r['past20'] += int(past20.sum())
            r['differ1'] += int((((twist - a).abs() * DEG) > 1).sum())
            r['most_off'] = max(r['most_off'], float(off.max()))
            past_any |= past
            if kind == 'bank':
                far[base.split('_')[0]] += int((a < LOWER - 90.0 / DEG).sum())
                if bool(past20.any()):
                    k = int(a.argmin())
                    worst.append((float(a[k]) * DEG, base, k, n, 'left' if upper == 7 else 'right'))
        if kind == 'bank' and bool(past_any.any()):
            count = int(past_any.sum())
            names[base] += count
            styles[base.split('_')[0]] += count
            for t in STEERED:
                if t in base:
                    steered[t] += count
            run = 0
            for v in past_any.tolist() + [False]:
                if v:
                    run += 1
                elif run:
                    runs[run] += 1
                    run = 0

    for kind, r in sorted(stats.items()):
        print('%-6s %8d frames; an elbow off its hinge by more than 1 degree in %d, most %.1f degrees; the angle the '
              'rotations give other than dps by more than 1 degree in %d' % (
                  kind, r['frames'], r['off1'], r['most_off'], r['differ1']))
        print('       elbows stretched past the range: %d, of them off the hinge by more than 1 degree %d; more than '
              '20 degrees past: %d' % (r['past'], r['past_off1'], r['past20']))
    count = sum(runs.values())
    lengths = sorted(n for n, c in runs.items() for _ in range(c))
    print('bank, frames past by style:', styles.most_common(12))
    print('bank, frames past by way of steering:', dict(steered))
    print('bank, runs of frames past: %d, of %d frames in the median, %.1f %% of 8 frames or fewer, the longest %d' % (
        count, lengths[count // 2] if count else 0, 100.0 * sum(c for n, c in runs.items() if n <= 8) / max(count, 1),
        lengths[-1] if count else 0))
    print('bank, motions with frames past: %d; most:' % len(names), names.most_common(6))
    print('bank, elbows more than 90 degrees past by style:', {k: v for k, v in far.items() if v})
    for w in sorted(worst)[:8]:
        print('  %.1f degrees: %s frame %d of %d, arm %s' % w)


if __name__ == '__main__':
    main()
