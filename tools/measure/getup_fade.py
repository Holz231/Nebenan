"""getup_fade.py dir...: the falls nebenan_match_check getup wrote, library_getup_*.bin in the folders below each dir,
in their first 0.6 s, while the pose the ragdoll lay in fades into the recording: how deep the lowest point of the body
lies under the floor, how fast the fastest bone turns and how fast the pelvis goes up or down. See getup_way.sh. Reads
the files only; needs numpy; python -I."""
import glob
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'protomotions')]
import export_motion as em  # noqa: E402
import getup_file as gf  # noqa: E402

FADE = 36
points, reach = gf.body_points(em.bones_of())
points = points[:, :, [1, 2, 0]]
for folder in sys.argv[1:]:
    deep, turn, rise, seconds = [], [], [], []
    for path in sorted(glob.glob(os.path.join(folder, '**', '*.bin'), recursive=True)):
        x = np.fromfile(path, np.float32, offset=28).reshape(-1, 19, 13).astype(float)
        seconds.append(len(x) / 60.0)
        x = x[:FADE]
        low = (x[:, :, None, 1] + gf.turned(x[:, :, 3:7], points)[..., 1]).min(axis=2) - reach
        deep.append(-100.0 * low.min())
        turn.append(np.degrees(np.linalg.norm(x[:, :, 10:13], axis=2)).max())
        rise.append(np.abs(x[:, 0, 8]).max())
    deep, turn, rise = np.array(deep), np.array(turn), np.array(rise)
    print('%s: %d falls, %.2f s long' % (os.path.basename(os.path.normpath(folder)), len(deep), np.mean(seconds)))
    print('  deepest: median %.1f cm, %s' % (np.median(deep), ', '.join(
        'over %d cm in %.0f %%' % (k, 100.0 * (deep > k).mean()) for k in (2, 5, 10, 20))))
    print('  fastest turn: median %.0f, 90 %% %.0f, most %.0f degrees a second, over 2000 in %d' % (
        np.median(turn), np.percentile(turn, 90), turn.max(), (turn > 2000.0).sum()))
    print('  pelvis up or down: median %.2f, 90 %% %.2f, most %.2f m/s' % (
        np.median(rise), np.percentile(rise, 90), rise.max()))
