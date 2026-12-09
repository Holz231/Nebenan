"""eval256.py check.txt: the lines of docs/Regeln/RULE256.txt (F101 R2, the bank of motions) from what
nebenan_bank_check printed for the banks of the fresh styles. Prints every line, held or missed, and what it measured.
Run with python3 -I."""
import re
import sys

BYTES_PER_FRAME = 450
MICROSECONDS_PER_FRAME = 4.0
MISSES_ALLOWED = 6


def main():
    banks, motions, joints = [], [], {}
    current = None
    for line in open(sys.argv[1], encoding='utf-8'):
        m = re.match(r'(\S+\.nbbank): (\d+) motions, (\d+) frames, .*?; [\d.]+ MB, ([\d.]+) bytes a frame, loaded in '
                     r'([\d.]+) ms; (\d+) frames \(([\d.]+) %\) take a joint .*?farthest ([\d.]+) degrees; '
                     r'frames as in the file: (\w+), features the same on a second load: (\w+)', line)
        if m:
            current = m.group(1).split('/')[-1][:-7]
            frames = int(m.group(3))
            banks.append(dict(style=current, frames=frames, bytes=float(m.group(4)),
                              micro=float(m.group(5)) * 1000.0 / frames, past=float(m.group(7)), most=float(m.group(8)),
                              rounds=m.group(9) == 'yes', steady=m.group(10) == 'yes'))
            continue
        if line.startswith('  past 5 degrees:'):
            joints[current] = line.split(':', 1)[1].strip()
            continue
        m = re.match(r'\s+(\S+)\s+([\d.]+) s, stands left\s+(\d+) %, right\s+(\d+) %, both\s+(\d+) %, neither\s+(\d+) %, '
                     r'sets down ([\d.]+) and ([\d.]+) a second', line)
        if m:
            motions.append(dict(name=m.group(1), left=int(m.group(3)), right=int(m.group(4)), both=int(m.group(5)),
                                neither=int(m.group(6)), down=(float(m.group(7)), float(m.group(8)))))
    if not banks:
        sys.exit('no banks in %s' % sys.argv[1])

    def show(name, held, text):
        print('%s %s: %s' % (name, 'held' if held else 'MISSED', text))

    show('B1', all(b['rounds'] for b in banks), '%d of %d banks give every frame back to the bit' % (
        sum(b['rounds'] for b in banks), len(banks)))
    show('B2', all(b['steady'] for b in banks), '%d of %d banks work out the same features on a second load' % (
        sum(b['steady'] for b in banks), len(banks)))
    most_bytes = max(b['bytes'] for b in banks)
    most_micro = max(b['micro'] for b in banks)
    show('B3', most_bytes <= BYTES_PER_FRAME and most_micro <= MICROSECONDS_PER_FRAME,
         'at most %.0f bytes a frame (allowed %d), at most %.2f microseconds a frame to load (allowed %.1f)' % (
             most_bytes, BYTES_PER_FRAME, most_micro, MICROSECONDS_PER_FRAME))
    misses = []
    for m in motions:
        kind = m['name'].rsplit('_', 1)[1]
        if kind == 'ID':
            if m['both'] < 90:
                misses.append('%s both stand in %d %%' % (m['name'], m['both']))
            continue
        why = []
        if not (25 <= m['left'] <= 90 and 25 <= m['right'] <= 90):
            why.append('stands %d and %d %%' % (m['left'], m['right']))
        if not all(0.3 <= d <= 2.0 for d in m['down']):
            why.append('sets down %.2f and %.2f a second' % m['down'])
        if kind in ('FW', 'BW', 'SW') and m['neither'] > 5:
            why.append('neither stands in %d %%' % m['neither'])
        if why:
            misses.append('%s %s' % (m['name'], ', '.join(why)))
    show('B4', len(misses) <= MISSES_ALLOWED, '%d of %d motions miss (allowed %d)%s' % (
        len(misses), len(motions), MISSES_ALLOWED, ''.join('\n    ' + x for x in misses)))
    print('B5 measured: frames that take a joint more than 5 degrees past its limits, by style:')
    for b in sorted(banks, key=lambda b: -b['past']):
        print('    %-15s %5.1f %%, the farthest %5.1f degrees; %s' % (
            b['style'], b['past'], b['most'], joints.get(b['style'], '')))
    print('    all fresh frames together: %.1f %%' % (
        sum(b['past'] * b['frames'] for b in banks) / sum(b['frames'] for b in banks)))


if __name__ == '__main__':
    main()
