# eval214.py old new stances [stances...] -- group [group...]: the rule of round 214, docs/Regeln/RULE214.txt, for knees
# that bend more slowly before a change of the way that is about as large as the speed, on two states measured as for
# eval208.py: check202.sh on the groups of stances, and check170.sh, check177.sh, check186.sh, check192.sh,
# check195.sh and check200.sh on the groups at four nudges. Of the runs of all courses at a walk (twice192.py): Z1 the
# pelvis gets more than 20 mm below the steady walk on at most half as many as before, Z2 of those of stop-and-go on at
# most a quarter as many. The guards are the lines of eval208.py as they are, its Z1 and Z2 for the soles and the
# stances named S6 here.
import contextlib, io, json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W


def courses(state, groups):
    rows = []
    for g in groups:
        rows += json.load(open(os.path.join(W, 'res', state, 'twice192.%s.json' % g)))
    return rows


def main():
    cut = sys.argv.index('--')
    old, new, groups = sys.argv[1], sys.argv[2], sys.argv[cut + 1:]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-108s %s' % (name, text, 'held' if passed else 'MISSED'))

    a, b = courses(old, groups), courses(new, groups)
    key = lambda r: (r['set'], r['course'], r['moment'], r['nudge'])
    assert [key(r) for r in a] == [key(r) for r in b]
    x, y = sum(r['under'] > 20.0 for r in a), sum(r['under'] > 20.0 for r in b)
    line('Z1', 'of %d runs of all courses at a walk the pelvis gets more than 20 mm below the steady walk on %d, old %d, at '
         'most half; %.1f mm at most, old %.1f' % (len(b), y, x, max(r['under'] for r in b), max(r['under'] for r in a)),
         2 * y <= x)
    p, q = [r for r in a if r['course'] == 'stopgo'], [r for r in b if r['course'] == 'stopgo']
    x, y = sum(r['under'] > 20.0 for r in p), sum(r['under'] > 20.0 for r in q)
    line('Z2', 'of %d runs of stop-and-go on %d, old %d, at most a quarter; %.1f mm at most, old %.1f' % (
        len(q), y, x, max(r['under'] for r in q), max(r['under'] for r in p)), 4 * y <= x)
    # eval208.py runs as it is read: take its text without the call at its end
    path = os.path.join(M, 'eval208.py')
    text = open(path).read().rstrip()
    assert text.endswith('\nmain()')
    guards = {'__file__': path, '__name__': 'eval208'}
    exec(compile(text[:-len('main()')], path, 'exec'), guards)
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        guards['main']()
    for row in out.getvalue().rstrip('\n').split('\n')[:-1]:
        if row.startswith('Z1 ') or row.startswith('Z2 '):
            row = 'S6 ' + row[3:]
        ok = ok and not row.endswith('MISSED')
        print(row)
    print('all held' if ok else 'NOT all held')


if __name__ == '__main__':
    main()
