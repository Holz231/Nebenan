"""eval258.py check tracker.bin bank.nbbank ...: the lines of docs/Regeln/RULE258.txt (F101 R4, the network of training 4
follows a figure that walks after a bank, on flat ground), measured with nebenan_match_check, the program given as
check, and the network of tracker.bin. For every bank the figure walks after it, and once the figure walks with the gait
of the library, both driven by the network: the program of nebenan_gait_check at the speeds of the style, as in
eval257.py, and six random motions of 30 s with the seed 11. Prints every line, held or missed, and what it measured.
Run with python3 -I, needs numpy; runs four checks at a time."""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from eval257 import style_speeds  # noqa: E402

LINE = re.compile(r'^(\S+)\s+reached .*?slides ([\d.]+) / ([\d.]+) m/s, past\s+([\d.]+) %, jolt\s+([\d.]+) m/s2, '
                  r'switches (\d+), fell (\d+), falls (\d+), error ([\d.]+) / ([\d.]+) m')


def run(args):
    return subprocess.run(args, capture_output=True, text=True).stdout


def parse(text):
    parts = {}
    for line in text.split('\n'):
        m = LINE.match(line)
        if m:
            parts[m.group(1)] = dict(s50=float(m.group(2)), falls=int(m.group(8)), error=float(m.group(9)),
                                     worst=float(m.group(10)))
    return parts, 'the same' in text and 'NOT' not in text


def main(seed='11'):
    check, tracker, banks = sys.argv[1], sys.argv[2], sys.argv[3:]
    jobs = []
    for bank in banks:
        walk, sprint = style_speeds(bank)
        speeds = ['%.3f' % walk, '%.3f' % sprint]
        jobs.append([check, '--track', tracker, '--bank', bank, 'program'] + speeds)
        jobs.append([check, '--track', tracker, '--bank', bank, 'random', '6', '30', seed])
        jobs.append([check, '--track', tracker, 'program'] + speeds)
    jobs.append([check, '--track', tracker, 'random', '6', '30', seed])
    with ThreadPoolExecutor(max_workers=4) as pool:
        outs = list(pool.map(run, jobs))
    gaitRandom, gaitSame = parse(outs[-1])
    styles = []
    for i, bank in enumerate(banks):
        program, s1 = parse(outs[3 * i])
        random, s2 = parse(outs[3 * i + 1])
        gaitProgram, s3 = parse(outs[3 * i + 2])
        styles.append(dict(name=os.path.basename(bank)[:-7], program=program, random=random, gait=gaitProgram,
                           same=s1 and s2 and s3))

    def show(name, held, text):
        print('%s %s: %s' % (name, 'held' if held else 'MISSED', text))

    show('T1', all(s['same'] for s in styles) and gaitSame,
         '%d of %d styles run to the bit alike again and with four threads' % (sum(s['same'] for s in styles), len(styles)))
    bankFalls = sum(s['random']['all']['falls'] for s in styles)
    gaitFalls = gaitRandom['all']['falls'] * len(styles)
    show('T2', bankFalls < gaitFalls, 'in the random motions the figure falls %d times after the banks, %d times with the '
         'gait (%d for each of the %d styles)' % (bankFalls, gaitFalls, gaitRandom['all']['falls'], len(styles)))
    bankProgram = sum(s['program']['all']['falls'] for s in styles)
    gaitProgram = sum(s['gait']['all']['falls'] for s in styles)
    hard = ('stop', 'back', 'side')
    hardFalls = sum(s['program'][p]['falls'] for s in styles for p in hard)
    show('T3', bankProgram <= gaitProgram and hardFalls == 0, 'in the programs at the speeds of the styles %d falls after '
         'the banks, %d with the gait; stopping, backward and to the side after the banks %d' % (
             bankProgram, gaitProgram, hardFalls))
    print('T4 measured: the bones from where the decision before sent them, in the mean over the random motions: after the '
          'banks %.3f m, at most %.3f; with the gait %.3f m, at most %.3f' % (
              np.mean([s['random']['all']['error'] for s in styles]), max(s['random']['all']['worst'] for s in styles),
              gaitRandom['all']['error'], gaitRandom['all']['worst']))
    print('   by style, random motions: falls after the bank, mean error, slide of standing feet in the median:%s' % ''.join(
        '\n    %-15s %3d  %.3f m  %.3f m/s' % (s['name'], s['random']['all']['falls'], s['random']['all']['error'],
                                            s['random']['all']['s50']) for s in styles))


if __name__ == '__main__':
    main()
