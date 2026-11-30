# knee200.py variant nudges set [set...]: how far the knees of a steered humanoid are bent walking steadily, for round
# 200, see docs/Roadmap.md. At the walking speed of each set (common.sh), at the nudges given (NUDGE in lab101.c,
# "0,1,2,3"), over the stances from 5 s to 11 s after it starts to walk, per stance of either leg: the knee, the angle
# between thigh and shin in degrees, 0 stretched, as the foot lands (land), at its most in the first third of the stance
# (load), at its least in the middle third (mid), as the foot lifts (lift) and at its most in the swing after it
# (swing); how far the leg is stretched at its most in the stance, hip joint to ankle against the length of the thigh
# and shin (reach); and how far the pelvis goes up and down in the window (bob, mm). People land with the knee about 5
# degrees bent, give to about 15 to 20 as the leg takes the weight, stretch to about 5 in the middle of the stance, lift
# at about 40 and bend about 60 to 65 in the swing (Winter; Perry). How far they give grows with their speed, by about
# 10 degrees from 0.75 to 1.5 m/s, from about 12 (Lerner and others 2014), see the sets k075 to k175 of common.sh.
# Writes out/res/<variant>/knee200.json, a row per set and nudge with the means over the stances, and prints the means
# per set. Needs lab101 of the variant.
import csv, json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from where129 import speeds, lab_env, W
from legs167 import rotate

FROM, TO = 5.0, 11.0
LEGS = (('L', 13, 14, 15), ('R', 16, 17, 18))


def axis(d, bone):
    q = np.stack([d['b%dq%s' % (bone, a)] for a in 'xyzw'], 1)
    return rotate(q, np.tile(np.array([0.0, 1.0, 0.0]), (len(q), 1)))


def place(d, bone):
    return np.stack([d['b%d%s' % (bone, a)] for a in 'xyz'], 1)


def one(job):
    variant, name, nudge = job
    v = float(speeds(name)['WALK'])
    path = os.path.join(W, 'tmp', 'knee200_%s_%s_%s.csv' % (variant, name, nudge))
    subprocess.run([os.path.join(W, 'res', variant, 'lab101'), '0:0:0,1:0:%.4f' % v, path, '%.1f' % (TO + 1.0)], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=dict(lab_env(False), NUDGE=nudge))
    rows = list(csv.DictReader(open(path)))
    os.remove(path)
    d = {k: np.array([float(r[k]) for r in rows]) for k in rows[0]}
    t = d['t']
    win = (t >= FROM) & (t < TO)
    out = dict(set=name, nudge=nudge, speed=v, bob=1000.0 * float(d['b0y'][win].max() - d['b0y'][win].min()))
    got = {k: [] for k in ('land', 'load', 'mid', 'lift', 'swing', 'reach')}
    for leg, thigh, shin, foot in LEGS:
        cos = np.clip(np.sum(axis(d, thigh) * axis(d, shin), 1), -1.0, 1.0)
        knee = np.degrees(np.arccos(cos))
        hip, kneeAt, ankle = place(d, thigh), place(d, shin), place(d, foot)
        whole = np.linalg.norm(kneeAt - hip, axis=1) + np.linalg.norm(ankle - kneeAt, axis=1)
        reach = np.linalg.norm(ankle - hip, axis=1) / whole
        sw = d['swing' + leg] > 0.5
        lands = [k for k in range(1, len(t)) if sw[k - 1] and not sw[k] and FROM <= t[k] < TO]
        for a in lands:
            e = a
            while e < len(t) and not sw[e]:
                e += 1
            f = e
            while f < len(t) and sw[f]:
                f += 1
            if f >= len(t) or e - a < 6:
                continue
            third = (e - a) // 3
            got['land'].append(knee[a])
            got['load'].append(knee[a:a + third + 1].max())
            got['mid'].append(knee[a + third:e - third].min())
            got['lift'].append(knee[e - 1])
            got['swing'].append(knee[e:f].max())
            got['reach'].append(reach[a:e].max())
    for k, q in got.items():
        out[k] = float(np.mean(q))
    out['stances'] = len(got['land'])
    return out


def main():
    variant, nudges, sets = sys.argv[1], sys.argv[2].split(','), sys.argv[3:]
    os.makedirs(os.path.join(W, 'tmp'), exist_ok=True)
    with ThreadPoolExecutor(4) as pool:
        rows = list(pool.map(one, [(variant, name, n) for name in sets for n in nudges]))
    json.dump(rows, open(os.path.join(W, 'res', variant, 'knee200.json'), 'w'))
    print('%s walking steadily, knee in degrees: as the foot lands, most in the first third of the stance, least in the '
          'middle third, as it lifts, most in the swing; reach of the leg; pelvis up and down in mm' % variant)
    for name in sets:
        q = [r for r in rows if r['set'] == name]
        m = lambda k: float(np.mean([r[k] for r in q]))
        print('%-5s %.2f m/s  land %5.1f  load %5.1f  mid %5.1f  lift %5.1f  swing %5.1f  reach %.4f  bob %5.1f  (%d stances)' % (
            name, q[0]['speed'], m('land'), m('load'), m('mid'), m('lift'), m('swing'), m('reach'), m('bob'),
            sum(r['stances'] for r in q)))
    m = lambda k: float(np.mean([r[k] for r in rows]))
    print('all              land %5.1f  load %5.1f  mid %5.1f  lift %5.1f  swing %5.1f  reach %.4f  bob %5.1f' % (
        m('land'), m('load'), m('mid'), m('lift'), m('swing'), m('reach'), m('bob')))


if __name__ == '__main__':
    main()
