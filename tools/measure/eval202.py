"""eval202.py old new group: the rule of round 202, docs/Regeln/RULE202.txt, for a steered humanoid whose idle clip
stands in another stance than its gait walks from, on two states that check202.sh has measured on a group. S1 starting
to walk the pelvis gets little lower than that of the library and than the clip stands, S2 nor walking on, S3 walking
on both feet step as far, S4 pelvis and shins jolt little, S5 at rest in the end the feet stand and point as the clip
has them and the knees are where it has them, S6 it comes to rest about as soon as the figure of the library, S7 none of
these is worse than in the old state on average. Run without -I."""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))


def load(state, group):
    return [json.loads(line) for line in open(os.path.join(HERE, 'out', 'res', state, 'stance202.%s.jsonl' % group))]


def mean(rows, key):
    return sum(abs(r[key]) for r in rows) / len(rows)


def most(rows, key):
    return max(abs(r[key]) for r in rows)


def main():
    old, new = load(sys.argv[1], sys.argv[3]), load(sys.argv[2], sys.argv[3])
    assert [(r['stance'], r['walk']) for r in old] == [(r['stance'], r['walk']) for r in new]
    checks = []

    def check(name, ok, text):
        checks.append(ok)
        print('%s %-4s %s' % ('ok  ' if ok else 'FAIL', name, text))

    dip, dipOld = mean(new, 'startDip'), mean(old, 'startDip')
    check('S1', most(new, 'startDip') <= 35.0 and dip <= 5.0 and dip <= 0.25 * dipOld,
          'start dip most %.1f (35) mean %.1f (5, a quarter of old %.1f)' % (most(new, 'startDip'), dip, dipOld))
    check('S2', most(new, 'walkDip') <= 5.0, 'walk dip most %.1f (5), old %.1f' % (most(new, 'walkDip'), most(old, 'walkDip')))
    check('S3', most(new, 'skew') <= 25.0, 'skew most %.1f (25), old %.1f' % (most(new, 'skew'), most(old, 'skew')))
    check('S4', most(new, 'pelvisJolt') <= 20.0 and most(new, 'shinJolt') <= 65.0 and mean(new, 'shinJolt') <= 35.0,
          'pelvis jolt most %.1f (20), shin jolt most %.1f (65) mean %.1f (35); old %.1f, %.1f, %.1f; library %.1f, %.1f'
          % (most(new, 'pelvisJolt'), most(new, 'shinJolt'), mean(new, 'shinJolt'), most(old, 'pelvisJolt'),
             most(old, 'shinJolt'), mean(old, 'shinJolt'), most(new, 'pelvisJoltRef'), most(new, 'shinJoltRef')))
    near = [r for r in new if r['rest'] <= 5.0]
    check('S5', most(new, 'turn') <= 5.0 and most(new, 'rest') <= 46.0 and most(near, 'knee') <= 5.0,
          'turned most %.1f deg (5), off its place most %.1f mm (46), knee most %.1f mm (5) on the %d runs within 5 mm'
          % (most(new, 'turn'), most(new, 'rest'), most(near, 'knee'), len(near)))
    check('S6', most(new, 'restTime') <= most(new, 'restTimeRef') + 0.5,
          'at rest after %.2f s at most (library %.2f + 0.5)' % (most(new, 'restTime'), most(new, 'restTimeRef')))
    worse = [k for k in ('startDip', 'walkDip', 'skew', 'pelvisJolt', 'shinJolt') if mean(new, k) > mean(old, k)]
    check('S7', not worse, 'means above old: %s' % (', '.join(worse) or 'none'))
    print('slide, not part of the rule: mean %.0f mm, old %.0f, library %.0f'
          % (mean(new, 'slide'), mean(old, 'slide'), mean(new, 'slideRef')))
    print('RULE202 %s on %s: %d runs' % ('holds' if all(checks) else 'FAILS', sys.argv[3], len(new)))
    return 0 if all(checks) else 1


sys.exit(main())
