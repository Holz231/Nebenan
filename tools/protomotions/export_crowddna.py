"""export_crowddna.py [--jobs=n] dir model.xml out_dir: every trial of the CrowdDNA push recovery dataset (Thomas
Chatagnon, Inria, DOI 10.5281/zenodo.10512652, CC BY 4.0) on the model of export_mjcf.c, as export_motion.py writes a
motion, and the push of each. dir holds the dataset as its archive unpacks: a folder per series, a person in a block
(S0_NI to S20_SI), with a folder per trial (PH0_1 to PL180_2) that holds the markers as <trial>.c3d and the force of the
pole as CSV_export/ForceSensor.csv. tools/mannequin/markers.py makes joints of the markers, with the turns of the series
it belongs to. Each trial becomes <series>_<trial>.npz in out_dir at 30 frames per second, whole where the cameras got
every frame right; where they got some wrong (markers.faults), the clean frames around the push, if those start at least
BEFORE seconds before it and end at least AFTER seconds after it, else none; and none where they got a frame of the push
wrong. A trial whose row is there already is not made again, so the script goes on where it stopped. With --jobs that
many at a time, 1 without it.

pushes.csv in out_dir has a row per trial, the times in seconds from the start of its motion:
  trial            series and trial, as the name of its .npz
  first, last      the frames of the file the motion holds, at 200 per second, from 0
  level, angle     as the dataset names the trial: L, M or H, and 0 to 180; angle 0 pushes the person to the left, 90
                   ahead, from behind, and 180 to the right
  start, peak, end where the force of the pole first goes over PUSH of its peak around it, is highest, and last is over
  impulse, force   the force over that time, in N s, and its peak, in N; filtered by the dataset at 5 Hz
  toward           where the pole points at the peak on the ground, in degrees in the frame of the person at the start
                   of the trial: 0 ahead, 90 to the left. See pole_of
  x, y, z          the same as a unit vector in the axes of the model, x ahead, y left, z up, as the motion is
  bone             the bone of the library the pole meets at the peak, as the motion poses it: the first shape along the
                   pole from its end, see surface
  distance         how far the end of the pole lies from where it meets that bone, in meters
  met              yes, or no where the pole passes the body within REACH: then the bone nearest to the end of the pole
  height           how high that end is, in meters, in the size of the library
  scale            the legs of the library by those of the person
  swapped          the pairs of markers whose names left and right the file mixed up, see markers.py
  past, most       how many hinges of the model the motion takes past their range, and the most by which, in degrees
<trial>.push.json holds the row and, for the push in the simulator (see sim/nebenan/pushes.py):
  frame            the frame of the motion nearest to the peak, at 30 per second
  tip              where the end of the pole is at the peak, in meters in the world of the motion, in the axes of the
                   model, as root_pos has it
  at               where the pole meets the bone, the same way; the end of the pole where it met none
  local            that point in the frame of the bone, in the axes of the model, as its body lies in the motion
  mass             the mass of the person in kilograms, from Anonymous_Anat_Info.csv of the dataset
  rate, curve      the force of the pole from start to end, rate samples a second, in newtons, filtered by the dataset
A trial that cannot be made is a row with its reason. Reads the files only, runs nothing from them. Run with python3 -I,
needs numpy."""
import csv
import glob
import itertools
import json
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'mannequin'))
import export_motion as em  # noqa: E402
import make_clip as mc  # noqa: E402
import markers  # noqa: E402

# The push lasts while the force of the pole is over this share of its peak
PUSH = 0.05
# A motion cut out of a trial with wrong frames starts at least this many seconds before the push, the calm frames that
# give it its bind pose and its turns, and ends at least this many after it. Half the people of the dataset stand still
# again 0.56 s after a push ends, nine in ten 1.44 s after it; a trial goes on for 2.18 s after it, the median
BEFORE = markers.CALM
AFTER = 1.0
# A push whose force stays under this, in N, the sensor did not record: three trials of the dataset stay under 0.2 N
LEAST = 10.0
# The three markers on the pole, in meters from the one at the end that pushes: the medians over the peaks of all trials
POLE = {'tip': 0.0, 'middle': 0.455, 'far': 1.091}
# How far along the pole, from its end, it may meet a bone, in meters: the end lies 0.18 m from the body in the median at
# the peak, 0.23 m in nine of ten trials, as the size of the library makes the person thinner than they are
REACH = 0.6
# The pole is seen whole where the distances of its markers lie this near those of POLE, in meters: at the peak in 1225
# of the 1257 trials whose force the sensor recorded; in the other 32 one marker lies off the pole, in 13 of them all
# through the series S15_NI
FIT = 0.01
COLUMNS = ('trial', 'first', 'last', 'level', 'angle', 'start', 'peak', 'end', 'impulse', 'force', 'toward', 'x', 'y',
           'z', 'bone', 'distance', 'met', 'height', 'scale', 'swapped', 'past', 'most')


def series(root):
    """The folders of the series under root, each with its trials"""
    out = {}
    for path in sorted(glob.glob(os.path.join(root, '*', '*', '*.c3d'))):
        out.setdefault(os.path.dirname(os.path.dirname(path)), []).append(path)
    return out


