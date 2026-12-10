"""hand_jumps.py FILE...: in NBMOTION files of nebenan_gait_check, how far each hand turns against its forearm from one
frame to the next, degrees: the largest and how many frames above 20 and above 60."""
import sys

import numpy as np

BODY = 13
PAIRS = ((8, 9), (11, 12), (7, 8), (10, 11))


def conj(q):
    return q * np.array([-1, -1, -1, 1])


def mul(a, b):
    x1, y1, z1, w1 = np.moveaxis(a, -1, 0)
    x2, y2, z2, w2 = np.moveaxis(b, -1, 0)
    return np.stack([w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2, w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2,
                     w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2, w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2], -1)


worst = {p: (0.0, "") for p in PAIRS}
over20 = {p: 0 for p in PAIRS}
over60 = {p: 0 for p in PAIRS}
frames = 0
for path in sys.argv[1:]:
    raw = open(path, "rb").read()
    _, bones, count = np.frombuffer(raw, np.int32, 3, 8)
    d = np.frombuffer(raw, np.float32, count * bones * BODY, 28).reshape(count, bones, BODY).astype(np.float64)
    q = d[:, :, 3:7]
    frames += count
    for a, b in PAIRS:
        rel = mul(conj(q[:, a]), q[:, b])
        step = mul(conj(rel[:-1]), rel[1:])
        angle = 2 * np.degrees(np.arccos(np.clip(np.abs(step[:, 3]), 0, 1)))
        k = int(np.argmax(angle))
        if angle[k] > worst[(a, b)][0]:
            worst[(a, b)] = (float(angle[k]), "%s frame %d" % (path.split("/")[-1], k))
        over20[(a, b)] += int((angle > 20).sum())
        over60[(a, b)] += int((angle > 60).sum())
print("%d frames" % frames)
for p in PAIRS:
    print("bone %d against %d: at most %.1f deg in a frame (%s), %d frames over 20, %d over 60" % (
        p[1], p[0], worst[p][0], worst[p][1], over20[p], over60[p]))
