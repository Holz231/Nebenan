"""eval205.py old new group: the rule of round 205, docs/Regeln/RULE205.txt, for which foot lifts first out of a stance
whose feet stand one behind the other, on two states that check202.sh has measured on a group. Z1 starting to walk the
pelvis gets little lower than that of the library and than the clip stands, and half as low as in the old state on
average, S2 nor walking on, S3 walking on both feet step as far, where the figure of the library does, S4 pelvis and
shins jolt no more than in the old state, S5 at rest in the end the feet stand and point as the clip has them and the
knees are where it has them, S6 it comes to rest about as soon as the figure of the library, S7 the soles get no
deeper below the ground than in the old state. Run without -I."""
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

    dip, dipOld = (sum(max(r['startDip'], 0.0) for r in rows) / len(rows) for rows in (new, old))
    check('Z1', max(r['startDip'] for r in new) <= 15.0 and dip <= 0.5 * dipOld,
          'start dip most %.1f (15), old %.1f; mean of what is lower %.2f, old %.2f, half of that at most' % (
              max(r['startDip'] for r in new), max(r['startDip'] for r in old), dip, dipOld))
    check('S2', most(new, 'walkDip') <= 5.0, 'walk dip most %.1f (5), old %.1f' % (most(new, 'walkDip'), most(old, 'walkDip')))
    even, evenOld = ([r for r in rows if abs(r['skewRef']) <= 5.0] for rows in (new, old))
    check('S3', most(even, 'skew') <= 25.0, 'skew most %.1f (25) on the %d runs where the library steps evenly, old %.1f' % (
        most(even, 'skew'), len(even), most(evenOld, 'skew')))
    check('S4', most(new, 'pelvisJolt') <= 20.0 and most(new, 'shinJolt') <= most(old, 'shinJolt') + 3.0 and
          mean(new, 'shinJolt') <= mean(old, 'shinJolt') + 2.0,
          'pelvis jolt most %.1f (20), shin jolt most %.1f, old %.1f + 3, mean %.1f, old %.1f + 2; library %.1f, %.1f' % (
              most(new, 'pelvisJolt'), most(new, 'shinJolt'), most(old, 'shinJolt'), mean(new, 'shinJolt'),
              mean(old, 'shinJolt'), most(new, 'pelvisJoltRef'), most(new, 'shinJoltRef')))
    near = [r for r in new if r['rest'] <= 5.0]
    check('S5', most(new, 'turn') <= 5.0 and most(new, 'rest') <= 46.0 and most(near, 'knee') <= 5.0,
          'turned most %.1f deg (5), off its place most %.1f mm (46), knee most %.1f mm (5) on the %d runs within 5 mm'
          % (most(new, 'turn'), most(new, 'rest'), most(near, 'knee'), len(near)))
    check('S6', most(new, 'restTime') <= most(new, 'restTimeRef') + 0.5,
          'at rest after %.2f s at most (library %.2f + 0.5)' % (most(new, 'restTime'), most(new, 'restTimeRef')))
    check('S7', most(new, 'under') <= most(old, 'under') + 3.0 and mean(new, 'under') <= mean(old, 'under') + 1.0,
          'soles below the ground most %.1f mm, old %.1f + 3, mean %.1f, old %.1f + 1; library %.1f' % (
              most(new, 'under'), most(old, 'under'), mean(new, 'under'), mean(old, 'under'), most(new, 'underRef')))
    print('RULE205 %s on %s: %d runs' % ('holds' if all(checks) else 'FAILS', sys.argv[3], len(new)))
    return 0 if all(checks) else 1


sys.exit(main())
