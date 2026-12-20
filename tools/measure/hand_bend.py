"""hand_bend.py cmu_dir model.xml out_root [way...]: the hands of the recordings of CMU, how the files bend them and
what ways of taking them do to the figure, for "Handgelenk von CMU beugt sich" in docs/Roadmap.md. Run with the Python
of ProtoMotions and -I from anywhere; reads the files only, writes into out_root.

First the files themselves, per trial of export_cmu.py and hand (lhand, rhand): the range of the bend forward and back
(rx) and of the tilt to the side (rz) in degrees, the fastest the bend goes in rad/s, the frames in which it goes
faster than GLITCH, counted from 1, and which of them are a single frame away and back; then the share of the frames
of a hand with the tilt past the 45 degrees the skeleton gives it.

Then the trials converted in each way into out_root/<way>, with the bank to get up as out_root/<way>_getup.nbbank:
  now       as export_cmu.py converts them
  straight  the hand of the figure from lwrist and rwrist, which only turn with the forearm, as until 20 December 2026;
            wrote the motions and the bank of f1af553 byte for byte at 81646d7; since the ground of the file in
            export_cmu.touching, 77_18 and 140_03_0 lie otherwise
  tilted    the hand from lhand and rhand with the tilt to the side as the files have it
  plane     as now, but the plane of the elbow taken from the bent hand, see hands of make_clip.limb_aheads
The stretches are those of now in every way. Per way, over the frames in which the body is low (pelvis under 0.6 m in
the first way) and touches its ground: the share in which a hand is the lowest bone, how far the hands lift the body
there, the lowest other bone over the lowest hand, how far the pelvis lies over that of the first way, and the fastest
turn of a hand against its forearm between two frames; and against the first way the most each bone turns otherwise.
Count the frames past the limits with nebenan_limit_check on a bank of out_root/<way>/*.npz.

20 December 2026, ways straight now tilted plane: a hand is the lowest bone in 37, 24, 14 and 24 % of the 1297 low
frames and the hands lift the body by 25, 10, 4 and 10 mm in the mean of them, by more than 50 mm in 19, 8, 2 and 8 %,
at most by 194, 125, 87 and 125 mm; a hand lies more than 5 degrees past its limits in 0.00 and 0.04 % of the frames,
left and right, straight and now, and in 25.74 and 41.02 % tilted, where it turns by up to 180 degrees in a frame; with
the plane from the bent hand an upper arm turns by up to 28.8 degrees otherwise than straight, without by up to 21.4,
in 140_04, where nbHumanoidArmsOut turns it out of the body otherwise."""
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'protomotions'))
sys.path.insert(0, os.path.join(HERE, '..', 'mannequin'))
import asf_amc  # noqa: E402
import export_bank as eb  # noqa: E402
import export_cmu as ec  # noqa: E402
import export_motion as em  # noqa: E402
import make_clip as mc  # noqa: E402

HANDS = (9, 12)
WAYS = ('now', 'straight', 'tilted', 'plane')
if len(sys.argv) < 4:
    sys.exit('hand_bend.py cmu_dir model.xml out_root [way...], ways: %s' % ' '.join(WAYS))
cmu_dir, model, out_root = sys.argv[1:4]
ways = sys.argv[4:] or list(WAYS)
if any(w not in WAYS for w in ways):
    sys.exit('ways: %s' % ' '.join(WAYS))

