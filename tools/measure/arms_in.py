"""arms_in.py repo dir_now dir_changed jobs NAME...: do the arms of a bank whose elbows were turned back lie in the
body? Every motion of the bank NAME that differs between the two folders goes through export_motion.arms_out, the
library's nbHumanoidArmsOut, once as it is now and once changed: the arms it turns (per frame and side), the most it
turns one by, and the arms it leaves in a bone. The banks went through it once already when they were made. Needs numpy
and the simulator library in build-sim; python3 -I.

21 December 2026, LeanBack with the elbows turned back by elbow_within.py (aim): arms_out turns none of the arms of now
and 77 of the changed ones, by 0.1 degrees at most, in LeanBack_FR and LeanBack_BR. So the step belongs before
arms_out, where elbow_copy.py puts it. See "Überstreckte Ellbogen" in docs/Roadmap.md."""
import os
import struct
import sys
import time
from concurrent.futures import ProcessPoolExecutor

import numpy as np

repo, dir_now, dir_new, jobs = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
sys.path.insert(0, os.path.join(repo, 'tools', 'mannequin'))
sys.path.insert(0, os.path.join(repo, 'tools', 'protomotions'))
import export_motion as em  # noqa: E402


def read_bank(path):
    b = open(path, 'rb').read()
    version, bones, count, zero = struct.unpack('<4i', b[8:24])
    off = 28
    motions = []
    for _ in range(count):
        motions.append((b[off + 4:off + 36].rstrip(b'\0').decode(), struct.unpack('<i', b[off:off + 4])[0]))
        off += 36
    return motions, np.frombuffer(b[off:], dtype='<f4').reshape(-1, 7 + 4 * (bones - 1) + 2).copy()


def frames_of(data):
    return [{'rotations': [np.array([0.0, 0.0, 0.0, 1.0])] + [np.array(row[7 + 4 * i:11 + 4 * i], dtype=float)
                                                              for i in range(18)]} for row in data]


def one(job):
    name, motion, a, b = job
    t = time.time()
    return name, motion, len(a), int((np.abs(a - b).max(axis=1) > 0).sum()), em.arms_out(frames_of(a)), \
        em.arms_out(frames_of(b)), time.time() - t


def main():
    work = []
    for name in sys.argv[5:]:
        motions, now = read_bank(os.path.join(dir_now, name + '.nbbank'))
        _, new = read_bank(os.path.join(dir_new, name + '.nbbank'))
        at = 0
        for motion, n in motions:
            if not np.array_equal(now[at:at + n], new[at:at + n]):
                work.append((name, motion, now[at:at + n], new[at:at + n]))
            at += n
    print('%d motions that differ' % len(work), flush=True)
    total = np.zeros(6)
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        for name, motion, n, changed, r0, r1, seconds in pool.map(one, work):
            total += [n, changed, r0[0], r1[0], r0[3], r1[3]]
            if r0[0] != r1[0] or r0[3] != r1[3]:
                print('%-24s %5d frames, %4d changed: arms turned now %d (most %.1f degrees), changed %d (most %.1f); '
                      'left in a bone now %d, changed %d; %.0f s' % (motion, n, changed, r0[0], np.degrees(r0[1]),
                          r1[0], np.degrees(r1[1]), r0[3], r1[3], seconds), flush=True)
    print('all: %d frames in these motions, %d changed; arms that arms_out turns now %d, changed %d; arms it leaves in '
          'a bone now %d, changed %d' % tuple(total))


if __name__ == '__main__':
    main()
