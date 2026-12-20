"""cmu_touch.py cmu_dir [stretch...]: where the body of a recording of CMU touches its ground, as export_cmu.touching
says it for the keyframes of the conversion, and whether the body falls there: for "Stehende Figur von 77_18 schwebt"
in docs/Roadmap.md. Run with the Python of ProtoMotions and -I from anywhere; reads the files only.

Per stretch of the trials of export_cmu.py: the frames without touch now and by the rule until 81646d7, which took the
lowest end of a bone in the stretch for the ground even where it lies under the ground of the file; the lowest that
end comes; and how the root of the file moves upward in the frames without touch, in m/s2, by a parabola through the
frames of the file within SPAN seconds. A body in the air falls with -9.81 m/s2; its root not exactly, where the body
turns about its center of mass. With --frames every frame without touch by either rule and two beside it.

20 December 2026: by the old rule 125 keyframes are without touch, by the new 19. The 95 of 77_18 (frames 119 to 213,
the person comes up and stands) move upward with -0.3 m/s2 in the median and the 11 of 140_03_0 (lying) with +0.5:
they touch. The 3 of 104_13_0 fall with -10.6 to -12.6, the 10 of 90_18 with -6.8 to -12.2, the 6 of the slip of
90_17_0 with -4.5 to -10.2: they are in the air and stay so."""
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'protomotions'))
sys.path.insert(0, os.path.join(HERE, '..', 'mannequin'))
import export_cmu as ec  # noqa: E402
import export_motion as em  # noqa: E402
import make_clip as mc  # noqa: E402

SPAN = 0.05
args = [a for a in sys.argv[1:] if not a.startswith('--')]
if not args:
    sys.exit('cmu_touch.py [--frames] cmu_dir [stretch...]')
cmu_dir, only, each = args[0], args[1:], '--frames' in sys.argv[1:]


def ends(whole, time):
    """The height of the end of every bone of the file as it is, and that of its root"""
    p, q = whole.world(time, as_file=True)
    asf = whole.asf
    return [(p[i] + mc.qrot(q[i], asf.direction[i] * asf.length[i]))[1] for i in range(len(asf.names))], p[0][1]


def upward(whole, time):
    """The acceleration upward of the root at a time, by a parabola through the frames of the file within SPAN"""
    step = whole.frame_time
    n = int(round(SPAN / step))
    ts = [t for t in (time + j * step for j in range(-n, n + 1)) if 0.0 <= t <= whole.duration]
    if len(ts) < 5:
        return float('nan')
    return 2.0 * float(np.polyfit(np.array(ts) - time, [whole.world(t)[0][0][1] for t in ts], 2)[0])


total = [0, 0]
for trial in ec.TRIALS:
    scene = em.scene_of(os.path.join(cmu_dir, trial + '.amc'))
    parts, _ = ec.stretches(scene)
    whole = len(parts) == 1 and parts[0][0] == 0.0 and parts[0][1] >= scene.duration - 1e-9
    for n, (start, end) in enumerate(parts):
        name = trial if whole else '%s_%d' % (trial, n)
        if only and name not in only:
            continue
        part = scene if whole else mc.Window(scene, start, end)
        frames = [{'time': min(k / mc.FPS, part.duration)} for k in range(int(round(part.duration * mc.FPS)) + 1)]
        now = np.array(ec.touching(part)(frames))
        rows, roots = zip(*[ends(scene, (0.0 if whole else start) + f['time']) for f in frames])
        rows = np.array(rows)
        lows = rows.min(axis=1)
        old = lows < lows.min() + ec.TOUCH
        acc = np.array([upward(scene, (0.0 if whole else start) + f['time']) for f in frames])
        total[0] += int((~old).sum())
        total[1] += int((~now).sum())

        def falls(flags):
            a = acc[~flags & np.isfinite(acc)]
            if not len(a):
                return 'none'
            return 'upward %+.1f to %+.1f m/s2, median %+.1f' % (a.min(), a.max(), np.median(a))
        print('%-9s %3d frames; lowest end of a bone %+.3f m; without touch until 81646d7: %3d (%s); now: %3d (%s)' % (
            name, len(frames), lows.min(), (~old).sum(), falls(old), (~now).sum(), falls(now)))
        if each:
            off = np.flatnonzero(~old | ~now)
            for k in sorted(set(j for o in off for j in range(max(o - 2, 0), min(o + 3, len(frames))))):
                print('   frame %3d: until 81646d7 %s, now %s; lowest end %+.3f m (%s), root %.3f m, upward %+6.1f '
                      'm/s2' % (k, 'touch' if old[k] else 'air  ', 'touch' if now[k] else 'air  ', lows[k],
                                scene.asf.names[int(rows[k].argmin())], roots[k], acc[k]))
print('keyframes without touch: until 81646d7 %d, now %d' % tuple(total))
