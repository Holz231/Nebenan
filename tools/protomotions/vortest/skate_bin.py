"""skate_bin.py DIR...: how fast the feet of recorded figures go over the ground while down, in the NBMOTION files
(library_*.bin) that nebenan_gait_check writes, y up: down where the foot body lies within 3 cm of its lowest in that
motion. Also how fast the pelvis changes its pace over the ground."""
import glob
import os
import sys

import numpy as np

FEET = (15, 18)
BODY = 13
slides, accel = [], []
count = 0
for folder in sys.argv[1:]:
    for path in sorted(glob.glob(os.path.join(folder, "library_*.bin"))):
        raw = open(path, "rb").read()
        assert raw[:8] == b"NBMOTION"
        _, bones, frames = np.frombuffer(raw, np.int32, 3, 8)
        rate = float(np.frombuffer(raw, np.float32, 1, 20)[0])
        p = np.frombuffer(raw, np.float32, frames * bones * BODY, 28).reshape(frames, bones, BODY)[:, :, :3]
        p = p.astype(np.float64)
        count += 1
        for f in FEET:
            y = p[:, f, 1]
            down = (y < y.min() + 0.03)[1:-1]
            v = np.linalg.norm(p[2:, f, ::2] - p[:-2, f, ::2], axis=1) * rate / 2
            slides.append(v[down])
        pv = (p[1:, 0, ::2] - p[:-1, 0, ::2]) * rate
        accel.append(np.linalg.norm(np.diff(pv, axis=0), axis=1) * rate)
s = np.concatenate(slides)
a = np.concatenate(accel)
print("%d motions: feet down median %.3f  90%% %.3f  99%% %.3f m/s | pelvis pace change 90%% %.1f  99%% %.1f m/s2" % (
    count, np.median(s), np.percentile(s, 90), np.percentile(s, 99), np.percentile(a, 90), np.percentile(a, 99)))
