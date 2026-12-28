"""steered_nets.py: networks beside each other in the steered game, the measure by which the recipe of 8d was compared
(F103 C1, C4 and C8 in docs/Roadmap.md). Every network drives a figure after every bank, steered at random by
nebenan_match_check, the same way for every network:

  python3 -I tools/measure/steered_nets.py nebenan_match_check BANKS [--jobs 12] [--pad] [--push] name=tracker.bin ...

BANKS is the folder with the banks of training8d.sh, the one to get up with is left out. For each network and bank it
steers twice for some 220 s, each time with two seeds of its own. A row a network: the falls a minute on its feet in the
one and in the other, how far speed and way are from what was steered, the farthest bone from the animation, the share
of the time on the ground, and the jerk of the bodies, how fast their acceleration changes, the mean over the banks of
the median, if the program was built with spring_armature.patch. With --pad and --push the falls a minute steered as by
a gamepad and at random with the pushes of the training too, some 90 s a bank each. 36 banks take a minute a network and
a half on 12 cores, twice that with both.

The falls are counted over the time the program says the figure was on its feet. Until 26 December 2026 that was what it
was asked to play less the time on the ground, but it plays every part of the steering to its end, 9 to 37 % longer: all
falls a minute told until then are too high, by about a sixth steered at random. And the second number was the share of
runs of 4 s with a fall: the program strings its runs together, so none of them began from standing, and it drew the
same steering as in the first, so it told little that was new."""
import argparse
import glob
import os
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor

RUNS = {'long': (['random', '5', '20'], (3, 4)), 'again': (['random', '5', '20'], (13, 14)),
        'pad': (['pad', '2', '20'], (5, 6)), 'push': (['random', '2', '20'], (5, 6))}
PUSHES = ['--push', '0.5', '0.1', '0.5', '1.5', '4']


def number(name, line):
    return float(re.search(name + r'\s+(-?[\d.]+)', line)[1])


def play(program, network, bank, kind, seed):
    """What the program says about all parts of its runs together, and the jerk, None if it does not tell it"""
    call = [program, '--track', network, '--bank', bank] + (PUSHES if kind == 'push' else []) + RUNS[kind][0]
    said = subprocess.run(call + [str(seed)], capture_output=True, text=True, check=True).stdout
    jerk = re.search(r'^tremble\s+(\d+) windows, jerk [\d.]+ in the mean, ([\d.]+) median', said, re.M)
    line = re.search(r'^all .*', said, re.M)[0]
    if 'on its feet' not in line:
        raise SystemExit('%s does not say how long the figure was on its feet: build it anew' % program)
    return line, float(jerk[2]) if jerk and int(jerk[1]) > 50 else None


def a_minute(lines):
    """The falls a minute on the feet and the share of the time on the ground"""
    down = sum(number('fell', line) for line in lines) / 60.0
    feet = sum(number('on its feet', line) for line in lines)
    return 60.0 * sum(number('falls', line) for line in lines) / feet, down / (feet + down)


def main():
    parser = argparse.ArgumentParser(description='networks beside each other in the steered game')
    parser.add_argument('program')
    parser.add_argument('banks')
    parser.add_argument('networks', nargs='+', metavar='name=tracker.bin')
    parser.add_argument('--jobs', type=int, default=12)
    parser.add_argument('--pad', action='store_true', help='steered as by a gamepad too')
    parser.add_argument('--push', action='store_true', help='steered at random with the pushes of the training too')
    args = parser.parse_args()
    banks = [b for b in sorted(glob.glob(os.path.join(args.banks, '*.nbbank'))) if 'getup' not in os.path.basename(b)]
    kinds = ['long', 'again'] + ['pad'] * args.pad + ['push'] * args.push
    print('%d banks\n%-12s %8s %8s %8s %8s %8s %8s %8s%s' % (
        len(banks), '', 'a minute', 'again', 'speed', 'way', 'farthest', 'down', 'jerk',
        ''.join(' %8s' % kind for kind in kinds[2:])))
    with ThreadPoolExecutor(args.jobs) as pool:
        for name, network in (n.split('=', 1) for n in args.networks):
            asked = {kind: [pool.submit(play, args.program, network, bank, kind, seed)
                            for seed in RUNS[kind][1] for bank in banks] for kind in kinds}
            told = {kind: [a.result() for a in answers] for kind, answers in asked.items()}
            lines = {kind: [line for line, _ in answers] for kind, answers in told.items()}
            falls, down = a_minute(lines['long'])
            mean = {key: sum(number(key, line) for line in lines['long']) / len(lines['long'])
                    for key in ('speed off', 'way off', 'error')}
            jerks = [jerk for _, jerk in told['long'] if jerk is not None]
            print('%-12s %8.2f %8.2f %4.2f m/s %4.0f deg %6.2f m %6.0f %% %8s%s' % (
                name, falls, a_minute(lines['again'])[0],
                mean['speed off'], mean['way off'], mean['error'], 100.0 * down,
                '%.0f' % (sum(jerks) / len(jerks)) if jerks else '-',
                ''.join(' %8.1f' % a_minute(lines[kind])[0] for kind in kinds[2:])), flush=True)


if __name__ == '__main__':
    main()
