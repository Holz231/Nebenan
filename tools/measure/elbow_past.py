"""elbow_past.py dump_dir: the elbows of banks against their limit, 5 degrees past straight: per set of banks and per
bank, in how many frames an elbow lies past it, how far, and in runs of how many frames. Reads the lines of joint_dump.c
with the name of the bank in front, one file a bank, <set>_<bank>.tsv, the set getup, cmu, crowd or style:

  joint_dump BANK | awk -F'\\t' -v b=NAME 'NR > 1 && $5 >= 7 && $5 <= 12 { print b "\\t" $0 }' > dump_dir/style_NAME.tsv

python3 -I, no packages. 21 December 2026, the data of 8d as a3867f6 wrote them: an elbow more than 5 degrees past its
limit in 70 of the 3920 frames of the bank to get up (1.79 %, by up to 13.2 degrees, five runs a side, in 140_02,
140_04, 140_08 and 140_09), in 5228 of the 704 335 frames of the 36 styles (0.74 %; left 0.60 %, right 0.17 %, by up to
23.5), in none of CrowdDNA. See "Überstreckte Ellbogen" in docs/Roadmap.md."""
import glob
import os
import sys
from collections import defaultdict

# bones of the forearms and the limit an elbow stretched past straight is counted at, see joint_dump.c
FOREARMS = ((8, 'left'), (11, 'right'))
LOWER_ANGLE = 6


def pct(v, q):
    v = sorted(v)
    return v[min(len(v) - 1, int(q * len(v)))] if v else float('nan')


def main():
    sets = defaultdict(list)
    for path in sorted(glob.glob(os.path.join(sys.argv[1], '*.tsv'))):
        sets[os.path.basename(path).split('_')[0]].append(path)
    for name in ('getup', 'cmu', 'crowd', 'style'):
        frames = 0
        angle = {8: [], 11: []}
        past = {8: defaultdict(list), 11: defaultdict(list)}   # bank -> (motion, frame, angle, past)
        per_bank = defaultdict(int)
        either = set()
        for path in sets[name]:
            with open(path) as f:
                for line in f:
                    c = line.split('\t')
                    b = int(c[5])
                    if b not in angle:
                        continue
                    if b == 8:
                        frames += 1
                        per_bank[c[0]] += 1
                    a, p, limit = float(c[8]), float(c[9]), int(c[10])
                    angle[b].append(a)
                    if p > 5.0 and limit == LOWER_ANGLE:
                        past[b][c[0]].append((c[1], int(c[2]), a, p))
                        either.add((c[0], c[1], int(c[2])))
        if not frames:
            continue
        print('\n===== %s: %d frames, an elbow more than 5 degrees past its limit in %d (%.2f %%)' % (
            name, frames, len(either), 100.0 * len(either) / frames))
        for b, side in FOREARMS:
            v = angle[b]
            below = [100.0 * sum(1 for a in v if a < t) / len(v) for t in (0.0, -5.0, -10.0, -15.0, -20.0)]
            print('%s elbow: angle 0.1 %% %.1f, 1 %% %.1f, 5 %% %.1f, median %.1f; below 0 in %.2f %%, -5 %.2f %%, '
                  '-10 %.2f %%, -15 %.2f %%, -20 %.2f %%' % (side, pct(v, 0.001), pct(v, 0.01), pct(v, 0.05),
                                                             pct(v, 0.5), *below))
            rows = [r for rs in past[b].values() for r in rs]
            if not rows:
                continue
            far = [r[3] for r in rows]
            print('   more than 5 past: %d frames (%.2f %%), past by median %.1f, 95 %% %.1f, most %.1f' % (
                len(rows), 100.0 * len(rows) / frames, pct(far, 0.5), pct(far, 0.95), max(far)))
            runs = []
            for bank, rs in past[b].items():
                for m, k, a, p in sorted(rs):
                    if runs and runs[-1][0] == (bank, m) and k <= runs[-1][2] + 1:
                        runs[-1][2] = k
                        runs[-1][3] = max(runs[-1][3], p)
                    else:
                        runs.append([(bank, m), k, k, p])
            lens = [r[2] - r[1] + 1 for r in runs]
            print('   %d runs, frames in a run: median %d, 95 %% %d, longest %d' % (len(runs), pct(lens, 0.5),
                                                                                  pct(lens, 0.95), max(lens)))
            if name in ('getup', 'cmu'):
                for r in runs:
                    print('      %s frames %d to %d, most %.1f' % (r[0][1], r[1], r[2], r[3]))
                continue
            banks = sorted(((len(rs), bank) for bank, rs in past[b].items()), reverse=True)
            share = ['%s %.2f %%' % (bank, 100.0 * n / per_bank[bank]) for n, bank in banks[:14]]
            print('   by bank: ' + ', '.join(share))
            print('   banks with any: %d of %d' % (len(banks), len(per_bank)))
            motions = defaultdict(int)
            for rs in past[b].values():
                for r in rs:
                    motions[r[0]] += 1
            top = sorted(motions.items(), key=lambda x: -x[1])[:12]
            print('   by motion: ' + ', '.join('%s %d' % t for t in top) + '; motions with any: %d' % len(motions))


if __name__ == '__main__':
    main()
