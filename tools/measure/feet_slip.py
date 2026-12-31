r"""feet_slip.py out [out ...]: how the feet of networks slip in the steered game, from the logs of feet_slip.patch

Apply feet_slip.patch in a second worktree on the commit that changed it last and build nebenan_match_check there in
build-sim. A log for each network and style, the name of the network without a dot:
  NB_ONCE=1 NB_FEET=out/NAME.STYLE.f32 build-sim/bin/nebenan_match_check --track net.bin \
    --bank STYLE.nbbank random 5 20 3
NB_SUBSTEPS=4 for a network from before 26 December 2026. Then this script tells for each network of the folder, needs
numpy:
  slip    how fast a foot slips over the ground that presses on it, m/s, the mean over all updates; heavy: with more
          than half of the weight of the figure on it, light: with less than a tenth
  loaded  how far it slides in a contact while it carries at least a fifth of the weight, mm, of contacts of more than 4
          updates; far: the share that slides more than 5 cm; after: the part after the animation has lifted the foot
  way     how far it slides in a contact at any load, mm, and how much of it is in the updates at the end where the
          animation has it up already; late: how many updates of 1/60 s those are
"""
import glob
import os
import sys

import numpy as np

COLUMNS = 20
UPDATE, FOOT, DOWN, POINTS, LOAD, BY_LOAD, PLAIN = range(7)


def runs(on):
    edges = np.flatnonzero(np.diff(np.concatenate([[0], on.astype(np.int8), [0]])))
    return zip(edges[::2], edges[1::2])


def read(path, updates, contacts):
    log = np.fromfile(path, np.float32).reshape(-1, COLUMNS)
    both = np.zeros(int(log[:, UPDATE].max()) + 1)
    np.add.at(both, log[:, UPDATE].astype(int), log[:, LOAD])
    weight = np.median(both[both > 0.0])
    for side in (0, 1):
        foot = log[log[:, FOOT] == side]
        on, down = foot[:, POINTS] > 0, foot[:, DOWN] > 0
        updates.append(np.column_stack([foot[on, PLAIN], foot[on, LOAD] / weight]))
        for a, b in runs(on):
            # the first contact is the start of the program, short ones are bounces
            if a < 12 or b - a <= 4:
                continue
            loaded, slid, has = foot[a:b, LOAD] / weight >= 0.2, foot[a:b, BY_LOAD] / 60.0, down[a:b]
            late = b - a - 1 - np.flatnonzero(has)[-1] if has.any() else 0
            contacts.append([slid[loaded].sum(), slid[loaded & ~has].sum(), slid.sum(), slid[b - a - late:].sum(),
                             late])
    return len(both)


def main():
    print('%-12s %6s %6s %6s | %8s %6s %6s %6s | %6s %6s %5s'
          % ('network', 'slip', 'heavy', 'light', 'contacts', 'loaded', 'far %', 'after', 'way', 'end', 'late'))
    for folder in sys.argv[1:]:
        for name in sorted({os.path.basename(p).split('.')[0] for p in glob.glob(folder + '/*.f32')}):
            updates, contacts = [], []
            for path in sorted(glob.glob('%s/%s.*.f32' % (folder, name))):
                read(path, updates, contacts)
            u, c = np.concatenate(updates), np.array(contacts)
            heavy, light = u[:, 1] >= 0.5, u[:, 1] < 0.1
            print('%-12s %6.3f %6.3f %6.2f | %8d %6.1f %6.1f %6.1f | %6.1f %6.1f %5.1f'
                  % (name, u[:, 0].mean(), u[heavy, 0].mean(), u[light, 0].mean(), len(c), 1000.0 * c[:, 0].mean(),
                     100.0 * np.mean(c[:, 0] > 0.05), 1000.0 * c[:, 1].mean(), 1000.0 * c[:, 2].mean(),
                     1000.0 * c[:, 3].mean(), c[:, 4].mean()))


if len(sys.argv) < 2:
    sys.exit(__doc__)
main()
