"""elbow_copy.py copy_dir: a measuring copy of the conversion, nothing of the repo changes. copy_dir holds copies of
tools/protomotions (*.py, *.xml) and tools/mannequin (*.py, *.json) under tools/. Adds export_motion.elbows_within and
calls it before arms_out in export_motion.export and export_bank.one. Switched from the environment:
  NB_ELBOWS unset: nothing changes, the copy writes the data of the repo byte for byte;
  NB_ELBOWS=clamp: an elbow stretched past its limit, 5 degrees past straight, turns back to it, alone;
  NB_ELBOWS=aim:   and the upper arm turns about the shoulder by the shortest way that puts the wrist back on the line
                   from the shoulder to where it was, no farther past the limits of the shoulder than it lay;
  NB_NO_ARMS_OUT=1: export_bank.one leaves out arms_out, the recording as it comes onto the figure, for bank_from.py.
elbow_within.sh runs it. python3 -I, no packages. 21 December 2026, see "Überstreckte Ellbogen" in docs/Roadmap.md."""
import os
import sys

root = sys.argv[1]


def edit(name, pairs):
    path = os.path.join(root, 'tools', 'protomotions', name)
    text = open(path, encoding='utf-8', newline='').read()
    for old, new in pairs:
        assert text.count(old) == 1, (name, old[:60], text.count(old))
        text = text.replace(old, new)
    open(path, 'w', encoding='utf-8', newline='\n').write(text)


FUNCTION = '''def elbows_within(frames, bones):
    """Measuring copy. Turns back the elbows of the frames of make_clip.retarget, one motion, that stretch past their
    limit, 5 degrees past straight, in place, to that limit. With NB_ELBOWS=clamp the elbow alone turns; with aim the
    upper arm also turns about the shoulder by the shortest way that puts the wrist back on the line from the shoulder
    to where it was, no farther past the limits of the shoulder than it lay, as the library measures them. Returns per
    elbow turned its keyframe, its bone and the angle in radians."""
    mode = os.environ.get('NB_ELBOWS', '')
    if not mode or not frames:
        return []
    limit = float(np.radians(-5.0))
    identity = np.array([0.0, 0.0, 0.0, 1.0])

    def rx(angle):
        return np.array([np.sin(0.5 * angle), 0.0, 0.0, np.cos(0.5 * angle)])
    sign = {}
    for bone in (8, 11):
        pose = [identity] * 19
        pose[bone] = rx(0.5)
        sign[bone] = 1.0 if joints_past(pose)[bone].max() <= 0.0 else -1.0
    turned = []
    for k, f in enumerate(frames):
        for bone, upper, hand in ((8, 7, 9), (11, 10, 12)):
            r = np.array(f['rotations'][bone], dtype=float)
            theta = 2.0 * np.arctan2(r[0], r[3])
            flex = sign[bone] * ((theta + np.pi) % (2.0 * np.pi) - np.pi)
            if flex >= limit - 1e-5:
                continue
            rot = list(f['rotations'])
            clamp = list(rot)
            clamp[bone] = mc.unit(mc.qmul(r, rx(sign[bone] * (limit - flex))))
            if mode == 'aim':
                p0, q0 = mc.pose(bones, rot, f['root_p'], f['root_q'])
                p1, _ = mc.pose(bones, clamp, f['root_p'], f['root_q'])
                a = mc.arc(p1[hand] - p0[upper], p0[hand] - p0[upper])
                half = np.arctan2(np.linalg.norm(a[:3]), a[3])
                axis = a[:3] / max(np.linalg.norm(a[:3]), 1e-12)
                local = np.array(rot[upper], dtype=float)
                parent = mc.qmul(q0[upper], mc.qconj(local))

                def turn(share):
                    about = np.append(axis * np.sin(share * half), np.cos(share * half))
                    return mc.unit(mc.qmul(mc.qconj(parent), mc.qmul(about, q0[upper])))

                def past(rotation):
                    pose = list(clamp)
                    pose[upper] = rotation
                    return float(joints_past(pose)[upper].max())
                most = max(0.0, past(local)) + 1e-5
                share = 1.0
                if past(turn(1.0)) > most:
                    low, high = 0.0, 1.0
                    for _ in range(24):
                        share = 0.5 * (low + high)
                        low, high = (share, high) if past(turn(share)) <= most else (low, share)
                    share = low
                f['rotations'][upper] = turn(share)
            f['rotations'][bone] = clamp[bone]
            turned.append((k, bone, limit - flex))
    return turned


'''
edit('export_motion.py', [
    ('def hands_flat(frames, bones, support=None):', FUNCTION + 'def hands_flat(frames, bones, support=None):'),
    ('    legs_out(frames, stands(frames, bones))\n    arms_out(frames)\n',
     '    legs_out(frames, stands(frames, bones))\n    elbows_within(frames, bones)\n    arms_out(frames)\n'),
])
edit('export_bank.py', [
    ('        em.legs_out(frames, stands(frames, bones))\n        em.arms_out(frames)\n',
     '        em.legs_out(frames, stands(frames, bones))\n        em.elbows_within(frames, bones)\n'
     "        if not os.environ.get('NB_NO_ARMS_OUT'):\n            em.arms_out(frames)\n"),
])
print('patched')