def calibrate(paths):
    try:
        return markers.calibrate(paths)
    except ValueError as e:
        return str(e)


def distance(bone, x):
    """How far a point x in the frame of a bone lies from the surface of its shape, below 0 inside: the capsule from
    start to end with its radius, the box, or the box with its edges rounded by its radius as the library rounds them
    (the hull of the library lies within a millimeter of it)"""
    if bone['shape'] == 0:
        a, e = np.array(bone['start']), np.array(bone['end'])
        t = np.clip(np.dot(x - a, e - a) / max(np.dot(e - a, e - a), 1e-12), 0.0, 1.0)
        return float(np.linalg.norm(x - (a + t * (e - a))) - bone['radius'])
    half = np.array(bone['half'])
    r = 0.0 if bone['shape'] == 1 else min(max(bone['radius'], 0.0), 0.95 * float(half.min()))
    q = np.abs(x - np.array(bone['center'])) - (half - r)
    return float(np.linalg.norm(np.maximum(q, 0.0)) + min(float(q.max()), 0.0) - r)


def nearest(bones, poses, x):
    """How far a point in the world lies from the nearest shape of a bone, and which bone that is"""
    p, q = poses
    return min((distance(bone, mc.qrot(mc.qconj(q[i]), x - p[i])), i) for i, bone in enumerate(bones))


def surface(bones, poses, tip, pole):
    """Where the pole meets the body: from its end along the pole to the first point on the shape of a bone, stepping
    each time as far as the nearest shape lies. Gives the index of the bone, that point in the world, how far along the
    pole it lies and True; where the pole passes the body within REACH, the bone nearest to the end of the pole, the end
    itself, how far it lies from that bone and False. Until 14 December 2026 every bone counted as a capsule from start
    to end and the bone nearest to the end of the pole was taken: of the 1182 pushes 947 went to an upper arm, though the
    pole met the chest first in 766 of them."""
    along = 0.0
    while along <= REACH:
        gap, i = nearest(bones, poses, tip + along * pole)
        if gap < 1e-4:
            return i, tip + along * pole, along, True
        along += max(gap, 1e-4)
    gap, i = nearest(bones, poses, tip)
    return i, tip, gap, False


def pole_of(m, top):
    """Where the marker at the end of the pole that pushes lies at frame top, and which way the pole points. The names
    of its markers are not trusted: in one trial the cameras gave them each other's names. Under whatever names their
    three distances fit those of POLE within FIT, else the cameras did not see the pole whole and the trial is
    refused"""
    for tip, middle, far in itertools.permutations(('P1', 'P2', 'P3')):
        p = {'tip': m[tip][top], 'middle': m[middle][top], 'far': m[far][top]}
        if all(abs(np.linalg.norm(p[u] - p[v]) - (POLE[v] - POLE[u])) <= FIT
               for u, v in (('tip', 'middle'), ('middle', 'far'), ('tip', 'far'))):
            return p['tip'], mc.unit(p['tip'] - p['far'])
    raise ValueError('the cameras did not see the pole whole at the peak')


def masses(root):
    """The mass of every person of the dataset in kilograms, by the name of the person (S0 to S20)"""
    with open(os.path.join(root, 'Anonymous_Anat_Info.csv'), newline='') as f:
        return {row['Pseudo']: float(row['Mass']) for row in csv.DictReader(f)}


