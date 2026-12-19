"""pushes_of.py push_dir cut_dir out.json: the pushes of the recordings of CrowdDNA for the pieces the training learns,
E16 in the roadmap. push_dir is the out_dir of export_crowddna.py, with a <trial>.push.json beside every motion;
cut_dir the out_dir of cut_motions.py, made of those motions mirrored by vary_npz.py --mirror, with its pieces.csv.
Every piece during which a pole pushes gets an entry under its name, which is the name of its .motion file and so of
the motion in the packed file of ProtoMotions:
  start            when the push begins, in seconds from the start of the piece; below 0 where the piece begins in it
  rate, curve      the force of the pole from the start of the push to its end, rate samples a second, in newtons
  direction        where the pole pushes, a unit vector in the axes of the model, x ahead, y left, z up
  bone, local      the body of the model the pole meets and the point where it meets it in the frame of that body, in
                   meters in the axes of the model, see surface in export_crowddna.py
  scale, mass      the legs of the library by those of the person and the mass of the person in kilograms, for the
                   strength on the figure, see sim/nebenan/pushes.py
  trial, mirrored  the trial it comes from, and whether the piece is of its mirror image
A mirrored piece has the push mirrored as vary_npz.py mirrors the motion, across the plane y = 0 of the model: the
direction and the point turned over in y, the bone of the other side. Reads json and csv only. Run with python3 -I."""
import csv
import json
import os
import sys


def other(name):
    for a, b in (('_left', '_right'), ('_right', '_left')):
        if name.endswith(a):
            return name[:-len(a)] + b
    return name


def main():
    if len(sys.argv) != 4:
        sys.exit('pushes_of.py push_dir cut_dir out.json')
    push_dir, cut_dir, out = sys.argv[1:]
    with open(os.path.join(cut_dir, 'pieces.csv')) as f:
        pieces = list(csv.DictReader(f))
    table, pushed, calm, mirrored, cut = {}, 0, 0, 0, 0
    for piece in pieces:
        motion = piece['motion']
        trial, mirror = (motion[:-len('_mirror')], True) if motion.endswith('_mirror') else (motion, False)
        path = os.path.join(push_dir, trial + '.push.json')
        if not os.path.exists(path):
            continue
        with open(path) as f:
            row = json.load(f)
        if 'frame' not in row or 'at' not in row:
            if str(row.get('bone', '')).startswith('failed'):
                continue
            # a push of an export before the pushes had their frame, 8298c15, or before they met the bone the pole meets:
            # until 14 December 2026 the first skipped without a word, so that a training given those motions had no
            # push at all
            sys.exit('%s is of an older export_crowddna.py, write the motions again' % path)
        fps, first, frames = float(piece['fps']), int(piece['start']), int(piece['frames'])
        start = float(row['start']) - first / fps
        # the piece ends at its last frame, as ProtoMotions ends the motion, motion_length in simulator_state.py: a
        # push that begins there never acts, until 19 December 2026 such were listed and not counted as cut through
        end = (frames - 1) / fps
        rate, curve = float(row['rate']), [float(v) for v in row['curve']]
        if start + len(curve) / rate <= 0.0 or start >= end:
            calm += 1
            continue
        direction = [float(row['x']), float(row['y']), float(row['z'])]
        local = [float(v) for v in row['local']]
        bone = row['bone'].replace(' ', '_')
        if mirror:
            direction[1], local[1], bone = -direction[1], -local[1], other(bone)
            mirrored += 1
        cut += int(start < 0.0 or start + len(curve) / rate > end)
        table[piece['piece']] = dict(start=round(start, 4), rate=rate, curve=curve, direction=direction, bone=bone,
                                     local=local, scale=float(row['scale']), mass=float(row['mass']), trial=trial,
                                     mirrored=mirror)
        pushed += 1
    with open(out + '.part', 'w') as f:
        json.dump(table, f)
    os.replace(out + '.part', out)
    print('%d pieces, %d with a push (%d of them mirrored, %d cut through it), %d of a trial with a push but none in '
          'the piece' % (len(pieces), pushed, mirrored, cut, calm))


if __name__ == '__main__':
    main()
