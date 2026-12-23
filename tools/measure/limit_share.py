"""limit_share.py repo dir100 cache out_dir flags jobs Style...: the banks of export_bank.py with what a joint lies past
its limits handed to the joints next to it, to measure that before it is built. flags, any of:

  W  the left wrists of Akimbo_SW and LimpLeft_BR held where they drift, see DRIFT and bvh_drift.py
  P  where a thigh stretches back past the limit of the hip the pelvis tilts forward about the line through both hips
     until it does not; both legs stay where they are in the world, and the belly bends back by the tilt
  T  belly, ribs, lower chest and chest, and neck and head: a bone past its limits keeps of its twist and of its swing
     what it may and hands the rest to the next bone, up and down again; chest and head stay turned as they were
  H  hands turned back into the limits of their wrists
  U  upper arms turned back into the limits of their shoulders

With any other word the banks come out as export_bank.py wrote them until 23 December 2026, byte for byte: since then
it takes these steps itself, see export_motion.joints_within, so run this in a checkout of 0f1a028. The frames of
make_clip.retarget are kept in cache, so another run is quick. Needs numpy; python -I.

22 December 2026, WPTH on the 36 styles: a joint more than 5 degrees past in 0.57 instead of 2.02 % of the frames. See
"Übrige Gelenke über den Grenzen" in docs/Roadmap.md, limit_where.py and limit_move.py."""
import csv
import ctypes
import json
import os
import pickle
import sys
import time
from concurrent.futures import ProcessPoolExecutor

import numpy as np

REPO, SRC, CACHE, OUT, FLAGS, JOBS = sys.argv[1:7]
STYLES = sys.argv[7:]
for folder in ('mannequin', 'protomotions'):
    sys.path.insert(0, os.path.join(REPO, 'tools', folder))
import export_bank as eb  # noqa: E402
import export_motion as em  # noqa: E402
import make_clip as mc  # noqa: E402
from skip_frames import pieces  # noqa: E402

FLAGS = set(FLAGS) if set(FLAGS) <= set('WPTHU') else set()
# file: the joint that drifts and the frames of the file it does so in; it is held in between, blended in and out over
# BLEND frames
DRIFT = {'Akimbo_SW': ('LeftWrist', 1800, 5080), 'LimpLeft_BR': ('LeftWrist', 1620, 3640)}
BLEND = 60
IDENTITY = np.array([0.0, 0.0, 0.0, 1.0])
UP = np.array([0.0, 1.0, 0.0])
TRUNK, NECK, ARMS, HANDS, THIGHS = (1, 2, 3, 4), (5, 6), (7, 10), (9, 12), (13, 16)
FLOATS = ctypes.POINTER(ctypes.c_float)


def mul(a, b):
    a, b = np.broadcast_arrays(a, b)
    ax, ay, az, aw = np.moveaxis(a, -1, 0)
    bx, by, bz, bw = np.moveaxis(b, -1, 0)
    return np.stack([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz], axis=-1)


def conj(q):
    return q * np.array([-1.0, -1.0, -1.0, 1.0])


def norm(q):
    return q / np.linalg.norm(q, axis=-1, keepdims=True)


def power(q, share):
    q = np.where(q[..., 3:4] < 0.0, -q, q)
    n = np.linalg.norm(q[..., :3], axis=-1)
    half = np.arctan2(n, q[..., 3]) * share
    return np.concatenate([q[..., :3] * (np.sin(half) / np.maximum(n, 1e-12))[..., None], np.cos(half)[..., None]], -1)


def turn(q, v):
    v = np.append(v, 0.0)
    return mul(mul(q, v), conj(q))[..., :3]


def about_x(angle):
    zero = 0.0 * angle
    return np.stack([np.sin(0.5 * angle), zero, zero, np.cos(0.5 * angle)], axis=1)


def past(poses):
    """How far every joint lies past its limits as the library measures it, swing and twist, in radians, [n, 19, 2]"""
    data = np.ascontiguousarray(poses.astype(np.float32))
    out = np.zeros((len(data), 19, 2), dtype=np.float32)
    em.sim_library().nbsim_joints_past(data.ctypes.data_as(FLOATS), len(data), out.ctypes.data_as(FLOATS))
    return out


