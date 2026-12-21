"""foot_deep.py dirA dirB: the runs of both, A now and B the measuring copy: the falls after a push, pushes, all falls,
catches and the mean error, the runs whose output differs at all, and those with more and fewer falls after a push, with
the exact two-sided sign test"""
import glob, math, os, re, sys

rows = {}
texts = {}
for v, root in zip('AB', sys.argv[1:3]):
    for path in glob.glob(os.path.join(root, '*.out')):
        text = open(path).read()
        if 'bones at the end' not in text:
            continue
        line = next(l for l in text.splitlines() if l.startswith('all '))
        get = lambda name: float(re.search(name + r' ([0-9.]+)', line).group(1))
        rows[(v, os.path.basename(path))] = dict(fpush=get('falls after a push'), pushes=get('pushes'), falls=get('falls'),
                                                 catches=get('catches'), error=get('error'))
        texts[(v, os.path.basename(path))] = text


def sign(more, fewer):
    n = more + fewer
    if n == 0:
        return 1.0
    k = min(more, fewer)
    # in whole numbers, divided at the end: 2.0 ** n and the sum as a float overflow past 1023 runs
    return min(1.0, 2 * sum(math.comb(n, i) for i in range(k + 1)) / 2 ** n)


both = sorted(r for v, r in rows if v == 'A' and ('B', r) in rows)
print('runs done in both: %d' % len(both))
for v in 'AB':
    s = {k: sum(rows[(v, r)][k] for r in both) for k in ('fpush', 'pushes', 'falls', 'catches', 'error')}
    print('%s: falls after a push %d of %d pushes (%.2f per 100), all falls %d, catches %d, mean error %.4f m' % (
        v, s['fpush'], s['pushes'], 100.0 * s['fpush'] / max(s['pushes'], 1), s['falls'], s['catches'], s['error'] / len(both)))
differ = [r for r in both if texts[('A', r)] != texts[('B', r)]]
print('runs whose output differs: %d of %d' % (len(differ), len(both)))
for key in ('fpush', 'falls', 'catches'):
    more = sum(1 for r in both if rows[('B', r)][key] > rows[('A', r)][key])
    fewer = sum(1 for r in both if rows[('B', r)][key] < rows[('A', r)][key])
    print('B against A, %s: more in %d runs, fewer in %d, p = %.3f' % (key, more, fewer, sign(more, fewer)))
