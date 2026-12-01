# eval212.py old new stances [stances...] -- group [group...]: the rule of round 212, docs/Regeln/RULE212.txt, for a
# swinging leg that lets go of a length and comes to its length by its knee, on two states measured as for
# eval208.py: check202.sh on the groups of stances, and check170.sh, check177.sh, check186.sh, check192.sh,
# check195.sh and check200.sh on the groups at four nudges. Of the runs out of a stance of its own in which the
# figure walks backward or diagonally backward, 110 degrees or more from ahead: Z1 a shin jolts more than 37 mm in no
# more than half as many as before, Z2 in their mean it jolts at least 3 mm less. Z3, with the price the rule names: of
# the other runs a shin jolts more than 37 mm in at most two more than before, and in none of them more than 8 mm more.
# The guards are the lines of eval208.py as they are, its Z1 and Z2 for the soles and the stances named S6 here.
import contextlib, io, json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W


def runs(state, stances):
    rows = []
    for g in stances:
        rows += [json.loads(l) for l in open(os.path.join(W, 'res', state, 'stance202.%s.jsonl' % g))]
    return rows


def main():
    cut = sys.argv.index('--')
    old, new, stances = sys.argv[1], sys.argv[2], sys.argv[3:cut]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-108s %s' % (name, text, 'held' if passed else 'MISSED'))

    a, b = runs(old, stances), runs(new, stances)
    assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
    back = lambda r: abs(float(r['walk'].split(':')[1])) >= 110.0
    p, q = [r for r in a if back(r)], [r for r in b if back(r)]
    x, y = sum(r['shinJolt'] > 37.0 for r in p), sum(r['shinJolt'] > 37.0 for r in q)
    line('Z1', 'of %d runs backward and diagonally backward a shin jolts more than 37 mm on %d, old %d, at most half; %.1f mm '
         'at most, old %.1f' % (len(q), y, x, max(r['shinJolt'] for r in q), max(r['shinJolt'] for r in p)), 2 * y <= x)
    x, y = sum(r['shinJolt'] for r in p) / len(p), sum(r['shinJolt'] for r in q) / len(q)
    line('Z2', 'in their mean it jolts %.1f mm, old %.1f mm, at least 3 mm less; with the idle clip of the library %.1f mm' % (
        y, x, sum(r['shinJoltRef'] for r in q) / len(q)), y <= x - 3.0)
    p, q = [r for r in a if not back(r)], [r for r in b if not back(r)]
    x, y = sum(r['shinJolt'] > 37.0 for r in p), sum(r['shinJolt'] > 37.0 for r in q)
    more = max(v['shinJolt'] - u['shinJolt'] for u, v in zip(p, q))
    line('Z3', 'of the %d other runs a shin jolts more than 37 mm on %d, old %d, at most two more; none more than 8 mm more, '
         '%.1f mm at most' % (len(q), y, x, more), y <= x + 2 and more <= 8.0)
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
