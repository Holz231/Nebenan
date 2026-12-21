"""elbow_wrists.py repo cmu_dir log now.nbbank a.nbbank b.nbbank...: in the frames where the elbow of the first bank
lies past its limit, 5 degrees past straight, how far the wrist of each bank lies from the wrist of the file, both
against the root, the file scaled as the export scaled it (its log); whole trials of CMU, unmirrored. And how far the
forearm of each bank points from that of the file, and the line from shoulder to wrist from that of the file. Needs
numpy; python3 -I.

21 December 2026, the bank to get up, 56 arms and frames: the wrist lies 11.3 cm from that of the file in the median
now, 11.4 with the elbows turned back by aim and 9.0 by clamp (most 20.5, 17.6 and 17.0); the line from shoulder to
wrist points 2.1, 2.0 and 2.8 degrees from that of the file in the median (most 11.0, 6.8 and 6.9). See "Überstreckte
Ellbogen" in docs/Roadmap.md."""
import os
import re
import struct
import sys

import numpy as np

repo, cmu_dir, log = sys.argv[1:4]
sys.path.insert(0, os.path.join(repo, 'tools', 'mannequin'))
sys.path.insert(0, os.path.join(repo, 'tools', 'protomotions'))
import make_clip as mc  # noqa: E402
import export_motion as em  # noqa: E402


def read(path):
    data = open(path, 'rb').read()
    _, bones, motions, _ = struct.unpack('<4i', data[8:24])
    table, at = [], 28
    for _ in range(motions):
        table.append((data[at + 4:at + 36].rstrip(b'\0').decode(), struct.unpack('<i', data[at:at + 4])[0]))
        at += 36
    return table, np.frombuffer(data[at:], dtype='<f4').reshape(-1, 7 + 4 * (bones - 1) + 2).astype(float)


def ang(a, b):
    return float(np.degrees(np.arccos(np.clip(np.dot(mc.unit(a), mc.unit(b)), -1.0, 1.0))))


scales = {}
for line in open(log):
    m = re.match(r'(\S+): .* legs x ([0-9.]+)', line)
    if m:
        scales[m.group(1)] = float(m.group(2))
bones = em.bones_of()
banks = [read(p) for p in sys.argv[4:]]
labels = [os.path.basename(os.path.dirname(p)) for p in sys.argv[4:]]
table = banks[0][0]
rows = {label: [] for label in labels}
start = 0
for name, frames in table:
    if name in scales and not name.endswith('_mirror') and os.path.exists(os.path.join(cmu_dir, name + '.amc')):
        scene = em.scene_of(os.path.join(cmu_dir, name + '.amc'))
        for side, (upper, fore, hand), (js, je, jw) in (('left', (7, 8, 9), ('lhumerus', 'lradius', 'lwrist')),
                                                       ('right', (10, 11, 12), ('rhumerus', 'rradius', 'rwrist'))):
            r = banks[0][1][start:start + frames, 7 + 4 * (fore - 1):7 + 4 * fore]
            flex = np.degrees(2.0 * np.arctan2(r[:, 0], r[:, 3]))
            flex = (flex + 180.0) % 360.0 - 180.0
            for k in np.nonzero(flex < -5.001)[0]:
                pf, _ = scene.world(min(k / mc.FPS, scene.duration))
                want = scales[name] * (pf[scene.name[jw]] - pf[0])
                fore_file = pf[scene.name[jw]] - pf[scene.name[je]]
                line_file = pf[scene.name[jw]] - pf[scene.name[js]]
                for label, (_, arr) in zip(labels, banks):
                    row = arr[start + k]
                    rot = [np.array([0.0, 0.0, 0.0, 1.0])] + [row[7 + 4 * j:11 + 4 * j] for j in range(18)]
                    p, _ = mc.pose(bones, rot, row[0:3], row[3:7])
                    rows[label].append((name, k, side, float(np.linalg.norm((p[hand] - p[0]) - want)),
                                        ang(p[hand] - p[fore], fore_file), ang(p[hand] - p[upper], line_file),
                                        float(flex[k])))
    start += frames
print('joints of the file used: humerus, radius, wrist; %d arms and frames with the elbow of %s past its limit' % (
    len(rows[labels[0]]), labels[0]))
for label in labels:
    v = np.array([r[3:6] for r in rows[label]])
    print('%-6s wrist from that of the file: median %.1f, 95 %% %.1f, most %.1f cm; forearm from that of the file: '
          'median %.1f, most %.1f degrees; line shoulder to wrist from that of the file: median %.1f, most %.1f degrees'
          % (label, 100 * np.median(v[:, 0]), 100 * np.percentile(v[:, 0], 95), 100 * v[:, 0].max(), np.median(v[:, 1]),
              v[:, 1].max(), np.median(v[:, 2]), v[:, 2].max()))
base = np.array([r[3] for r in rows[labels[0]]])
for label in labels[1:]:
    v = np.array([r[3] for r in rows[label]])
    print('%-6s against %s: nearer to the file in %d, farther in %d; by median %+.1f, least %+.1f, most %+.1f cm' % (
        label, labels[0], (v < base - 1e-4).sum(), (v > base + 1e-4).sum(), 100 * np.median(v - base),
        100 * (v - base).min(), 100 * (v - base).max()))
names = sorted({r[0] for r in rows[labels[0]]})
for name in names:
    line = name + ':'
    for label in labels:
        v = [r[3] for r in rows[label] if r[0] == name]
        line += ' %s median %.1f most %.1f cm;' % (label, 100 * np.median(v), 100 * max(v))
    print(line + ' %d frames' % len(v))
