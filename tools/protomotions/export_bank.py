"""export_bank.py [--styles=A,B,...] [--jobs=n] dir out_dir: every style of the 100STYLE dataset as a bank of motions
for the library, nbCreateMotionBank, F101 in the roadmap: <Style>.nbbank in out_dir, with every motion of the style
cut as export_100style.py cuts it (Frame_Cuts.csv) and put onto the bones of the library as make_clip.py does, its arms
turned out of the body of the figure as export_motion.arms_out does it, the same motion the network learns. dir holds the dataset as its zip unpacks. A bank that is there already is not
made again. With --styles only those styles, with --jobs that many at a time. Reads the files only, runs nothing from
them. Run with python3 -I, needs numpy.

The file, every number little-endian, int32 or float32:
  "NBBANK01"; version 1, bones, motions, 0; the frames a second;
  of every motion its frames and its name, 32 bytes padded with zeros;
  then of every motion and frame: the root in the world of the recording, its place in meters, y up, and its rotation
  x y z w; the rotation of every bone but the root against its rest pose, x y z w, as a keyframe has it, see
  nbKeyframe; and whether the left and the right foot stand, 1 or 0.

A foot stands where a corner of its sole moves over the ground slower than half the speed of the pelvis, and no slower
limit than 0.2 m/s, and the lowest corner of its sole is less than 4 cm above the ground; the ground is where the lower
of the two soles is in the lowest quarter of the frames within a second before and after, since recorded soles dip into
the ground by up to 3 cm here and there. A foot that stands or is in the air for two frames or
less in a row between longer spells keeps the spell around it, as make_clip.py --gait counts a step."""
import csv
import json
import os
import struct
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'mannequin'))
import make_clip as mc  # noqa: E402
sys.path.insert(0, HERE)
import export_motion as em  # noqa: E402
from skip_frames import pieces  # noqa: E402

# The frames a second of the BVH files of the dataset, as Frame_Cuts.csv counts them
SOURCE_FPS = 60.0
# A foot stands while a corner of its sole is slower than this share of the speed of the pelvis, or this speed
STAND_SHARE = 0.5
STAND_SPEED = 0.2
# and its lowest corner is less than this above the ground, which is the height of the lower sole in the lowest quarter
# of the frames within this time
STAND_HEIGHT = 0.04
GROUND_SPAN = 1.0
NAME_BYTES = 32


def find(root, name):
    for folder, _, files in os.walk(root):
        if name in files:
            return os.path.join(folder, name)
    return None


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
    """Per frame whether the left and the right foot stand, see the top of the file"""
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


def one(job):
    style, kinds, out = job
    bones = json.load(open(os.path.join(HERE, '..', 'mannequin', 'bones.json')))['bones']
    motions = []
    for kind, source, start, stop in kinds:
        scene = mc.Window(mc.BvhScene(source), start / SOURCE_FPS, stop / SOURCE_FPS)
        frames = mc.retarget(scene, bones)[0]
        em.arms_out(frames)
        motions.append(('%s_%s' % (style, kind), frames, stands(frames, bones)))
    return write(out, motions, bones)


def write(out, motions, bones):
    """The bank of motions, each its name, its frames as make_clip.retarget gives them and whether its feet stand, to
    the file out, see the top of the file; returns a line about it"""
    head = b'NBBANK01' + struct.pack('<4i', 1, len(bones), len(motions), 0) + struct.pack('<f', float(mc.FPS))
    table = b''.join(struct.pack('<i', len(frames)) + name.encode('ascii')[:NAME_BYTES].ljust(NAME_BYTES, b'\0')
                     for name, frames, _ in motions)
    rows = []
    for _, frames, feet in motions:
        for f, foot in zip(frames, feet):
            row = list(f['root_p']) + list(f['root_q'])
            for r in f['rotations'][1:]:
                row += list(r)
            row += [1.0 if foot[0] else 0.0, 1.0 if foot[1] else 0.0]
            rows.append(row)
    data = np.array(rows, dtype='<f4')
    with open(out + '.part', 'wb') as file:
        file.write(head + table + data.tobytes())
    os.replace(out + '.part', out)
    seconds = sum(len(frames) for _, frames, _ in motions) / mc.FPS
    standing = data[:, -2:].mean(axis=0)
    return '%s: %d motions, %d frames, %.1f s, %.1f MB; the left foot stands in %.0f %% of the frames, the right in %.0f %%' % (
        os.path.basename(out), len(motions), len(data), seconds, os.path.getsize(out) / 1e6, 100 * standing[0],
        100 * standing[1])


def main():
    options = {a.split('=')[0]: a.split('=', 1)[1] for a in sys.argv[1:] if a.startswith(('--styles=', '--jobs='))}
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) != 2:
        sys.exit('export_bank.py [--styles=A,B,...] [--jobs=n] dir out_dir')
    cuts = find(args[0], 'Frame_Cuts.csv')
    if cuts is None:
        sys.exit('no Frame_Cuts.csv under %s' % args[0])
    styles = options['--styles'].split(',') if '--styles' in options else None
    os.makedirs(args[1], exist_ok=True)
    jobs = []
    for row in csv.DictReader(open(cuts, encoding='utf-8', errors='replace')):
        style = row['STYLE_NAME'].strip()
        if styles is not None and style not in styles:
            continue
        out = os.path.join(args[1], style + '.nbbank')
        if os.path.exists(out):
            continue
        kinds = []
        for kind in sorted({key[:-6] for key in row if key.endswith('_START')}):
            start, stop = row[kind + '_START'].strip(), row[kind + '_STOP'].strip()
            source = find(args[0], '%s_%s.bvh' % (style, kind))
            if start.isdigit() and stop.isdigit() and source is not None:
                # without the frames where the recording is broken, see skip_frames.py: the pieces around them
                for letters, first, last in pieces(style, kind, int(start), int(stop)):
                    kinds.append((kind + letters, source, first, last))
        if kinds:
            jobs.append((style, kinds, out))
        else:
            # a style without a recording would be left out without a word
            sys.exit('%s: no recording of this style found under %s' % (style, args[0]))
    unknown = sorted(set(styles or []) - {r['STYLE_NAME'].strip() for r in csv.DictReader(open(cuts, encoding='utf-8', errors='replace'))})
    if unknown:
        sys.exit('styles not in Frame_Cuts.csv: %s' % ', '.join(unknown))
    print('%d banks to make' % len(jobs))
    with ProcessPoolExecutor(max_workers=int(options.get('--jobs', 1))) as pool:
        for line in pool.map(one, jobs):
            print(line, flush=True)


if __name__ == '__main__':
    main()
