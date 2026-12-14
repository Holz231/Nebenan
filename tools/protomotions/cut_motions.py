"""cut_motions.py IN_DIR OUT_DIR [SECONDS [OVERLAP]]: every motion of IN_DIR (the npz files of export_100style.py and
export_gait.py) in pieces of SECONDS, 10 by default, the next starting OVERLAP seconds before the last ends, 1 by
default; the last piece ends with the motion, a motion no longer than SECONDS stays whole. For training 6 (F103 B3):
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
        length = int(round(seconds * fps))
        stride = length - int(round(overlap * fps))
        if stride <= 0:
            raise SystemExit('the overlap has to be shorter than a piece')
        starts = list(range(0, max(frames - length, 0) + 1, stride))
        if starts[-1] + length < frames:
            starts.append(frames - length)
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
