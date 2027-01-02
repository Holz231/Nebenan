"""hits_net.py: how often the figure falls after the hits of the demo, with one network or more, 31 December 2026: runs
hits_net.c, standing, walking and running, all four kinds of hits, 12 banks, 1440 times a network. About 20 s a network
with 10 jobs.

  hits_net.py PROGRAM BANKS NETWORK.bin ... [--impulse 80] [--burst 1] [--gap 0.125] [--count 10] [--seed 8] [--jobs 8]

PROGRAM is hits_net.c, built against the library of a build-sim, from the root of the repo:
  cc -O2 -o hits_net tools/measure/hits_net.c -Iinclude -Iextern/box3d/include build-sim/src/libnebenan.a \\
      build-sim/extern/box3d/src/libbox3d.a -lstdc++ -lm -lpthread"""
import argparse
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor

STYLES = 'Neutral Angry Proud Drunk Old Rushed Akimbo Zombie BigSteps LimpLeft Heavyset Stiff'.split()
SPEEDS = ('0', '1.4', '3')
KINDS = ('chest', 'side', 'face', 'arm')

parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
parser.add_argument('program')
parser.add_argument('banks')
parser.add_argument('networks', nargs='+')
for name, default in (('impulse', '80'), ('burst', '1'), ('gap', '0.125'), ('count', '10'), ('seed', '8')):
    parser.add_argument('--' + name, default=default)
parser.add_argument('--jobs', type=int, default=8)
args = parser.parse_args()
banks = [os.path.join(args.banks, style + '.nbbank') for style in STYLES]


def play(job):
    network, speed, kind = job
    call = [args.program, network, args.impulse, str(kind), speed, args.count, args.burst, args.gap, args.seed] + banks
    said = subprocess.run(call, capture_output=True, text=True)
    assert said.returncode == 0, said.stdout + said.stderr
    return job, [float(x) for x in said.stdout.split()[4:]]


jobs = [(network, speed, kind) for network in args.networks for speed in SPEEDS for kind in range(len(KINDS))]
with ThreadPoolExecutor(args.jobs) as pool:
    rows = list(pool.map(play, jobs))


def share(network, speed=None, kind=None):
    chosen = [r for (n, s, k), r in rows if n == network and speed in (None, s) and kind in (None, k)]
    return 100 * sum(r[1] for r in chosen) / sum(r[0] for r in chosen)


print('%s N s, %s at a time %s s apart: how many of a hundred it falls after' % (args.impulse, args.burst, args.gap))
for network in args.networks:
    mine = [r for (n, _, _), r in rows if n == network]
    falls = sum(r[1] for r in mine)
    line = '%-20s %5.1f %% of %d' % (os.path.basename(network), share(network), sum(r[0] for r in mine))
    line += '; standing, walking, running ' + ' '.join('%.1f' % share(network, speed=s) for s in SPEEDS)
    line += '; ' + ' '.join('%s %.1f' % (name, share(network, kind=k)) for k, name in enumerate(KINDS))
    if falls:
        line += '; upright as it fell %.0f %%, %.2f s after' % (100 * sum(r[4] for r in mine) / falls,
                                                              sum(r[7] for r in mine) / falls)
    caught = sum(r[8] for r in mine) if len(mine[0]) > 8 else 0  # a program built before 2 January 2027 does not say
    if caught:
        line += '; its animation caught it after %.0f %% of the hits, and then it fell after %.0f %% of them' % (
            100 * caught / sum(r[0] for r in mine), 100 * sum(r[9] for r in mine) / caught)
    print(line + '; %d falls without a hit in %.0f min' % (sum(r[2] for r in mine), sum(r[3] for r in mine) / 60))