def past_alone(q, bone):
    poses = np.tile(IDENTITY, (len(q), 19, 1))
    poses[:, bone] = q
    return past(poses)[:, bone]


def largest(within, count):
    """The largest share of each, 0 to 1, for which within holds"""
    low, high = np.zeros(count), np.ones(count)
    for _ in range(22):
        middle = 0.5 * (low + high)
        ok = within(middle)
        low, high = np.where(ok, middle, low), np.where(ok, high, middle)
    return low


def clamp(q, bone, twist_first=False):
    """q within the limits of its joint: of its twist about the bone and of its swing as much as each may. A hand twists
    before it swings, nbBoneDef::swingAfterTwist"""
    q = norm(np.where(q[:, 3:4] < 0.0, -q, q))
    far = past_alone(q, bone)
    k = np.flatnonzero(far.max(axis=1) > 0.0)
    if len(k) == 0:
        return q
    zero = np.zeros(len(k))
    twist = norm(np.stack([zero, q[k, 1], zero, q[k, 3]], axis=1))
    swing = mul(conj(twist), q[k]) if twist_first else mul(q[k], conj(twist))

    def join(a, b):
        a, b = power(twist, a), power(swing, b)
        return norm(mul(a, b) if twist_first else mul(b, a))
    share = np.where(far[k, 1] > 0.0, largest(lambda s: past_alone(join(s, zero), bone)[:, 1] <= 0.0, len(k)), 1.0)
    bend = np.where(far[k, 0] > 0.0, largest(lambda s: past_alone(join(share, s), bone)[:, 0] <= 0.0, len(k)), 1.0)
    out = q.copy()
    out[k] = join(share, bend)
    return out


def chain(rotations, bones):
    """See T above; the bones of a chain are at rest without a turn against each other"""
    k = np.flatnonzero((past(rotations)[:, list(bones)].max(axis=2) > 0.0).any(axis=1))
    if len(k) == 0:
        return
    r = rotations[k]
    for _ in range(4):
        for i, after in zip(bones[:-1], bones[1:]):
            kept = clamp(r[:, i], i)
            r[:, after] = norm(mul(mul(conj(kept), r[:, i]), r[:, after]))
            r[:, i] = kept
        for i, before in zip(bones[:0:-1], bones[-2::-1]):
            kept = clamp(r[:, i], i)
            r[:, before] = norm(mul(r[:, before], mul(r[:, i], conj(kept))))
            r[:, i] = kept
    rotations[k] = r


def pelvis(rotations, places, roots, bones):
    """See P above"""
    rest = {i: np.array(bones[i]['q'], dtype=float) for i in THIGHS}
    behind = np.stack([turn(mul(rest[i], rotations[:, i]), UP)[:, 2] < 0.0 for i in THIGHS], axis=1)
    want = (past(rotations)[:, list(THIGHS), 0] > 0.0) & behind
    k = np.flatnonzero(want.any(axis=1))
    if len(k) == 0:
        return
    want = want[k]

    def tilted(angle):
        back = about_x(-angle)
        r = rotations[k].copy()
        for i in THIGHS:
            r[:, i] = norm(mul(mul(conj(rest[i]), back), mul(rest[i], r[:, i])))
        r[:, 1] = norm(mul(back, r[:, 1]))
        return r
    most = np.radians(40.0)
    angle = most * (1.0 - largest(
        lambda s: ((past(tilted(most * (1.0 - s)))[:, list(THIGHS), 0] <= 0.0) | ~want).all(axis=1), len(k)))
    rotations[k] = tilted(angle)
    now = norm(mul(roots[k], about_x(angle)))
    hips = np.array([0.0, bones[THIGHS[0]]['p'][1], 0.0])
    places[k] += turn(roots[k], hips) - turn(now, hips)
    roots[k] = now


