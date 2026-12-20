"""arms_steps.py a.txt [b.txt]: the lines M of arms_steps summed, see arms_steps.c: the motions and frames, how far the
hands lie from the recorded ones, in how many frames a hand goes more than 20 and 50 mm farther than recorded from one
frame to the next and the most, the steps of a hand that pass 100 mm and did not in the recording, the arms turned and
still in a bone, and the time. With two files, two builds or two sets of constants over the same motions, both and
then every motion in which they differ."""
import sys


def read(path):
    rows = {}
    for line in open(path):
        t = line.split()
        if t and t[0] == 'M':
            rows[t[1]] = dict(frames=int(t[2]), off=float(t[4]), offmost=float(t[5]), steps20=int(t[7]), steps50=int(t[9]),
                              most=float(t[11]), at=int(t[13]), new100=int(t[17]), longer=float(t[19]), turned=int(t[25]),
                              stillin=int(t[27]), sum=float(t[29]), mostturn=float(t[31]), seconds=float(t[33]))
    return rows


def total(tag, rows):
    frames = sum(r['frames'] for r in rows.values())
    print('%s: %d motions, %d frames; hands off the recording %.2f mm mean, %.0f mm most; a hand goes >20 mm beyond the '
          'recording in %d frames, >50 mm in %d, most %.1f mm; new steps over 100 mm %d; arms turned %d, still in %d, sum '
          'of turns %.0f rad, most %.3f; %.0f s' % (
              tag, len(rows), frames, 1000 * sum(r['off'] * r['frames'] for r in rows.values()) / frames,
              1000 * max(r['offmost'] for r in rows.values()), sum(r['steps20'] for r in rows.values()),
              sum(r['steps50'] for r in rows.values()), 1000 * max(r['most'] for r in rows.values()),
              sum(r['new100'] for r in rows.values()), sum(r['turned'] for r in rows.values()),
              sum(r['stillin'] for r in rows.values()), sum(r['sum'] for r in rows.values()),
              max(r['mostturn'] for r in rows.values()), sum(r['seconds'] for r in rows.values())))


A = read(sys.argv[1])
total('a', A)
if len(sys.argv) > 2:
    B = read(sys.argv[2])
    total('b', B)
    if set(A) != set(B):
        sys.exit('the two files are not of the same motions')
    differ = [n for n in sorted(A) if any(A[n][k] != B[n][k] for k in A[n] if k != 'seconds')]
    print('%d motions differ' % len(differ))
    for n in differ:
        a, b = A[n], B[n]
        print('   %-30s >20 mm %3d -> %3d, >50 mm %2d -> %2d, most %5.1f -> %5.1f mm (frame %d -> %d), over 100 mm %d -> %d, '
              'off %.2f -> %.2f mm, still in %d -> %d' % (
                  n, a['steps20'], b['steps20'], a['steps50'], b['steps50'], 1000 * a['most'], 1000 * b['most'], a['at'],
                  b['at'], a['new100'], b['new100'], 1000 * a['off'], 1000 * b['off'], a['stillin'], b['stillin']))
else:
    for n in sorted(A, key=lambda n: -A[n]['most'])[:10]:
        print('   %-30s most %5.1f mm at frame %d, >50 mm in %d frames' % (n, 1000 * A[n]['most'], A[n]['at'], A[n]['steps50']))
