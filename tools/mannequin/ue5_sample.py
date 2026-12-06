"""ue5_sample.py [--idle] out.glb [facing]: a small glTF binary to try make_clip.py with, no asset of anyone: a skeleton
with the joint names of the mannequin of Unreal Engine 5 (pelvis, spine_01 to spine_05, neck_01, neck_02, head,
clavicle, upperarm, lowerarm, hand, thigh, calf, foot, ball), bound with the arms down by its sides, that walks 2.5
cycles ahead at 1 m/s: each foot stands still on the ground for 0.6 of a cycle and swings ahead for the rest, 8 cm up,
its leg reaching for it with the knee ahead, and the arms swing against the legs. It faces +z, or with facing that many
degrees to the left of it, as a file may that another tool wrote. Lengths in centimeters, to show that the unit does not
matter. With --idle it stands instead and sways for two seconds: its spine leans 3 degrees to each side and its arms
swing a little, the feet stay where they are. Run with python3 -I, needs numpy."""
import json
import struct
import sys

import numpy as np

CYCLE, SPEED, CYCLES, RATE, STANCE, LIFT, DOWN = 1.0, 1.0, 2.5, 30, 0.6, 8.0, 6.0
THIGH, CALF = 44.0, 42.0


def qaxis(axis, angle):
    axis = np.array(axis, float)
    return np.append(np.sin(0.5 * angle) * axis / np.linalg.norm(axis), np.cos(0.5 * angle))


