"""cut_motions.py IN_DIR OUT_DIR [SECONDS [OVERLAP]]: every motion of IN_DIR (the npz files of export_100style.py and
export_gait.py) in pieces of up to SECONDS, 10 by default, each overlapping the next by at least OVERLAP seconds, 1 by
default; a motion no longer than SECONDS stays whole. The pieces of a motion are as few as that allows, all of one
length, spread evenly from its start to its end. Until 17 December 2026 they were SECONDS long and the last ended with
the motion, overlapping the one before by up to 9 s: 13.9 % of the time of the pieces of the styles of 8d and 14.2 % of
those after the banks were doubled, the ends of the motions weighed more; spread evenly 9.5 and 9.1 %. For training 6
(F103 B3):
ProtoMotions weights whole motions by whether its evaluation held them, so a motion of 60 s lost at one turn was taken
as a whole more often; in pieces the same weighting falls on the hard places. OUT_DIR/pieces.csv says of every
piece the motion it came from and the frame it starts at, for pushes_of.py. Needs only numpy."""
import os
import sys

import numpy as np

TIMED = ('root_pos', 'root_quat', 'local_rot', 'qpos')


def main():
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    source, target = sys.argv[1], sys.argv[2]
    seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 10.0
    overlap = float(sys.argv[4]) if len(sys.argv) > 4 else 1.0
    os.makedirs(target, exist_ok=True)
    motions = pieces = 0
    table = ['piece,motion,start,frames,fps']
    for name in sorted(os.listdir(source)):
        if not name.endswith('.npz'):
            continue
        with np.load(os.path.join(source, name), allow_pickle=False) as data:
            arrays = {key: data[key] for key in data.files}
        frames = arrays['root_pos'].shape[0]
        if any(arrays[key].shape[0] != frames for key in TIMED if key in arrays):
            raise SystemExit('%s: its arrays do not have the same frames' % name)
        fps = int(arrays['fps'])
        most = int(round(seconds * fps))
        over = int(round(overlap * fps))
        if most - over <= 0:
            raise SystemExit('the overlap has to be shorter than a piece')
        # As few pieces as cover the motion with pieces of at most `most` frames overlapping by `over`, all of the
        # least length that does, their starts spread from 0 to the end: the steps between them are at most
        # length - over, so no two overlap by less
        count = 1 if frames <= most else -( -( frames - over ) // ( most - over ) )
        length = frames if count == 1 else -( -( frames + ( count - 1 ) * over ) // count )
        starts = [0] if count == 1 else [k * ( frames - length ) // ( count - 1 ) for k in range(count)]
        assert starts[-1] + length == frames and length <= most
        assert all(starts[k] + length - starts[k + 1] >= over for k in range(count - 1))
        stem = name[:-4]
        for k, start in enumerate(starts):
            piece = {key: (value[start:start + length] if key in TIMED else value) for key, value in arrays.items()}
            np.savez(os.path.join(target, '%s_p%02d.npz' % (stem, k)), **piece)
            table.append('%s_p%02d,%s,%d,%d,%d' % (stem, k, stem, start, piece['root_pos'].shape[0], fps))
        motions += 1
        pieces += len(starts)
    with open(os.path.join(target, 'pieces.csv'), 'w') as f:
        f.write('\n'.join(table) + '\n')
    print('%d motions in %d pieces of up to %.0f s' % (motions, pieces, seconds))


if __name__ == '__main__':
    main()
