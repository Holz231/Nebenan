"""elbow_file.py repo dump_dir 100style_dir jobs [Style...]: the elbows of every file of 100STYLE as the file has them,
against those of the figure in the banks. Of each elbow joint of a file the forearm in the frame of the upper arm, the
side it bends to where it is bent by 30 degrees or more (the hinge of the file; without such a frame forward, +z, as
make_clip.limb_aheads takes it), and the bend signed by that side, negative where it bends the other way. Against the
angle of the elbow of the figure in the dump of the bank (elbow_past.py says how to write it), frame k of a motion at
frame start + 2 k of the file. Prints the sums a side and the motions with the most frames. Reads the files only.
Needs numpy; python3 -I.

21 December 2026, the 288 files of the 36 styles of 8d: where the figure has an elbow more than 5 degrees past its limit
(below -10; 4231 frames left, 1191 right), the file has it below -8 in every frame and below -10 in 3598 and 907, the
figure 0.4 and 0.5 degrees lower than the file in the median and 2.8 and 3.6 at most. In the 16 motions a side with
the most such frames, the channel the elbow of the file bends about (Y: -30 to -66 degrees left and 34 to 83 right
where it is bent by 30 or more) stands at 10 to 32 and -10 to -21 there, the other way. See "Überstreckte Ellbogen" in
docs/Roadmap.md."""
import csv
import glob
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

repo, dump_dir, data, jobs = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
sys.path.insert(0, os.path.join(repo, 'tools', 'mannequin'))
sys.path.insert(0, os.path.join(repo, 'tools', 'protomotions'))
import make_clip as mc  # noqa: E402
from export_bank import find  # noqa: E402
from skip_frames import pieces  # noqa: E402


def one(job):
    style, kind, source, spans = job
    scene = mc.BvhScene(source)
    bvh = scene.bvh
    figure = {}
    with open(os.path.join(dump_dir, 'style_%s.tsv' % style)) as f:
        for line in f:
            c = line.split('\t')
            if int(c[5]) in (8, 11):
                figure.setdefault((c[1], int(c[5])), {})[int(c[2])] = float(c[8])
    out = []
    for letters, start, stop in spans:
        name = '%s_%s%s' % (style, kind, letters)
        for bone, side in ((8, 'Left'), (11, 'Right')):
            e, w = scene.name[side + 'Elbow'], scene.name[side + 'Wrist']
            a = mc.unit(np.array(bvh.offset[e]))
            rest = mc.unit(np.array(bvh.offset[w]))
            d = np.array([mc.qrot(scene.turns[k][e], rest) for k in range(start, min(stop, len(bvh.frames)))])
            cos = d @ a
            sides = d - np.outer(cos, a)
            bend = np.degrees(np.arctan2(np.linalg.norm(sides, axis=1), cos))
            bent = bend >= 30.0
            h = mc.unit(sides[bent].mean(axis=0)) if bent.any() else np.array([0.0, 0.0, 1.0])
            signed = np.degrees(np.arctan2(d @ h, cos))
            off = np.degrees(np.arcsin(np.clip(d @ np.cross(a, h), -1, 1)))
            chans = np.array([fr[bvh.first[e]:bvh.first[e] + 3] for fr in bvh.frames[start:stop]])
            fig_of = figure.get((name, bone), {})
            ks = sorted(k for k in fig_of if 2 * k < len(signed))
            fig = np.array([fig_of[k] for k in ks])
            fil = np.array([signed[2 * k] for k in ks])
            ch = np.array([chans[2 * k] for k in ks])
            out.append(dict(name=name, side=side, frames=len(ks), bent=float(bent.mean()), h=h, fig=fig, fil=fil,
                            off=np.array([off[2 * k] for k in ks]), ch=ch,
                            ch_bent=np.median(chans[bent], axis=0) if bent.any() else None))
    return out


