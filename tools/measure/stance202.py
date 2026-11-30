"""stance202.py variant [variant...] [set]: the runs of check202.sh of each variant side by side, what is worst and what
is typical of each measure, and per stance. Run without -I."""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
MEASURES = ('knee', 'startDip', 'walkDip', 'skew', 'stride', 'pelvisJolt', 'shinJolt', 'slide', 'rest', 'turn', 'restTime',
            'under')


def load(variant, group):
    path = os.path.join(HERE, 'out', 'res', variant, 'stance202.%s.jsonl' % group)
    return [json.loads(line) for line in open(path)]


def main():
    args = sys.argv[1:]
    group = 'dev'
    if args and not os.path.isdir(os.path.join(HERE, 'out', 'res', args[-1])):
        group = args.pop()
    runs = {v: load(v, group) for v in args}
    print('%-11s' % 'measure' + ''.join('%26s' % v for v in args))
    for m in MEASURES:
        row = '%-11s' % m
        for v in args:
            values = sorted(abs(r[m]) if m == 'skew' else r[m] for r in runs[v])
            row += '   mean %7.1f most %7.1f' % (sum(values) / len(values), values[-1])
        print(row)
    first = runs[args[0]]
    print('reference: stride %.3f pelvisJolt %.1f shinJolt %.1f slide %.1f restTime %.2f' % (
        max(r['strideRef'] for r in first), max(r['pelvisJoltRef'] for r in first), max(r['shinJoltRef'] for r in first),
        sum(r['slideRef'] for r in first) / len(first), max(r['restTimeRef'] for r in first)))
    if '-v' in os.environ.get('STANCE202', ''):
        for v in args:
            for r in runs[v]:
                print(v, r['stance'], r['walk'], ' '.join('%s %.1f' % (m, r[m]) for m in MEASURES + ('shinAt', 'shinJoltRef')))


main()
