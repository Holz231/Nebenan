# eval213.py old new stances...: the rule of round 213, docs/Regeln/RULE213.txt, for the step that brings a foot to its
# place once more after stopping into a stance of its own, on the tables of check202.sh for two states. Z1 at rest in
# the end no foot stands more than 10 mm from where the clip has it, Z2 no knee more than 10 mm from it. S1 shins and
# pelvis jolt and the pelvis gets lower starting to walk no more than before (by 1 mm at most, in the mean by 0.2), S2
# no sole more than 5 mm below the ground, S3 at rest at most 0.7 s later and in the mean at most 0.2 s, S4 a foot
# slides in all over the run at most 50 mm more in a run and 2 mm more in the mean, S5 the figure of the library beside
# it moves to the bit as before.
import json, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from where129 import W


def runs(state, stances):
    rows = []
    for g in stances:
        rows += [json.loads(l) for l in open(os.path.join(W, 'res', state, 'stance202.%s.jsonl' % g))]
    return rows


def main():
    old, new, stances = sys.argv[1], sys.argv[2], sys.argv[3:]
    a, b = runs(old, stances), runs(new, stances)
    assert [(r['stance'], r['walk']) for r in a] == [(r['stance'], r['walk']) for r in b]
    ok = True

    def line(name, text, passed):
        nonlocal ok
        ok = ok and passed
        print('%-3s %-108s %s' % (name, text, 'held' if passed else 'MISSED'))

    most = lambda rows, k: max(r[k] for r in rows)
    mean = lambda rows, k: sum(r[k] for r in rows) / len(rows)
    count = lambda rows, k, limit: sum(r[k] > limit for r in rows)
    line('Z1', 'of %d runs a foot stands more than 10 mm from its place in the end on %d, old %d, on none; %.1f mm at most, '
         'old %.1f' % (len(b), count(b, 'rest', 10.0), count(a, 'rest', 10.0), most(b, 'rest'), most(a, 'rest')),
         count(b, 'rest', 10.0) == 0)
    line('Z2', 'a knee stands more than 10 mm from where the clip has it on %d, old %d, on none; %.1f mm at most, old %.1f' % (
        count(b, 'knee', 10.0), count(a, 'knee', 10.0), most(b, 'knee'), most(a, 'knee')), count(b, 'knee', 10.0) == 0)
    for k, what in (('shinJolt', 'a shin jolts'), ('pelvisJolt', 'the pelvis jolts'),
                    ('startDip', 'starting to walk the pelvis gets lower')):
        line('S1', '%s %.1f mm at most, old %.1f, at most 1 more; %.2f in the mean, old %.2f, at most 0.2 more' % (
            what, most(b, k), most(a, k), mean(b, k), mean(a, k)),
            most(b, k) <= most(a, k) + 1.0 and mean(b, k) <= mean(a, k) + 0.2)
    line('S2', 'a sole gets more than 5 mm below the ground on %d, old %d, on none' % (count(b, 'under', 5.0),
                                                                                    count(a, 'under', 5.0)),
         count(b, 'under', 5.0) == 0)
    later = max(q['restTime'] - p['restTime'] for p, q in zip(a, b))
    line('S3', 'at rest at most %.2f s later, at most 0.7 s; in the mean after %.2f s, old %.2f, at most 0.2 s later' % (
        later, mean(b, 'restTime'), mean(a, 'restTime')), later <= 0.7 and mean(b, 'restTime') <= mean(a, 'restTime') + 0.2)
    more = max(q['slide'] - p['slide'] for p, q in zip(a, b))
    line('S4', 'a foot slides at most %.1f mm more in a run, at most 50; %.1f mm in the mean, old %.1f, at most 2 more' % (
        more, mean(b, 'slide'), mean(a, 'slide')), more <= 50.0 and mean(b, 'slide') <= mean(a, 'slide') + 2.0)
    keys = [k for k in a[0] if k.endswith('Ref')]
    same = all(p[k] == q[k] for p, q in zip(a, b) for k in keys)
    line('S5', 'the figure of the library beside it moves as before in all %d of its measures: %s' % (
        len(keys), 'yes' if same else 'no'), same)
    print('all held' if ok else 'NOT all held')


main()
