"""export_cmu.py [--jobs=n] [--bank=file] cmu_dir model.xml out_dir: the recordings of stumbling, slipping, falling
and getting up of the CMU motion capture database (mocap.cs.cmu.edu) on the model, E16 in the roadmap, as
export_motion.py writes a motion: one out_dir/<trial>.npz each, read from cmu_dir/<trial>.amc and the ASF file of its subject beside it
(<subject>.asf), see tools/mannequin/asf_amc.py. Every frame has the lowest point of the whole body on the ground
(make_clip.floor), as the figure lies, kneels and falls in them, but where the body of the file is in the air (TOUCH).
Where the capture lost a joint, a bone the figure takes
turns faster than GLITCH between two frames of the file: 104_13 flips the left foot by 170 degrees within 50 ms and
back, 274 rad/s, 90_17 the left wrist at 156 rad/s, 140_03 the left foot at 56 rad/s, 91_59 the right foot at 52; every
other trial stays at 42 or below.
Such a frame and MARGIN around it are left out, and every stretch of at least SHORTEST seconds between them is written
as <trial>_<n>.npz, counted from 0; a trial without one as <trial>.npz. Reads the files only, runs nothing from them;
run with the Python of ProtoMotions and -I, it needs numpy. The bones of the trunk and of neck and head are spread over
the chain as the model lets them bend, see CHAINS, what they and the wrists still have past their limits is shared with
the next bones or turned back, see export_motion.joints_within, and the feet that lie past the limits of their ankles
are turned back to them, see export_motion.feet_within: lying with the toes tucked under and kneeling on the heels. A
hand the capture has half round about its forearm for a stretch is turned back, see export_motion.hands_round: the left
hand of the first stretch of 90_17, until the glitch of its wrist. The hands bend at the wrist forward and back as the
files have it; their tilt to the side, which is not that of a wrist in these files, is left out, see hands in
asf_amc.py. A hand that lies lower than the rest of the body where it touches its ground, propped on it, is turned up at
the wrist until it lies flat, as far as the wrist bends, see export_motion.hands_flat.

With --bank the stretches of getting up are also written as a bank of motions for the library (export_bank.py,
nbCreateMotionBank), each also mirrored left for right (make_clip.mirror), as the figure lies on its left side as often
as on its right: the bank to get up after, E11 in the roadmap.

The data of CMU are free for any use, also in products that are sold, only not to be sold as data themselves; they
stay on the computer of the user, not in the repo. Which trials and why, from what they show, see the README here:
- stumbling while walking (104_13, 91_59) and slipping (90_17), which go over the ground;
- falling from standing when the carpet is pulled away (90_18);
- getting up from lying on the front, the side and the back (140_01 to 140_04, 140_08, 140_09, 77_16 to 77_18).
Left out: 90_16 ("fall on face") is a dive, the root rising from 1.16 to 1.78 m; 85_07 and 85_15 are acrobatics, 22_12 a
scene of two people; 139_16 to 139_18 are 77_16 to 77_18 byte for byte."""
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'mannequin'))
import export_bank as eb  # noqa: E402
import export_motion as em  # noqa: E402
import make_clip as mc  # noqa: E402

# The body of the file touches its ground where its lowest joint, end of a bone, is less than this over the lowest it
# comes in the stretch, in meters of the file: the joints lie within a body, 5 to 10 cm over the ground lying down.
# Lower than the ground of the file, its height 0, the lowest does not count: a bone the capture puts under the ground
# does not show a lower ground. The left thumb of 77_18 lies 9.7 cm under it in one frame, and against that the feet of
# the standing body, 2.8 to 4.6 cm over the ground, counted as in the air for the last 95 keyframes: the figure stood
# 17 mm over its ground in the mean there, 30 mm before its hands bent. The stretches of subject 90 come no lower than
# 16 to 29 cm over the height 0; for them the lowest they come stays the ground. See tools/measure/cmu_touch.py.
TOUCH = 0.12
# Faster than this a bone of the figure does not turn against its parent between two frames, in radians a second: a
# person turns a limb at 20 to 40 at most in these trials
GLITCH = 50.0
MARGIN = 0.1
SHORTEST = 1.0
# The bones of the trunk, belly to chest, and neck and head: spread as the model lets them bend, see export_motion.spread
CHAINS = ((1, 2, 3, 4), (5, 6))
# The trials of getting up, for --bank
GETTING_UP = ('140_', '77_')
TRIALS = ['104_13', '91_59', '90_17', '90_18', '140_01', '140_02', '140_03', '140_04', '140_08', '140_09', '77_16',
          '77_17', '77_18']


