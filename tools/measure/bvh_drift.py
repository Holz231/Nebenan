"""bvh_drift.py repo dir100 Style...: joints of the files of 100STYLE that drift: how far the mean of a joint over four
seconds turns away from the pose it holds most, against its parent, as the file has it. A gait turns a joint back and
forth, a sensor of the suit that loses its bearing turns it away over many seconds and back. Reads every motion of the
styles within its cut and prints the farthest joints. Needs numpy; python -I.

22 December 2026, the 288 files of the 36 styles, 6336 joints: two wrists turn away by more than 170 degrees, the left
ones of LimpLeft_BR (frames 1756 to 3616 more than 30) and Akimbo_SW (2176 to 5056). skip_frames.py knew only the
hardest seconds of both, where a joint jumps. Everything else past 30 degrees is an elbow that bends for a while, a head
that looks back or a knee. See "Übrige Gelenke über den Grenzen" in docs/Roadmap.md."""
import csv
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

REPO, SRC = sys.argv[1], sys.argv[2]
sys.path.insert(0, os.path.join(REPO, 'tools', 'mannequin'))
import make_clip as mc  # noqa: E402

# frames of a mean, four seconds, how far apart the means start, and from where on a joint counts as away, in degrees
SPAN, STEP, AWAY = 240, 60, 30.0
SHOWN = 40


def mean(q):
    """The mean of rotations: q and -q are the same, so the axis most of them lie along"""
    return np.linalg.eigh(q.T @ q)[1][:, -1]


def angle(q, m):
    return np.degrees(2.0 * np.arccos(np.clip(np.abs(q @ m), 0.0, 1.0)))


def one(job):
    path, first, last = job
    scene = mc.BvhScene(path)
    turns = np.array(scene.turns[first:last])
    rows = []
    for name, i in scene.name.items():
        if i == 0 or not scene.bvh.channels[i]:
            continue
        q = turns[:, i]
        held = angle(q, mean(q))
        held = mean(q[held <= np.percentile(held, 60)])
        far = [(float(angle(mean(q[s:s + SPAN])[None], held)[0]), first + s)
               for s in range(0, max(1, len(q) - SPAN + 1), STEP)]
        away = [s for d, s in far if d > AWAY]
        rows.append((*max(far), os.path.basename(path)[:-4], name, (min(away), max(away) + SPAN) if away else ''))
    return rows


def main():
    cuts = next(os.path.join(root, 'Frame_Cuts.csv') for root, _, files in os.walk(SRC) if 'Frame_Cuts.csv' in files)
    jobs = []
    for row in csv.DictReader(open(cuts, encoding='utf-8', errors='replace')):
        style = row['STYLE_NAME'].strip()
        for kind in sorted({key[:-6] for key in row if key.endswith('_START')}) if style in sys.argv[3:] else ():
            path = os.path.join(os.path.dirname(cuts), '100STYLE', style, '%s_%s.bvh' % (style, kind))
            path = path if os.path.exists(path) else os.path.join(SRC, '100STYLE', style, '%s_%s.bvh' % (style, kind))
            first, last = row[kind + '_START'].strip(), row[kind + '_STOP'].strip()
            if first.isdigit() and last.isdigit() and os.path.exists(path):
                jobs.append((path, int(first), int(last)))
    with ProcessPoolExecutor(max_workers=12) as pool:
        rows = sorted((r for part in pool.map(one, jobs) for r in part), key=lambda r: -r[0])
    print('%d files, %d joints; a mean over 4 s away by more than 30 degrees: %d, 90: %d, 150: %d' % (
        len(jobs), len(rows), *(sum(r[0] > t for r in rows) for t in (30, 90, 150))))
    for far, at, name, joint, away in rows[:SHOWN]:
        print('%6.1f  %-20s %-14s at frame %5d  more than 30 degrees in %s' % (far, name, joint, at, away))


if __name__ == '__main__':
    main()
