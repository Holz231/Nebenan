"""eval206.py old new group: the rule of round 206, docs/Regeln/RULE206.txt, for the upper body of an idle clip of its own
that blends into the gait of the library while the figure walks, on two states that check202.sh has measured on a group
with UPPER. Z1 walking, hands and head are where the upper body of the library has them, S2 at rest in the end the
hands are back where the clip has them, S3 a hand changes its way from one update to the next little more than in the
old state, S4 what the legs and the pelvis do is the same as in the old state on every run. Run without -I."""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
LEGS = ('knee', 'startDip', 'walkDip', 'skew', 'stride', 'pelvisJolt', 'shinJolt', 'rest', 'turn', 'restTime', 'under')


def load(state, group):
    return [json.loads(line) for line in open(os.path.join(HERE, 'out', 'res', state, 'stance202.%s.jsonl' % group))]


def mean(rows, key):
    return sum(r[key] for r in rows) / len(rows)


def most(rows, key):
    return max(r[key] for r in rows)


def main():
    old, new = load(sys.argv[1], sys.argv[3]), load(sys.argv[2], sys.argv[3])
    assert [(r['stance'], r['walk']) for r in old] == [(r['stance'], r['walk']) for r in new]
    checks = []

    def check(name, ok, text):
        checks.append(ok)
        print('%s %-4s %s' % ('ok  ' if ok else 'FAIL', name, text))

    check('Z1', most(new, 'handOff') <= 2.0 and most(new, 'headOff') <= 2.0,
          'walking, hands most %.1f mm from the upper body of the library (2), old %.1f; head most %.1f (2), old %.1f' % (
              most(new, 'handOff'), most(old, 'handOff'), most(new, 'headOff'), most(old, 'headOff')))
    check('S2', most(new, 'handBack') <= 5.0, 'in the end the hands most %.1f mm from the clip (5), old %.1f' % (
        most(new, 'handBack'), most(old, 'handBack')))
    check('S3', most(new, 'handJolt') <= most(old, 'handJolt') + 3.0 and mean(new, 'handJolt') <= mean(old, 'handJolt') + 1.0,
          'hand jolt most %.1f, old %.1f + 3, mean %.2f, old %.2f + 1' % (
              most(new, 'handJolt'), most(old, 'handJolt'), mean(new, 'handJolt'), mean(old, 'handJolt')))
    differ = [(r['stance'], r['walk'], k) for r, q in zip(new, old) for k in LEGS if r[k] != q[k]]
    check('S4', len(differ) == 0, 'legs and pelvis differ from the old state in %d of %d values%s' % (
        len(differ), len(LEGS) * len(new), '' if len(differ) == 0 else ', first %s %s %s' % differ[0]))
    print('RULE206 %s on %s: %d runs' % ('holds' if all(checks) else 'FAILS', sys.argv[3], len(new)))
    return 0 if all(checks) else 1


if __name__ == '__main__':
    sys.exit(main())