def stretches(scene):
    """The stretches of the motion without a glitch, as (start, end) in seconds, and the fastest turn of a bone the
    figure takes, in radians a second"""
    used = sorted({scene.name[m[1]] for m in mc.MAP_CMU} | {scene.name[limb[2]] for limb in mc.LIMBS_CMU})
    rate = 1.0 / scene.frame_time
    count = len(scene.turns)
    bad = np.zeros(count, bool)
    fastest = 0.0
    for k in range(1, count):
        for i in used:
            d = min(1.0, abs(float(np.dot(scene.turns[k][i], scene.turns[k - 1][i]))))
            speed = 2.0 * float(np.arccos(d)) * rate
            fastest = max(fastest, speed)
            if speed > GLITCH:
                bad[k - 1] = bad[k] = True
    reach = int(round(MARGIN * rate))
    near = bad.copy()
    for k in np.flatnonzero(bad):
        near[max(k - reach, 0):k + reach + 1] = True
    out, k = [], 0
    while k < count:
        if near[k]:
            k += 1
            continue
        start = k
        while k < count and not near[k]:
            k += 1
        if (k - 1 - start) * scene.frame_time >= SHORTEST:
            out.append((start * scene.frame_time, (k - 1) * scene.frame_time))
    return out, fastest


def one(job):
    """Writes the clean stretches of one trial and returns lines about them and its motions for the getup bank. A
    trial that is missing gives a line and no motion; until 22 December 2026 it gave the line alone, and main, which
    takes two values from each, stopped the whole export there"""
    cmu_dir, model, out_dir, trial = job
    path = os.path.join(cmu_dir, trial + '.amc')
    if not os.path.exists(path):
        return '%s: missing' % trial, []
    scene = em.scene_of(path)
    parts, fastest = stretches(scene)
    whole = len(parts) == 1 and parts[0][0] == 0.0 and parts[0][1] >= scene.duration - 1e-9
    lines, motions = [], []
    for n, (start, end) in enumerate(parts):
        name = trial if whole else '%s_%d' % (trial, n)
        part = scene if whole else mc.Window(scene, start, end)
        line, frames = write(part, model, out_dir, name, start, end, fastest)
        lines.append(line)
        if trial.startswith(GETTING_UP):
            motions.append((name, frames))
    return ('\n'.join(lines) if lines else '%s: no stretch of %.1f s without a glitch' % (trial, SHORTEST)), motions


def touching(scene):
    """For the keyframes of make_clip.retarget, whether the body of the file touches its ground: its lowest joint, the
    end of a bone, within TOUCH of the lowest it comes, or of the ground of the file, the height 0, where the lowest
    lies under that. The body is that of the file as it is, with the tilt of its hands that the figure does not take,
    see hands in asf_amc.py."""
    whole = scene if hasattr(scene, 'asf') else scene.scene
    start = 0.0 if hasattr(scene, 'asf') else scene.start
    asf = whole.asf

    def lowest(time):
        p, q = whole.world(start + time, as_file=True)
        return min((p[i] + mc.qrot(q[i], asf.direction[i] * asf.length[i]))[1] for i in range(len(asf.names)))

    def flags(frames):
        lows = np.array([lowest(min(f['time'], scene.duration)) for f in frames])
        return lows < max(float(lows.min()), 0.0) + TOUCH
    return flags


def write(scene, model, out_dir, name, start, end, fastest):
    """Writes one stretch and returns a line about it"""
    hands, flat = [], []
    frames, scale, hinges, qpos, past = em.export(scene, model, os.path.join(out_dir, name + '.npz'), on_floor=True,
                                                  support=touching(scene), chains=CHAINS, within=True, hands=hands,
                                                  flat=flat)
    laid = ', %d hands turned up flat, by up to %.0f degrees, %d of them as far as the wrist bends' % (
        len(flat), float(np.degrees(max(t[2] for t in flat))), sum(t[3] < 1.0 for t in flat)) if flat else ''
    bones = em.bones_of()
    lows = [mc.lowest_body(bones, *mc.pose(bones, f['rotations'], f['root_p'], f['root_q'])) for f in frames]
    heights = [f['root_p'][1] for f in frames]
    worst = int(np.argmax(past))
    return ('%s: %.2f to %.2f s of the file (fastest turn in it %.0f rad/s), %d frames, legs x %.3f, the pelvis ' \
        '%.2f to %.2f m high, the lowest point %.0f to %.0f mm about the ground, %d hinges past their range, the ' \
        'most %s by %.0f degrees%s' % (
            name, start, end, fastest, len(frames), scale, min(heights), max(heights), 1000.0 * min(lows),
            1000.0 * max(lows), int(np.sum(past > 0.0)), hinges[worst][0], float(np.degrees(past[worst])),
            ''.join(', %s turned half round' % h for h in hands) + laid)), frames


def main():
    jobs = int(next((a.split('=')[1] for a in sys.argv if a.startswith('--jobs=')), '1'))
    bank = next((a.split('=', 1)[1] for a in sys.argv if a.startswith('--bank=')), None)
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if len(args) != 3:
        sys.exit('export_cmu.py [--jobs=n] [--bank=file] cmu_dir model.xml out_dir')
    os.makedirs(args[2], exist_ok=True)
    work = [(args[0], args[1], args[2], trial) for trial in TRIALS]
    getting_up = []
    with ProcessPoolExecutor(max_workers=max(1, jobs)) as pool:
        for line, motions in pool.map(one, work):
            print(line, flush=True)
            getting_up += motions
    if bank:
        bones = em.bones_of()
        motions = []
        for name, frames in getting_up:
            for label, those in ((name, frames), (name + '_mirror', mc.mirror(frames, bones))):
                motions.append((label, those, eb.stands(those, bones)))
        print(eb.write(bank, motions, bones), flush=True)


if __name__ == '__main__':
    main()
