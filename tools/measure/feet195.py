# feet195.py variant nudges set [set...]: the feet and shins of a steered humanoid in each other on the courses, for
# round 195, see docs/Roadmap.md. legs167.py asks this of single turns; this asks it of every course of steer162.py at a
# walk, the circles among them, at the speeds of the sets (common.sh), from its 4 moments of the cycle, at the nudges
# given (NUDGE in lab101.c, "0,1,2,3"). The shapes are those of legs167.py. Per run: the updates of the course, in how
# many of them the feet, a foot and a shin, and the shins overlap by more than 20 mm (ff, fs, ss) and the deepest
# overlap of the feet (deep, mm), the hardest jump of a shin (shin, mm), and how far across the heading the ankles are
# apart at the most and in the mean (wide, mid, m). Writes out/res/<variant>/feet195.json and prints the shares per kind
# of course. Needs lab101 of the variant.
import csv, json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from where129 import speeds, lab_env, shifted, W
import steer162 as S
import legs167 as L

PAIRS = (('ff', 'foot', 'foot'), ('fs', 'foot', 'shin'), ('ss', 'shin', 'shin'))


def one(job):
    variant, name, label, course, i, nudge = job
    s = speeds(name); v = float(s['WALK']); other = float(s['RUN'])
    a = 4.0 + i * float(s['CW']) / S.MOMENTS
    keys, last = ['0:0:0', '1:0:%.4f' % v], (0.0, v)
    for k in range(int(round(S.LAST / S.DT))):
        now = S.steered(course, v, other, k * S.DT)
        if now != last:
            keys.append('%.4f:%.5f:%.5f' % (a + k * S.DT, now[0], now[1])); last = now
    path = os.path.join(W, 'tmp', 'feet195_%s_%s_%s_%d_%s.csv' % (variant, name, label, i, nudge))
    subprocess.run([os.path.join(W, 'res', variant, 'lab101'), ','.join(keys), path, '%.4f' % (a + S.LAST + 1.5)], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=dict(lab_env(True), NUDGE=nudge))
    rows = list(csv.DictReader(open(path))); os.remove(path)
    d = {k: np.array([float(r[k]) for r in rows]) for k in rows[0]}
    a += shifted(d); t = d['t']; win = (t >= a - 0.1) & (t < a + S.LAST + 1.0)
    out = dict(set=name, course=label, moment=i, nudge=nudge, updates=int(win.sum()))
    for key, x, y in PAIRS:
        deep = np.full(len(t), -1e9)
        for left, right in ((x, y), (y, x)) if x != y else ((x, y),):
            l, r = L.PARTS[left], L.PARTS[right]
            gap = L.apart(*L.ends(d, l[0], l[2], l[3]), *L.ends(d, r[1], r[2], r[3])) - l[4] - r[4]
            deep = np.maximum(deep, -1000.0 * gap)
        out[key] = int((deep[win] > 20.0).sum())
        if key == 'ff': out['deep'] = float(deep[win].max())

    def jump(b):
        p = np.stack([d['b%d%s' % (b, c)] for c in 'xyz'], 1); o = np.zeros(len(t))
        o[2:] = 1000.0 * np.linalg.norm(p[2:] - 2.0 * p[1:-1] + p[:-2], axis=1); return float(o[win].max())
    out['shin'] = max(jump(14), jump(17))
    sn, cs = np.sin(d['heading']), np.cos(d['heading'])
    across = np.abs((d['b18x'] - d['b15x']) * cs - (d['b18z'] - d['b15z']) * sn)[win]
    out['wide'] = float(across.max()); out['mid'] = float(across.mean())
    return out


def main():
    variant, nudges, sets = sys.argv[1], sys.argv[2].split(','), sys.argv[3:]
    jobs = [(variant, name, label, course, i, n) for name in sets for label, course in S.COURSES for i in range(S.MOMENTS)
            for n in nudges]
    with ThreadPoolExecutor(max_workers=4) as pool:
        res = list(pool.map(one, jobs))
    json.dump(res, open(os.path.join(W, 'res', variant, 'feet195.json'), 'w'))
    kinds = (('circles', 'circle'), ('zigzags', 'zigzag'), ('shuttles', 'shuttle'), ('others', ''))
    print('%d runs. Share of the updates with more than 20 mm of overlap: feet, foot and shin, shins; deepest of the feet; runs '
          'with a shin over 37 mm; ankles apart across the heading in the mean' % len(res))
    left = list(res)
    for name, head in kinds:
        q = [r for r in left if r['course'].startswith(head)]; left = [r for r in left if r not in q]
        up = sum(r['updates'] for r in q)
        print('%-8s %4d runs | %5.2f %% %5.2f %% %5.2f %% | %3.0f mm | %3d | %.3f m' % (
            name, len(q), 100.0 * sum(r['ff'] for r in q) / up, 100.0 * sum(r['fs'] for r in q) / up,
            100.0 * sum(r['ss'] for r in q) / up, max(r['deep'] for r in q), sum(r['shin'] > 37.0 for r in q),
            float(np.mean([r['mid'] for r in q]))))


main()
