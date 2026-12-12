"""pick_checkpoint.py: which checkpoint of a training goes into the game, measured in the library, F103 B9. The
evaluation of ProtoMotions and the falls in the library do not go in step (at epoch 8000 of training 5 ProtoMotions
lost 165 of 480 motions and the library held every line of R4), so this measures in the library: for every checkpoint
epoch_N.ckpt of a training it writes the network with export_tracker.py into a folder of its own and lets
nebenan_match_check steer a figure after each bank at random and as with a gamepad, on seeds no round has used, and
counts the falls. Run it from the root of the checkout of ProtoMotions, in its environment:

  python ~/Nebenan/tools/protomotions/pick_checkpoint.py --run results/nebenan_mimic_t6 \\
      --banks ~/r4/banks --checker ~/Nebenan/build-sim/bin/nebenan_match_check \\
      --sim-library ~/pick/libnebenan_sim.so --out ~/pick/t6

--sim-library is a copy of the simulator library for the export, never the file a running training has loaded.
--every takes only epochs divisible by it (default 1000), --from and --to bound them. --watch S looks again every S
seconds for new checkpoints until it is stopped, to run beside a training; checkpoints already measured stay in
OUT/results.tsv and are not measured again. --average K also measures the mean of the networks of the K best
checkpoints (average_trackers.py), the way the networks of training 5 and 6 went into the library. --push ACROSS UP
SPIN [SOONEST LATEST] measures with pushes as well (nebenan_match_check --push), as a third steering.

Seeds: by default 307 and 311, which no round and no training has used; a choice made on them is not a fresh
measurement any more, so a rule of a round takes other seeds. Each measurement plays COUNT motions of SECONDS on every
bank and seed (default 12 of 30 s) and runs three times, the third with four threads; the line is marked where the
three do not end bit-identical. Needs only Python 3 besides what export_tracker.py needs."""
import argparse
import concurrent.futures
import glob
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ALL = re.compile(r'^all .*?fell (\d+), falls (\d+), error ([\d.]+) / ([\d.]+) m(?:, pushes (\d+), falls after a push (\d+))?')
SAME = re.compile(r'bones at the end .*: (the same|NOT the same)')
COLUMNS = ['checkpoint', 'falls', 'random', 'pad', 'push', 'mean', 'worst', 'same']


def parse():
    p = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    p.add_argument('--run', required=True, help='the folder of a training, results/NAME')
    p.add_argument('--banks', required=True, help='a folder of .nbbank files, one per style')
    p.add_argument('--checker', required=True, help='nebenan_match_check of the same checkout')
    p.add_argument('--sim-library', required=True, help='a copy of the simulator library for the export')
    p.add_argument('--out', required=True, help='where the networks and results.tsv go')
    p.add_argument('--seeds', default='307,311')
    p.add_argument('--count', type=int, default=12)
    p.add_argument('--seconds', type=float, default=30.0)
    p.add_argument('--every', type=int, default=1000)
    p.add_argument('--from', dest='first', type=int, default=0)
    p.add_argument('--to', dest='last', type=int, default=10 ** 9)
    p.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 2) - 2))
    p.add_argument('--watch', type=float, default=0.0, help='seconds between looks for new checkpoints, 0 for once')
    p.add_argument('--average', type=int, default=0, help='also the mean of the K best checkpoints')
    p.add_argument('--push', nargs='+', type=float, default=None, help='ACROSS UP SPIN [SOONEST LATEST]')
    a = p.parse_args()
    if a.push is not None and len(a.push) not in (3, 5):
        p.error('--push takes ACROSS UP SPIN and maybe SOONEST LATEST')
    return a


def epochs(args):
    found = {}
    for path in glob.glob(os.path.join(args.run, 'epoch_*.ckpt')):
        m = re.match(r'epoch_(\d+)\.ckpt$', os.path.basename(path))
        if m:
            n = int(m.group(1))
            if n % args.every == 0 and args.first <= n <= args.last:
                found[n] = path
    return [found[n] for n in sorted(found)]


def export(args, checkpoint, out):
    os.makedirs(os.path.dirname(out), exist_ok=True)
    env = dict(os.environ, NEBENAN_SIM_LIBRARY=os.path.abspath(args.sim_library))
    cmd = [sys.executable, os.path.join(HERE, 'sim', 'run.py'), os.path.join(HERE, 'export_tracker.py'),
           '--checkpoint', checkpoint, '--out', out, '--check', '0']
    done = subprocess.run(cmd, env=env, capture_output=True, text=True)
    if done.returncode != 0 or not os.path.exists(out):
        raise RuntimeError('export of %s failed:\n%s' % (checkpoint, (done.stdout + done.stderr)[-2000:]))