def hold(scene, name, first, last):
    """See W above: the joint as its mean outside of the drift, within the cut first to last"""
    joint, start, stop = DRIFT[name]
    i = scene.name[joint]
    q = np.array([turns[i] for turns in scene.turns])
    at = np.arange(len(q))
    good = q[(at >= first) & (at <= last) & ((at < start) | (at > stop))]
    held = np.linalg.eigh(good.T @ good)[1][:, -1]
    share = np.clip(np.minimum((at - start) / BLEND, (stop - at) / BLEND), 0.0, 1.0)
    for k in np.flatnonzero(share > 0.0):
        scene.turns[k][i] = mc.unit(mc.slerp(q[k], held if q[k] @ held >= 0.0 else -held, share[k]))


def recorded(style, kind, source, first, last, cut, bones):
    name = os.path.basename(source)[:-4]
    held = 'W' in FLAGS and name in DRIFT
    path = os.path.join(CACHE, '%s_%s%s.pkl' % (style, kind, '.W' if held else ''))
    if os.path.exists(path):
        return pickle.load(open(path, 'rb'))
    scene = mc.BvhScene(source)
    if held:
        hold(scene, name, *cut)
    frames = mc.retarget(mc.Window(scene, first / eb.SOURCE_FPS, last / eb.SOURCE_FPS), bones)[0]
    with open(path + '.part', 'wb') as file:
        pickle.dump(frames, file)
    os.replace(path + '.part', path)
    return frames


def one(job):
    style, kind = job[:2]
    bones = json.load(open(os.path.join(REPO, 'tools', 'mannequin', 'bones.json')))['bones']
    frames = recorded(*job, bones)
    if FLAGS - {'W'}:
        rotations = np.array([[list(r) for r in f['rotations']] for f in frames])
        rotations[:, 0] = IDENTITY
        places = np.array([f['root_p'] for f in frames], dtype=float)
        roots = np.array([f['root_q'] for f in frames], dtype=float)
        was = rotations.copy()
        if 'P' in FLAGS:
            pelvis(rotations, places, roots, bones)
        if 'T' in FLAGS:
            chain(rotations, TRUNK)
            chain(rotations, NECK)
        for i in HANDS if 'H' in FLAGS else ():
            rotations[:, i] = clamp(rotations[:, i], i, True)
        for i in ARMS if 'U' in FLAGS else ():
            rotations[:, i] = clamp(rotations[:, i], i)
        for k, f in enumerate(frames):
            for i in range(1, 19):
                if not np.array_equal(rotations[k, i], was[k, i]):
                    f['rotations'][i] = rotations[k, i]
            f['root_p'], f['root_q'] = places[k], roots[k]
    em.legs_untwist(frames)
    em.legs_out(frames, em.stands(frames, bones))
    em.elbows_within(frames)
    em.arms_out(frames)
    return style, ('%s_%s' % (style, kind), frames, em.stands(frames, bones))


def main():
    start = time.time()
    os.makedirs(CACHE, exist_ok=True)
    os.makedirs(OUT, exist_ok=True)
    jobs, banks = [], {}
    for row in csv.DictReader(open(eb.find(SRC, 'Frame_Cuts.csv'), encoding='utf-8', errors='replace')):
        style = row['STYLE_NAME'].strip()
        for kind in sorted({key[:-6] for key in row if key.endswith('_START')}) if style in STYLES else ():
            first, last = row[kind + '_START'].strip(), row[kind + '_STOP'].strip()
            source = eb.find(SRC, '%s_%s.bvh' % (style, kind))
            if first.isdigit() and last.isdigit() and source is not None:
                cut = (int(first), int(last))
                jobs += [(style, kind + letters, source, a, b, cut) for letters, a, b in pieces(style, kind, *cut)]
    with ProcessPoolExecutor(max_workers=int(JOBS)) as pool:
        for style, motion in pool.map(one, jobs):
            banks.setdefault(style, []).append(motion)
    bones = json.load(open(os.path.join(REPO, 'tools', 'mannequin', 'bones.json')))['bones']
    for style, motions in banks.items():
        print(eb.write(os.path.join(OUT, style + '.nbbank'), motions, bones))
    print('%.0f s' % (time.time() - start))


if __name__ == '__main__':
    main()