# the files
past = total = 0
for trial in ec.TRIALS:
    values = {'lhand': [], 'rhand': []}
    for line in open(os.path.join(cmu_dir, trial + '.amc')):
        t = line.split()
        if t and t[0] in values:
            values[t[0]].append([float(x) for x in t[1:]])
    out = []
    for b in ('lhand', 'rhand'):
        v = np.array(values[b])
        tilt = (v[:, 1] + 180.0) % 360.0 - 180.0
        past += int(np.sum(np.abs(tilt) > 45.0))
        total += len(tilt)
        step = np.radians(np.diff(v[:, 0])) * 120.0
        over = np.flatnonzero(np.abs(step) > ec.GLITCH)
        single = [k for k in over
                  if k + 1 < len(step) and abs(step[k + 1]) > ec.GLITCH and step[k] * step[k + 1] < 0.0]
        spikes = ''
        if len(over):
            spikes = ', over %g at %s, single frames %s' % (
                ec.GLITCH, ' '.join(str(k + 2) for k in over), ' '.join(str(k + 2) for k in single) or 'none')
        out.append('%s bend %4.0f to %3.0f, tilt %4.0f to %3.0f, fastest bend %3.0f rad/s%s' % (
            b, v[:, 0].min(), v[:, 0].max(), tilt.min(), tilt.max(), np.abs(step).max(), spikes))
    print('%-7s %s; %s' % (trial, out[0], out[1]))
print('tilt to the side past 45 degrees in %d of %d frames of a hand (%.0f %%)' % (past, total, 100.0 * past / total))

now = list(mc.MAP_CMU)
straight = [(m[0], {'lhand': 'lwrist', 'rhand': 'rwrist'}.get(m[1], m[1]), m[2], m[3]) if m[0].startswith('hand ')
            else m for m in now]
assert sum(a != b for a, b in zip(now, straight)) == 2, 'MAP_CMU does not take its hands from lhand and rhand'
found, taken, aheads = ec.stretches, asf_amc.AmcScene.hands, mc.limb_aheads
orig_floor, orig_write = mc.floor, ec.write
state = {}


def stretches(scene):
    # as now: with the hands as now they are those of the bones without the hands, which a tilted hand would cut
    keep, mc.MAP_CMU = mc.MAP_CMU, straight
    try:
        return found(scene)
    finally:
        mc.MAP_CMU = keep


def limb_aheads(poses, joint, name, limb, keep=False, by_hand=False, by_foot=0.0, hands=None):
    return aheads(poses, joint, name, limb, keep, by_hand, by_foot, None if state['way'] == 'plane' else hands)


def lows_of(bones, p, q):
    out = []
    for i, b in enumerate(bones):
        low = 1.0e9
        if b['shape'] == 0:
            for end in (b['start'], b['end']):
                low = min(low, (p[i] + mc.qrot(q[i], np.array(end, float)))[1] - b['radius'])
        else:
            center, half = np.array(b['center'], float), np.array(b['half'], float)
            for sx in (-1.0, 1.0):
                for sy in (-1.0, 1.0):
                    for sz in (-1.0, 1.0):
                        low = min(low, (p[i] + mc.qrot(q[i], center + half * np.array([sx, sy, sz])))[1])
        out.append(low)
    return out


def floor(frames, bones, span=0.2, support=None):
    state['per'] = np.array([lows_of(bones, *mc.pose(bones, f['rotations'], f['root_p'], f['root_q'])) for f in frames])
    state['support'] = None if support is None else np.array(support)
    return orig_floor(frames, bones, span, support)


def write(scene, model, out_dir, name, start, end, fastest):
    line, frames = orig_write(scene, model, out_dir, name, start, end, fastest)
    turn = 0.0
    for a, b in zip(frames[:-1], frames[1:]):
        for i in HANDS:
            d = min(1.0, abs(float(np.dot(a['rotations'][i], b['rotations'][i]))))
            turn = max(turn, float(np.degrees(2.0 * np.arccos(d))))
    state['runs'][name] = {'per': state['per'], 'support': state['support'], 'turn': turn,
                           'pelvis': np.array([f['root_p'][1] for f in frames]),
                           'rotations': np.array([[np.array(r, float) for r in f['rotations']] for f in frames])}
    return line, frames


