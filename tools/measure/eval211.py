# eval211.py old new stances [stances...] -- group [group...]: the rule of round 211, docs/Regeln/RULE211.txt, for the
# clearance of a swinging foot that grows while the foot is on its way, on two states measured as for eval208.py:
# check202.sh on the groups of stances, and check170.sh, check177.sh, check186.sh, check192.sh, check195.sh and
# check200.sh on the groups at four nudges. Z1 on the courses other than the circles the feet are in each other in no
# more than 0.6 of the updates they were, Z2 on the four circles in no more than 0.75, Z3 on the other courses a foot
# and a shin in no more than 0.8. The guards are the lines of eval208.py, its Z1 and Z2 for the soles and the stances
# named S6 here, with one cost the rule names: a single start turned about, start180, may slide 3 mm farther, not 0.5.
import contextlib, io, json, os, sys

M = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, M)
from where129 import W


def share(state, groups, k, keep):
    rows = []
    for g in groups:
        rows += [r for r in json.load(open(os.path.join(W, 'res', state, 'feet195.%s.json' % g))) if keep(r)]
    return 100.0 * sum(r[k] for r in rows) / max(sum(r['updates'] for r in rows), 1)


def main():
    cut = sys.argv.index('--')
    old, new, groups = sys.argv[1], sys.argv[2], sys.argv[cut + 1:]
    ok = True
    circle = lambda r: r['course'].startswith('circle')
    rest = lambda r: not circle(r)
    for name, k, what, keep, where, part in (('Z1', 'ff', 'the feet', rest, 'on the other courses', 0.6),
                                             ('Z2', 'ff', 'the feet', circle, 'on the four circles', 0.75),
                                             ('Z3', 'fs', 'a foot and a shin', rest, 'on the other courses', 0.8)):
        x, y = share(old, groups, k, keep), share(new, groups, k, keep)
        passed = y <= part * x
        ok = ok and passed
        text = '%s %s are in each other in %.2f %% of the updates, old %.2f %%, at most %.2f of that, %.2f %%' % (
            where, what, y, x, part, part * x)
        print('%-3s %-108s %s' % (name, text, 'held' if passed else 'MISSED'))
    # eval208.py runs as it is read: take its text without the call at its end
    path = os.path.join(M, 'eval208.py')
    text = open(path).read().rstrip()
    assert text.endswith('\nmain()')
    guards = {'__file__': path, '__name__': 'eval208'}
    exec(compile(text[:-len('main()')], path, 'exec'), guards)
    guards['ROOM']['start180'] = 3.0
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        guards['main']()
    for line in out.getvalue().rstrip('\n').split('\n')[:-1]:
        if line.startswith('Z1 ') or line.startswith('Z2 '):
            line = 'S6 ' + line[3:]
        ok = ok and not line.endswith('MISSED')
        print(line)
    print('all held' if ok else 'NOT all held')


if __name__ == '__main__':
    main()