def one(args, tracker, bank, seed, form, push):
    cmd = [args.checker, '--track', tracker, '--bank', bank]
    if push:
        cmd += ['--push'] + ['%g' % x for x in args.push]
    cmd += [form, str(args.count), '%g' % args.seconds, str(seed)]
    text = subprocess.run(cmd, capture_output=True, text=True).stdout
    line = next((m for m in map(ALL.match, text.splitlines()) if m), None)
    same = SAME.search(text)
    if line is None or same is None:
        raise RuntimeError('no result from %s:\n%s' % (' '.join(cmd), text[-1500:]))
    return int(line.group(2)), float(line.group(3)), float(line.group(4)), same.group(1) == 'the same'


def measure(args, tracker):
    banks = sorted(glob.glob(os.path.join(args.banks, '*.nbbank')))
    if not banks:
        raise RuntimeError('no .nbbank in %s' % args.banks)
    seeds = [int(s) for s in args.seeds.split(',')]
    steerings = [('random', 'random', False), ('pad', 'pad', False)]
    if args.push is not None:
        steerings.append(('push', 'random', True))
    jobs = [(name, bank, seed, form, push) for name, form, push in steerings for bank in banks for seed in seeds]
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(lambda j: one(args, tracker, j[1], j[2], j[3], j[4]), jobs))
    row = {'random': 0, 'pad': 0, 'push': '-' if args.push is None else 0}
    for (name, *_), (falls, mean, worst, same) in zip(jobs, results):
        row[name] += falls
    row['falls'] = row['random'] + row['pad'] + (row['push'] if args.push is not None else 0)
    row['mean'] = '%.3f' % (sum(r[1] for r in results) / len(results))
    row['worst'] = '%.3f' % max(r[2] for r in results)
    row['same'] = 'yes' if all(r[3] for r in results) else 'NO'
    return row


def load(path):
    rows = {}
    if os.path.exists(path):
        with open(path) as f:
            for line in f.read().splitlines()[1:]:
                cells = line.split('\t')
                if len(cells) == len(COLUMNS):
                    rows[cells[0]] = dict(zip(COLUMNS, cells))
    return rows


def save(path, rows):
    with open(path + '.tmp', 'w') as f:
        f.write('\t'.join(COLUMNS) + '\n')
        for row in sorted(rows.values(), key=lambda r: (int(r['falls']), r['checkpoint'])):
            f.write('\t'.join(str(row[c]) for c in COLUMNS) + '\n')
    os.replace(path + '.tmp', path)


def show(rows):
    print('%-28s %6s %7s %5s %5s %7s %7s %5s' % ('checkpoint', 'falls', 'random', 'pad', 'push', 'mean', 'worst', 'same'))
    for row in sorted(rows.values(), key=lambda r: (int(r['falls']), r['checkpoint'])):
        print('%-28s %6s %7s %5s %5s %7s %7s %5s' % tuple(row[c] for c in COLUMNS))
    sys.stdout.flush()


def average(args, rows):
    single = [r for r in rows.values() if r['checkpoint'].startswith('epoch_')]
    if args.average < 2 or len(single) < args.average:
        return None
    best = sorted(single, key=lambda r: (int(r['falls']), r['checkpoint']))[:args.average]
    name = 'mean_' + '_'.join(str(n) for n in sorted(int(r['checkpoint'][6:]) for r in best))
    if name in rows:
        return None
    out = os.path.join(args.out, name, 'tracker.bin')
    os.makedirs(os.path.dirname(out), exist_ok=True)
    inputs = [os.path.join(args.out, r['checkpoint'], 'tracker.bin') for r in best]
    subprocess.run([sys.executable, os.path.join(HERE, 'average_trackers.py'), out] + inputs, check=True,
                   capture_output=True)
    return name, out


def main():
    args = parse()
    os.makedirs(args.out, exist_ok=True)
    table = os.path.join(args.out, 'results.tsv')
    rows = load(table)
    while True:
        new = False
        for checkpoint in epochs(args):
            name = os.path.splitext(os.path.basename(checkpoint))[0]
            if name in rows:
                continue
            tracker = os.path.join(args.out, name, 'tracker.bin')
            print('%s: export and measure' % name)
            sys.stdout.flush()
            export(args, checkpoint, tracker)
            rows[name] = dict(measure(args, tracker), checkpoint=name)
            save(table, rows)
            new = True
        mean = average(args, rows)
        if mean is not None:
            print('%s: measure' % mean[0])
            rows[mean[0]] = dict(measure(args, mean[1]), checkpoint=mean[0])
            save(table, rows)
            new = True
        if new or args.watch <= 0:
            show(rows)
        if args.watch <= 0:
            return 0
        time.sleep(args.watch)


if __name__ == '__main__':
    sys.exit(main())