def main():
    styles = sys.argv[5:] or sorted(os.path.basename(p)[6:-4] for p in glob.glob(os.path.join(dump_dir, 'style_*.tsv')))
    cuts = {r['STYLE_NAME'].strip(): r for r in csv.DictReader(open(find(data, 'Frame_Cuts.csv'), encoding='utf-8',
                                                                     errors='replace'))}
    work = []
    for style in styles:
        row = cuts[style]
        for kind in sorted({key[:-6] for key in row if key.endswith('_START')}):
            start, stop = row[kind + '_START'].strip(), row[kind + '_STOP'].strip()
            source = find(data, '%s_%s.bvh' % (style, kind))
            if start.isdigit() and stop.isdigit() and source is not None:
                work.append((style, kind, source, pieces(style, kind, int(start), int(stop))))
    print('%d files of %d styles' % (len(work), len(styles)), flush=True)
    rows = []
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        for out in pool.map(one, work):
            rows += out
    for side in ('Left', 'Right'):
        rs = [r for r in rows if r['side'] == side and r['frames']]
        fig = np.concatenate([r['fig'] for r in rs])
        fil = np.concatenate([r['fil'] for r in rs])
        off = np.concatenate([r['off'] for r in rs])
        diff = fig - fil
        print('\n===== %s elbow, %d motions, %d frames of the banks' % (side, len(rs), len(fig)))
        hs = np.array([r['h'] for r in rs])
        print('hinge side of the file in the frame of the upper arm, over the motions: x %.2f to %.2f, y %.2f to %.2f, '
              'z %.2f to %.2f; motions without a frame bent by 30: %d' % (hs[:, 0].min(), hs[:, 0].max(), hs[:,
                  1].min(), hs[:, 1].max(), hs[:, 2].min(), hs[:, 2].max(), sum(1 for r in rs if r['bent'] == 0.0)))
        for label, t in (('file', fil), ('figure', fig)):
            print('%s: 0.1 %% %.1f, 1 %% %.1f, 5 %% %.1f, median %.1f; below 0 in %.2f %%, -5 %.2f %%, -10 %.2f %%, '
                  '-15 %.2f %%, -20 %.2f %%' % (label, *np.percentile(t, [0.1, 1, 5, 50]),
                      *[100.0 * (t < v).mean() for v in (0, -5, -10, -15, -20)]))
        near = (fig < 20.0) | (fil < 20.0)
        print('figure minus file where either is below 20 (%d frames): median %.2f, 1 %% %.1f, 5 %% %.1f, 95 %% %.1f, '
              '99 %% %.1f, least %.1f, most %.1f' % (near.sum(), np.median(diff[near]), *np.percentile(diff[near], [1,
                  5, 95, 99]), diff[near].min(), diff[near].max()))
        low = fig < -10.0
        print('figure below -10 in %d frames: the file there median %.1f, least %.1f, most %.1f; the file below -5 in '
              '%d, below -8 in %d, below -10 in %d of them; figure minus file there: median %.2f, least %.1f, most '
              '%.1f; the forearm of the file off the plane of its hinge there: median %.1f, 95 %% %.1f, most %.1f' % (
                  low.sum(), np.median(fil[low]), fil[low].min(), fil[low].max(), (fil[low] < -5).sum(),
                  (fil[low] < -8).sum(), (fil[low] < -10).sum(), np.median(diff[low]), diff[low].min(), diff[low].max(),
                  np.median(np.abs(off[low])), np.percentile(np.abs(off[low]), 95), np.abs(off[low]).max()))
        filelow = fil < -10.0
        print('file below -10 in %d frames: the figure there median %.1f, least %.1f, most %.1f; below -5 in %d of them'
              % (filelow.sum(), np.median(fig[filelow]), fig[filelow].min(), fig[filelow].max(),
                  (fig[filelow] < -5).sum()))
        print('motions with the figure below -10, by frames:')
        for r in sorted(rs, key=lambda r: -(r['fig'] < -10.0).sum())[:16]:
            m = r['fig'] < -10.0
            if not m.any():
                break
            print('   %-22s %5d of %5d frames; figure least %.1f, file there median %.1f least %.1f; channels of the '
                  'elbow there, median %s, bent by 30 or more %s (in %.0f %% of the file)' % (r['name'], m.sum(),
                      r['frames'], r['fig'].min(), np.median(r['fil'][m]), r['fil'][m].min(),
                      np.round(np.median(r['ch'][m], axis=0), 0), np.round(r['ch_bent'],
                      0) if r['ch_bent'] is not None else '-', 100.0 * r['bent']))
        per = {}
        for r in rs:
            s = r['name'].split('_')[0]
            per.setdefault(s, []).append(r['fil'])
        line = sorted(((np.percentile(np.concatenate(v), 1), s) for s, v in per.items()))
        print('1 % of the signed bend of the file by style: ' + ', '.join('%s %.0f' % (s, p) for p, s in line))


if __name__ == '__main__':
    main()
