"""eval257.py check bank.nbbank ...: the lines of docs/Regeln/RULE257.txt (F101 R3, a steered humanoid that walks after a
bank of motions, without IK and without a network), measured with nebenan_match_check, the program given as check. For
every bank: how fast standing feet slide in its recordings (raw), the program of nebenan_gait_check at the speeds of the
style, walking and running ahead at the median speed of its FW and FR, and six random motions of 30 s with the seed 7.
Prints every line, held or missed, and what it measured. The speeds come from the bank itself: the median speed of its
root over the ground in FW and in FR. Run with python3 -I, needs numpy; runs four checks at a time."""
import os
import re
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np

REACH_SECONDS = 1.2
REACH_SLOWEST = 0.3
REACH_SHARE = 0.9
SPEED_OFF = 0.15
SLIDE_OVER_RAW = 0.05
SLIDE_STYLES_MISSED = 1
JOLT_MOST = 70.0
JOLT_MEAN = 45.0
LINE = re.compile(r'^(\S+)\s+reached\s+(-?[\d.]+) s, faced\s+(-?[\d.]+) s, speed off ([\d.]+) m/s, way off\s+([\d.]+) deg, '
                  r'slides ([\d.]+) / ([\d.]+) m/s, past\s+([\d.]+) %, jolt\s+([\d.]+) m/s2, switches (\d+), fell (\d+)')


def style_speeds(path):
    """The median speed of the root over the ground in FW and FR of a bank, see export_bank.py for the file"""
    data = open(path, 'rb').read()
    _, bones, count, _ = struct.unpack('<4i', data[8:24])
    fps = struct.unpack('<f', data[24:28])[0]
    at, motions = 28, []
    for _ in range(count):
        frames = struct.unpack('<i', data[at:at + 4])[0]
        motions.append((data[at + 4:at + 36].rstrip(b'\0').decode(), frames))
        at += 36
    width = 3 + 4 + 4 * (bones - 1) + 2
    rows = np.frombuffer(data[at:], dtype='<f4').reshape(-1, width)
    speeds, k = {}, 0
    for name, frames in motions:
        root = rows[k:k + frames, [0, 2]]
        k += frames
        v = np.linalg.norm(np.gradient(root, axis=0), axis=1) * fps
        speeds[name.rsplit('_', 1)[1]] = float(np.median(v))
    return speeds['FW'], speeds['FR']


def run(args):
    out = subprocess.run(args, capture_output=True, text=True)
    return out.stdout


def parse(text):
    parts, same = {}, 'the same' in text and 'NOT' not in text
    for line in text.split('\n'):
        m = LINE.match(line)
        if m:
            parts[m.group(1)] = dict(reached=float(m.group(2)), speed=float(m.group(4)), way=float(m.group(5)),
                                     s50=float(m.group(6)), past=float(m.group(8)), jolt=float(m.group(9)),
                                     switches=int(m.group(10)), fell=int(m.group(11)))
    return parts, same


def main(seed='7'):
    check, banks = sys.argv[1], sys.argv[2:]
    jobs = []
    for bank in banks:
        walk, sprint = style_speeds(bank)
        jobs.append([check, '--bank', bank, 'raw'])
        jobs.append([check, '--bank', bank, 'program', '%.3f' % walk, '%.3f' % sprint])
        jobs.append([check, '--bank', bank, 'random', '6', '30', seed])
    with ThreadPoolExecutor(max_workers=4) as pool:
        outs = list(pool.map(run, jobs))
    styles = []
    shares = {'walk': 1.0, 'run': None, 'back': 0.75, 'side': 0.65, 'bend': 1.0}
    for i, bank in enumerate(banks):
        raw = float(re.search(r'slides ([\d.]+) /', outs[3 * i]).group(1))
        program, same1 = parse(outs[3 * i + 1])
        random, same2 = parse(outs[3 * i + 2])
        walk, sprint = style_speeds(bank)
        asked = {part: sprint if share is None else share * walk for part, share in shares.items()}
        styles.append(dict(name=os.path.basename(bank)[:-7], raw=raw, program=program, random=random, same=same1 and same2,
                           asked=asked))

    def show(name, held, text):
        print('%s %s: %s' % (name, 'held' if held else 'MISSED', text))

    show('M1', all(s['same'] for s in styles), '%d of %d styles run to the bit alike again and with four threads' % (
        sum(s['same'] for s in styles), len(styles)))
    reached, late, total = 0, [], 0
    for s in styles:
        for part in ('walk', 'run', 'back', 'side', 'bend'):
            if s['asked'][part] < REACH_SLOWEST:
                continue
            total += 1
            t = s['program'][part]['reached']
            if 0.0 <= t <= REACH_SECONDS:
                reached += 1
            else:
                late.append('%s %s %s' % (s['name'], part, 'never' if t < 0 else '%.2f s' % t))
    show('M2', reached >= REACH_SHARE * total, '%d of %d moving parts asked %.1f m/s or more get to 80 %% of their speed '
         'within %.1f s (needed %d)%s' % (reached, total, REACH_SLOWEST, REACH_SECONDS, int(np.ceil(REACH_SHARE * total)),
                                          ''.join('\n    ' + x for x in late)))
    off = np.mean([s['program']['all']['speed'] for s in styles])
    show('M3', off <= SPEED_OFF, 'the speed is %.3f m/s off in the second half of a part, in the mean over the programs '
         '(allowed %.2f)' % (off, SPEED_OFF))
    missed = []
    for s in styles:
        slide = 0.5 * (s['program']['all']['s50'] + s['random']['all']['s50'])
        if slide > s['raw'] + SLIDE_OVER_RAW:
            missed.append('%s %.3f against %.3f raw' % (s['name'], slide, s['raw']))
    over = np.mean([0.5 * (s['program']['all']['s50'] + s['random']['all']['s50']) - s['raw'] for s in styles])
    show('M4', len(missed) <= SLIDE_STYLES_MISSED, 'standing feet slide %+.3f m/s over the recordings in the median, %d styles '
         'more than %.2f over (allowed %d)%s' % (over, len(missed), SLIDE_OVER_RAW, SLIDE_STYLES_MISSED,
                                                 ''.join('\n    ' + x for x in missed)))
    jolts = [s[form]['all']['jolt'] for s in styles for form in ('program', 'random')]
    show('M5', max(jolts) <= JOLT_MOST and np.mean(jolts) <= JOLT_MEAN, 'the hardest jolt of the pelvis %.1f m/s2 '
         '(allowed %.0f), in the mean over the runs %.1f (allowed %.0f)' % (max(jolts), JOLT_MOST, np.mean(jolts), JOLT_MEAN))
    past = np.mean([0.5 * (s['program']['all']['past'] + s['random']['all']['past']) for s in styles])
    print('M6 measured: a joint more than 5 degrees past its limits in %.1f %% of the updates, by style:%s' % (past, ''.join(
        '\n    %-15s %5.1f %%' % (s['name'], 0.5 * (s['program']['all']['past'] + s['random']['all']['past'])) for s in styles)))
    fell = sum(s[form]['all']['fell'] for s in styles for form in ('program', 'random'))
    print('   the figure fell in %d updates; switches a minute in the mean %.0f' % (fell, np.mean(
        [s['random']['all']['switches'] / 3.0 for s in styles])))


if __name__ == '__main__':
    main()
