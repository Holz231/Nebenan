"""amc_angles.py file.asf file.amc... [--bones=a,b] [--step=degrees]: the angles of bones of trials of CMU as their AMC
files have them, in degrees, for a joint the capture may have lost: per bone its degrees of freedom and the limits the
skeleton gives them, then per file and degree of freedom the range, the values at the start, at a quarter, half, three
quarters and the end, and every step between two frames of more than --step degrees (5) as frame:step, the frame
the step arrives in, counted from 1 as the file counts them. Without --bones the wrists and hands. Reads the files
only, runs nothing from them; python3 -I, no packages.

20 December 2026: 90.asf with 90_16, 90_17 and 90_18 and --bones=lwrist,rwrist --step=10 shows the left wrist of 90_17
at 162.0 degrees at the start, where the other two start at 7.1 and 1.1, and its steps of 12.4, 39.9, 74.5, 49.1, 19.1
and 15.7 degrees in the frames 421 to 426, after which it lies at 361 to 380. See "Linke Hand von 90_17" in
docs/Roadmap.md and export_motion.hands_round."""
import sys


def skeleton(path):
    """Per bone of an ASF file its degrees of freedom and their limits as text"""
    lines = open(path).read().split('\n')
    info, bone, k = {}, None, 0
    while k < len(lines):
        t = lines[k].split()
        if t[:1] == ['name']:
            bone = t[1]
            info[bone] = {'dof': [], 'limits': []}
        elif t[:1] == ['dof'] and bone:
            info[bone]['dof'] = t[1:]
        elif t[:1] == ['limits'] and bone:
            info[bone]['limits'].append(lines[k].split('limits', 1)[1].strip())
            for _ in range(len(info[bone]['dof']) - 1):
                k += 1
                info[bone]['limits'].append(lines[k].strip())
        k += 1
    return info


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    options = dict(a[2:].split('=', 1) for a in sys.argv[1:] if a.startswith('--') and '=' in a)
    if len(args) < 2:
        sys.exit('amc_angles.py file.asf file.amc... [--bones=a,b] [--step=degrees]')
    bones = options.get('bones', 'lwrist,lhand,rwrist,rhand').split(',')
    step = float(options.get('step', '5'))
    info = skeleton(args[0])
    for b in bones:
        if b not in info:
            sys.exit('%s: no bone %s' % (args[0], b))
        print('%-10s %s limits %s' % (b, ' '.join(info[b]['dof']), ' '.join(info[b]['limits'])))
    for path in args[1:]:
        values = {b: [] for b in bones}
        for line in open(path):
            t = line.split()
            if t and t[0] in values:
                values[t[0]].append([float(x) for x in t[1:]])
        print('%s: %d frames' % (path.replace('\\', '/').split('/')[-1], len(values[bones[0]])))
        for b in bones:
            for k, dof in enumerate(info[b]['dof']):
                col = [row[k] for row in values[b]]
                if not col:
                    continue
                n = len(col)
                steps = ['%d:%.1f' % (f + 1, col[f] - col[f - 1]) for f in range(1, n)
                         if abs(col[f] - col[f - 1]) > step]
                print('  %-10s %s: %7.1f to %7.1f; %7.1f %7.1f %7.1f %7.1f %7.1f; steps over %g: %s' % (
                    b, dof, min(col), max(col), col[0], col[n // 4], col[n // 2], col[3 * n // 4], col[-1], step,
                    ' '.join(steps[:24]) + (' ...' if len(steps) > 24 else '') if steps else 'none'))


if __name__ == '__main__':
    main()
