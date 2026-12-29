"""track_corrections.py: networks in the steered game with the corrections the library lays on their targets, all of
them, some or none (F103, "Korrekturen hinter dem Netz gemessen" in docs/Roadmap.md). The game is that of
steered_nets.py, the program one with track_corrections.patch:

  python3 -I tools/measure/track_corrections.py nebenan_match_check BANKS ROWS.jsonl [--settings 1_1_1_0,1_1_1_1]
      [--kinds long,again] [--jobs 11] tracker.bin ...

A setting is four factors on what the library does: how far the trunk turns toward the animation, how far the arms do,
how far the arms reach for the hand of the animation, how far the legs do for its foot. The library is 1_1_1_0, until
29 December 2026 it was 1_1_1_1. m1 behind it lets the legs reach only as far as the figure is close to its animation,
m2 only the foot that swings in it, m3 only the one that stands. A row a network and setting: the falls a minute on its
feet for each kind of steering, how far hands, feet and all bones are from the animation against the pelvis and all
bones in the world (mm), the jerk, how far speed and way are off, the share of the time on the ground and how fast the
feet that press on the ground slip over it (m/s, mean and 95th percentile). The rows are added to ROWS.jsonl, and those
that are there already are left out: a measurement cut off goes on where it was.

NB_SUBSTEPS=4 before the call plays networks that were trained with four substeps, before 26 December 2026.

All runs of a row share the memory of one network and are played once instead of three times. That makes it some ten
times faster than steered_nets.py, with the same falls: half a minute a row of long and again on 12 cores."""
import argparse
import glob
import json
import os
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from steered_nets import PUSHES, RUNS, a_minute, number  # noqa: E402

RUNS['fresh4'] = (['random', '5', '20'], (23, 24, 25, 26))
RUNS['pad8'] = (['pad', '2', '20'], (5, 6, 25, 26, 27, 28, 29, 30))
RUNS['push8'] = (['random', '2', '20'], (5, 6, 25, 26, 27, 28, 29, 30))


def read(said):
    """The line about all parts, the jerk, how far the bones are off, how fast the feet slip"""
    line = re.search(r'^all .*', said, re.M)[0]
    jerk = re.search(r'^tremble\s+(\d+) windows, jerk [\d.]+ in the mean, ([\d.]+) median', said, re.M)
    offs = re.search(r'^offs\s+hands ([\d.]+) feet ([\d.]+) bones ([\d.]+) m against the pelvis, bones ([\d.]+)', said,
                     re.M)
    slip = re.search(r'slipped [\d.]+ m/s median, ([\d.]+) mean, ([\d.]+) 95th percentile after a switch \((\d+)\), '
                     r'[\d.]+ median, ([\d.]+) mean, ([\d.]+) 95th percentile elsewhere \((\d+)\)', said)
    if offs is None:
        raise SystemExit('the program does not say how far the hands are off: build it with track_corrections.patch')
    mean, late, many, mean2, late2, many2 = (float(v) for v in slip.groups()) if slip else [0.0] * 6
    slips = [(a * many + b * many2) / (many + many2) for a, b in ((mean, mean2), (late, late2))] if many + many2 else None
    return line, float(jerk[2]) if jerk and int(jerk[1]) > 50 else None, [float(v) for v in offs.groups()], slips


def play(program, network, setting, asked, jobs):
    """What the program says about every run of a network and setting, a kind, bank and seed each"""
    shares, _, mode = setting.partition('m')
    env = dict(os.environ, NB_ONCE='1', NB_SERVE=str(jobs), NB_CORRECTIONS=shares.replace('_', ' '),
               NB_FOOT_MODE=mode or '0')
    with tempfile.TemporaryDirectory() as folder:
        lines = [' '.join(['%s/%d' % (folder, i), '--bank', bank] + (PUSHES if kind.startswith('push') else [])
                          + RUNS[kind][0] + [str(seed)]) for i, (kind, bank, seed) in enumerate(asked)]
        subprocess.run([program, '--track', network], input='\n'.join(lines) + '\n', text=True, check=True, env=env)
        return [read(open('%s/%d' % (folder, i)).read()) for i in range(len(asked))]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('program')
    parser.add_argument('banks')
    parser.add_argument('rows')
    parser.add_argument('--settings', default='1_1_1_0,1_1_1_1')
    parser.add_argument('--kinds', default='long,again')
    parser.add_argument('--jobs', type=int, default=11)
    parser.add_argument('networks', nargs='+')
    args = parser.parse_args()
    banks = [b for b in sorted(glob.glob(os.path.join(args.banks, '*.nbbank'))) if 'getup' not in os.path.basename(b)]
    kinds = args.kinds.split(',')
    done = set()
    if os.path.exists(args.rows):
        done = {(row['net'], row['setting'], ','.join(row['falls'])) for row in map(json.loads, open(args.rows))}
    print('%d banks\n%-12s %-10s %s   hands   feet  bones  world  jerk  speed    way  down   slip' % (
        len(banks), 'network', 'setting', ' '.join('%7s' % kind for kind in kinds)))
    for network in args.networks:
        name = os.path.basename(network)[:-4]
        for setting in args.settings.split(','):
            if (name, setting, args.kinds) in done:
                continue
            asked = [(kind, bank, seed) for kind in kinds for seed in RUNS[kind][1] for bank in banks]
            told = play(args.program, network, setting, asked, args.jobs)
            falls = {k: a_minute([t[0] for t, ask in zip(told, asked) if ask[0] == k]) for k in kinds}
            jerks = [t[1] for t in told if t[1] is not None]
            slips = [t[3] for t in told if t[3] is not None]
            row = {'net': name, 'setting': setting, 'falls': {k: v[0] for k, v in falls.items()},
                   'down': {k: v[1] for k, v in falls.items()}, 'jerk': sum(jerks) / max(len(jerks), 1),
                   'slip': [sum(s[i] for s in slips) / max(len(slips), 1) for i in (0, 1)]}
            for i, key in enumerate(('hands', 'feet', 'bones', 'world')):
                row[key] = 1000.0 * sum(t[2][i] for t in told) / len(told)
            for key, says in (('speed', 'speed off'), ('way', 'way off')):
                row[key] = sum(number(says, t[0]) for t in told) / len(told)
            with open(args.rows, 'a') as out:
                out.write(json.dumps(row) + '\n')
            print('%-12s %-10s %s  %6.1f %6.1f %6.1f %6.1f %5.0f %6.3f %6.1f %4.0f%%  %.3f %.3f' % (
                name, setting, ' '.join('%7.3f' % v for v in row['falls'].values()), row['hands'], row['feet'],
                row['bones'], row['world'], row['jerk'], row['speed'], row['way'],
                100.0 * sum(row['down'].values()) / len(kinds), *row['slip']), flush=True)


if __name__ == '__main__':
    main()