ec.stretches, mc.floor, ec.write, mc.limb_aheads = stretches, floor, write, limb_aheads
others = [i for i in range(19) if i not in HANDS]
bones = em.bones_of()
names = [b['name'] for b in bones]
runs = {}
for way in ways:
    mc.MAP_CMU = straight if way == 'straight' else now
    asf_amc.AmcScene.hands = () if way == 'tilted' else taken
    state['way'], state['runs'] = way, {}
    out_dir = os.path.join(out_root, way)
    os.makedirs(out_dir, exist_ok=True)
    getting_up = []
    with open(os.path.join(out_root, way + '.log'), 'w') as log:
        for trial in ec.TRIALS:
            line, motions = ec.one((cmu_dir, model, out_dir, trial))
            log.write(line + '\n')
            getting_up += motions
        motions = []
        for name, frames in getting_up:
            for label, those in ((name, frames), (name + '_mirror', mc.mirror(frames, bones))):
                motions.append((label, those, eb.stands(those, bones)))
        log.write(eb.write(os.path.join(out_root, way + '_getup.nbbank'), motions, bones) + '\n')
    runs[way] = state['runs']
base = runs[ways[0]]
for way, r in runs.items():
    print('== %s' % way)
    print('stretch     low  hand lowest  hands lift mean  most   pelvis over %s mean  most  least   fastest hand turn'
          % ways[0])
    tot_low = tot_hand = 0
    lifts, overs, apart = [], [], {}
    for name, a in r.items():
        low = (base[name]['pelvis'] < 0.6) & (base[name]['support'] if base[name]['support'] is not None else True)
        hand_low = np.isin(a['per'].argmin(axis=1), HANDS)
        lift = np.maximum(a['per'][:, others].min(axis=1) - a['per'].min(axis=1), 0.0)
        over = a['pelvis'] - base[name]['pelvis']
        n = int(low.sum())
        tot_low += n
        tot_hand += int((hand_low & low).sum())
        lifts += list(lift[low])
        overs += list(over[low])
        dot = np.abs(np.einsum('fbi,fbi->fb', a['rotations'], base[name]['rotations'])).clip(0.0, 1.0)
        angle = np.degrees(2.0 * np.arccos(dot)).max(axis=0)
        for i in range(1, len(names)):
            if not np.array_equal(a['rotations'][:, i], base[name]['rotations'][:, i]):
                if angle[i] >= apart.get(names[i], (-1.0, ''))[0]:
                    apart[names[i]] = (float(angle[i]), name)
        print('%-9s %5d   %5.0f %%      %5.0f mm     %5.0f mm     %+6.0f mm  %+6.0f  %+6.0f mm   %5.1f deg' % (
            name, n, 100.0 * float((hand_low & low).sum()) / max(n, 1),
            1000.0 * float(lift[low & hand_low].mean()) if np.any(low & hand_low) else 0.0,
            1000.0 * float(lift[low].max()) if n else 0.0, 1000.0 * float(over[low].mean()) if n else 0.0,
            1000.0 * float(over[low].max()) if n else 0.0, 1000.0 * float(over[low].min()) if n else 0.0, a['turn']))
    lifts, overs = np.array(lifts), np.array(overs)
    print('all: %d frames low, a hand the lowest bone in %.0f %%; the hands lift the body %.0f mm in the mean of all '
          'low frames, over 20 mm in %.0f %%, over 50 mm in %.0f %%, at most %.0f mm; ' % (
              tot_low, 100.0 * tot_hand / max(tot_low, 1), 1000.0 * lifts.mean(), 100.0 * np.mean(lifts > 0.02),
              100.0 * np.mean(lifts > 0.05), 1000.0 * lifts.max())
          + 'pelvis against %s %+.0f mm in the mean' % (ways[0], 1000.0 * overs.mean()))
    print('bones that turn otherwise than %s, the most in degrees: %s' % (
        ways[0], ', '.join('%s %.1f (%s)' % (k, v[0], v[1]) for k, v in sorted(apart.items())) or 'none'))