def one(job):
    path, model, out, calibration, mass = job
    name = os.path.basename(out)[:-4]
    trial = os.path.basename(os.path.dirname(path))
    row = {'trial': name, 'level': trial[1], 'angle': trial[2:].split('_')[0]}
    try:
        if isinstance(calibration, str):
            raise ValueError(calibration)
        m, rate, _ = markers.load(path)
        count = len(m['C7'])
        force = np.loadtxt(os.path.join(os.path.dirname(path), 'CSV_export', 'ForceSensor.csv'), delimiter=',', ndmin=1)
        if len(force) != count:
            raise ValueError('the force has %d samples, the markers %d frames' % (len(force), count))
        top = int(np.argmax(force))
        if force[top] < LEAST:
            raise ValueError('the force sensor recorded no push, %.1f N at most' % force[top])
        above = force > PUSH * force[top]
        start, end = top, top
        while start > 0 and above[start - 1]:
            start -= 1
        while end < len(force) - 1 and above[end + 1]:
            end += 1
        bad = np.where(markers.faults(m, rate))[0]
        if np.any((bad >= start) & (bad <= end)):
            raise ValueError('the cameras got frames of the push wrong')
        first = int(bad[bad < start].max()) + 1 if np.any(bad < start) else 0
        last = int(bad[bad > end].min()) - 1 if np.any(bad > end) else count - 1
        if (start - first) / rate < BEFORE or (last - end) / rate < AFTER:
            raise ValueError('the cameras got frames wrong %.2f s before the push and %.2f s after it' % (
                (start - first) / rate, (last - end) / rate))
        end_of_pole, pole = pole_of(m, top)
        scene = markers.MarkerScene(path, calibration, first, last)
        frames, scale, hinges, _, past = em.export(scene, model, out + '.part.npz')
        os.replace(out + '.part.npz', out)
        m = scene.markers
        force, top, start, end = force[first:last + 1], top - first, start - first, end - first
        # left and ahead of the person at the start, on the ground
        left = np.mean(m['LFWT'][:40] - m['RFWT'][:40], axis=0) * np.array([1.0, 0.0, 1.0])
        left = left / np.linalg.norm(left)
        ahead = np.cross(left, [0.0, 1.0, 0.0])
        toward = np.degrees(np.arctan2(np.dot(pole, left), np.dot(pole, ahead)))
        bones = em.bones_of()
        k = min(int(round(top / scene.rate * mc.FPS)), len(frames) - 1)
        lift = frames[0]['root_p'][1] - scene.world(0.0)[0][0][1] * scale
        tip = end_of_pole * scale + np.array([0.0, lift, 0.0])
        posed = mc.pose(bones, frames[k]['rotations'], frames[k]['root_p'], frames[k]['root_q'])
        index, at, distance, met = surface(bones, posed, tip, mc.unit(pole))
        bone = bones[index]['name']
        p, q = posed
        local = mc.qrot(mc.qconj(q[index]), at - p[index])
        axes = em.turn(pole)
        row.update({'first': str(first), 'last': str(last),
                    'start': '%.3f' % (start / scene.rate), 'peak': '%.3f' % (top / scene.rate),
                    'end': '%.3f' % (end / scene.rate),
                    'impulse': '%.2f' % (np.clip(force[start:end + 1], 0.0, None).sum() / scene.rate),
                    'force': '%.1f' % force[top], 'toward': '%.0f' % toward,
                    'x': '%.3f' % axes[0], 'y': '%.3f' % axes[1], 'z': '%.3f' % axes[2], 'bone': bone,
                    'distance': '%.3f' % distance, 'met': 'yes' if met else 'no', 'height': '%.3f' % tip[1], 'scale': '%.3f' % scale,
                    'swapped': ' '.join(scene.swapped), 'past': str(int(np.sum(past > 0.0))),
                    'most': '%.1f' % float(np.degrees(past.max())),
                    'frame': k, 'tip': [round(float(v), 4) for v in em.turn(tip)],
                    'at': [round(float(v), 4) for v in em.turn(at)],
                    'local': [round(float(v), 4) for v in em.turn(local)], 'mass': mass, 'rate': float(scene.rate),
                    'curve': [round(float(v), 2) for v in force[start:end + 1]]})
        line = '%s: %.1f s, %s N s, toward %s deg, at the %s, %s hinges past their range' % (
            name, scene.duration, row['impulse'], row['toward'], bone, row['past'])
    except (ValueError, OSError) as e:
        # a trial refused leaves no motion behind, also none of an earlier run
        for left_over in (out + '.part.npz', out):
            if os.path.exists(left_over):
                os.remove(left_over)
        row['bone'] = 'failed: %s' % str(e)[:160]
        line = '%s: failed, %s' % (name, str(e)[:160])
    with open(out[:-4] + '.push.json.part', 'w') as f:
        json.dump(row, f)
    os.replace(out[:-4] + '.push.json.part', out[:-4] + '.push.json')
    return line


def main():
    options = {a.split('=')[0]: a.split('=', 1)[1] for a in sys.argv[1:] if a.startswith('--jobs=')}
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) != 3:
        sys.exit('export_crowddna.py [--jobs=n] dir model.xml out_dir')
    os.makedirs(args[2], exist_ok=True)
    found = series(args[0])
    if not found:
        sys.exit('no trial under %s' % args[0])
    people = masses(args[0])
    todo, kept = {}, 0
    for folder, paths in found.items():
        for path in paths:
            name = '%s_%s' % (os.path.basename(folder), os.path.basename(os.path.dirname(path)))
            out = os.path.join(args[2], name + '.npz')
            if os.path.exists(out[:-4] + '.push.json'):
                kept += 1
            else:
                todo.setdefault(folder, []).append((path, out))
    print('%d trials to make in %d series, %d there already' % (sum(len(v) for v in todo.values()), len(todo), kept),
          flush=True)
    with ProcessPoolExecutor(max_workers=int(options.get('--jobs', 1))) as pool:
        turns = dict(zip(todo, pool.map(calibrate, [found[f] for f in todo])))
        jobs = [(path, args[1], out, turns[folder], people[os.path.basename(folder).split('_')[0]])
                for folder, items in todo.items() for path, out in items]
        for line in pool.map(one, jobs):
            print(line, flush=True)
    rows = []
    for path in sorted(glob.glob(os.path.join(args[2], '*.push.json'))):
        rows.append(json.load(open(path)))
    with open(os.path.join(args[2], 'pushes.csv'), 'w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=COLUMNS)
        writer.writeheader()
        for row in rows:
            writer.writerow({k: row.get(k, '') for k in COLUMNS})
    failed = sum(1 for r in rows if r.get('bone', '').startswith('failed'))
    print('pushes.csv: %d trials, %d failed' % (len(rows), failed))


if __name__ == '__main__':
    main()