def main():
    idle = '--idle' in sys.argv
    sys.argv = [a for a in sys.argv if a != '--idle']
    if len(sys.argv) not in (2, 3):
        sys.exit('ue5_sample.py [--idle] out.glb [facing]')
    facing = np.radians(float(sys.argv[2])) if len(sys.argv) == 3 else 0.0
    # name, parent, where it is from its parent in centimeters: x to the left, y up, z ahead
    joints = [('root', None, (0, 0, 0)), ('pelvis', 'root', (0, 96, 0)), ('spine_01', 'pelvis', (0, 6, 0)),
              ('spine_02', 'spine_01', (0, 8, 0)), ('spine_03', 'spine_02', (0, 9, 0)), ('spine_04', 'spine_03', (0, 9, 0)),
              ('spine_05', 'spine_04', (0, 9, 0)), ('neck_01', 'spine_05', (0, 12, 0)), ('neck_02', 'neck_01', (0, 5, 0)),
              ('head', 'neck_02', (0, 6, 0))]
    for side, sign in (('l', 1.0), ('r', -1.0)):
        joints += [('clavicle_' + side, 'spine_05', (sign * 3, 8, 0)),
                   ('upperarm_' + side, 'clavicle_' + side, (sign * 15, 0, 0)),
                   ('lowerarm_' + side, 'upperarm_' + side, (sign * 12, -25, 0)),
                   ('hand_' + side, 'lowerarm_' + side, (sign * 10, -24, 0)),
                   ('thigh_' + side, 'pelvis', (sign * 9, -3, 0)), ('calf_' + side, 'thigh_' + side, (0, -THIGH, 0)),
                   ('foot_' + side, 'calf_' + side, (0, -CALF, 0)), ('ball_' + side, 'foot_' + side, (0, -6, 14))]
    index = {name: i for i, (name, _, _) in enumerate(joints)}
    nodes = [{'name': name, 'translation': list(map(float, at))} for name, _, at in joints]
    for name, parent, _ in joints:
        if parent is not None:
            nodes[index[parent]].setdefault('children', []).append(index[name])
    nodes[0]['rotation'] = list(map(float, qaxis((0, 1, 0), facing)))

    times = np.arange(int(round((2.0 if idle else CYCLES * CYCLE) * RATE)) + 1) / RATE
    phase = 2.0 * np.pi * times / (2.0 if idle else CYCLE)
    tracks = []
    if idle:
        lean = np.radians(3.0) * np.sin(phase)
        tracks.append(('spine_03', 'rotation', np.array([qaxis((0, 0, 1), a) for a in lean])))
        for side in ('l', 'r'):
            tracks.append(('upperarm_' + side, 'rotation', np.array([qaxis((1, 0, 0), 2.0 * a) for a in lean])))
    # the root goes ahead where it faces, in its parent, which is the scene
    ahead = np.array([np.sin(facing), 0.0, np.cos(facing)])
    walks = [] if idle else [('l', 0.0), ('r', 0.5)]
    if not idle:
        tracks.append(('root', 'translation', np.outer(100.0 * SPEED * times, ahead)))
        # the pelvis that much lower than bound, so a leg reaches its foot at both ends of its stance
        tracks.append(('pelvis', 'translation', np.tile([0.0, 96.0 - DOWN, 0.0], (len(times), 1))))
    reach = 0.5 * STANCE * 100.0 * SPEED * CYCLE
    height = 96.0 - DOWN - 3.0 - (96.0 - 3.0 - THIGH - CALF)
    for side, shift in walks:
        thighs, calves, feet = [], [], []
        for t in times:
            u = (t / CYCLE + shift) % 1.0
            if u < STANCE:
                z, up = reach * (1.0 - 2.0 * u / STANCE), 0.0
            else:
                s = (u - STANCE) / (1.0 - STANCE)
                z, up = reach * (2.0 * s * s * (3.0 - 2.0 * s) - 1.0), LIFT * np.sin(np.pi * s) ** 2
            # the leg in the plane of y and z, the knee ahead: about +x a bone that hangs along -y goes back
            far = np.hypot(height - up, z)
            thigh = np.arctan2(z, height - up) + np.arccos((THIGH ** 2 + far ** 2 - CALF ** 2) / (2.0 * THIGH * far))
            knee = np.pi - np.arccos((THIGH ** 2 + CALF ** 2 - far ** 2) / (2.0 * THIGH * CALF))
            thighs.append(qaxis((1, 0, 0), -thigh))
            calves.append(qaxis((1, 0, 0), knee))
            feet.append(qaxis((1, 0, 0), thigh - knee))
        tracks += [('thigh_' + side, 'rotation', np.array(thighs)), ('calf_' + side, 'rotation', np.array(calves)),
                   ('foot_' + side, 'rotation', np.array(feet))]
        swing = np.radians(15.0) * np.sin(phase + 2.0 * np.pi * shift)
        tracks.append(('upperarm_' + side, 'rotation', np.array([qaxis((1, 0, 0), a) for a in swing])))
    blob, views, accessors, samplers, channels = b'', [], [], [], []

    def accessor(values, kind):
        nonlocal blob
        data = np.asarray(values, '<f4').tobytes()
        views.append({'buffer': 0, 'byteOffset': len(blob), 'byteLength': len(data)})
        accessors.append({'bufferView': len(views) - 1, 'componentType': 5126, 'count': len(values), 'type': kind})
        blob += data
        return len(accessors) - 1

    clock = accessor(times.reshape(-1, 1), 'SCALAR')
    for name, path, values in tracks:
        samplers.append({'input': clock, 'output': accessor(values, 'VEC3' if path == 'translation' else 'VEC4')})
        channels.append({'sampler': len(samplers) - 1, 'target': {'node': index[name], 'path': path}})
    js = {'asset': {'version': '2.0', 'generator': 'tools/mannequin/ue5_sample.py'}, 'scene': 0, 'scenes': [{'nodes': [0]}],
          'nodes': nodes, 'buffers': [{'byteLength': len(blob)}], 'bufferViews': views, 'accessors': accessors,
          'animations': [{'name': 'idle' if idle else 'walk', 'samplers': samplers, 'channels': channels}]}
    text = json.dumps(js).encode('utf-8')
    text += b' ' * (-len(text) % 4)
    blob += b'\0' * (-len(blob) % 4)
    size = 12 + 8 + len(text) + 8 + len(blob)
    with open(sys.argv[1], 'wb') as out:
        out.write(struct.pack('<4sII', b'glTF', 2, size))
        out.write(struct.pack('<I4s', len(text), b'JSON') + text)
        out.write(struct.pack('<I4s', len(blob), b'BIN\0') + blob)
    print('%s: %d joints, %d keyframes, %.2f s' % (sys.argv[1], len(joints), len(times), times[-1]))


if __name__ == '__main__':
    main()
