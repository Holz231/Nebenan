"""bvh.py: reads a BVH motion file, its skeleton and its frames. Reads the file only, runs nothing from it."""
import math


class Bvh:
    """The joints of a BVH file in the order of the file: names, parents, offsets from the parent, the channels of each
    and where they begin in a frame, and the frames as rows of numbers"""

    def __init__(self, path):
        words = open(path, encoding='ascii', errors='replace').read().split()
        self.names, self.parent, self.offset, self.channels, self.first = [], [], [], [], []
        stack, at, width, ends = [], 0, 0, 0
        if words[0] != 'HIERARCHY':
            raise ValueError('not a BVH file')
        at = 1
        while words[at] != 'MOTION':
            word = words[at]
            if word in ('ROOT', 'JOINT'):
                self.names.append(words[at + 1])
                self.parent.append(stack[-1] if stack else -1)
                self.offset.append((0.0, 0.0, 0.0))
                self.channels.append([])
                self.first.append(width)
                at += 2
            elif word == 'End':
                # an end site has an offset and no channels
                self.names.append('%s end' % self.names[stack[-1]])
                self.parent.append(stack[-1])
                self.offset.append((0.0, 0.0, 0.0))
                self.channels.append([])
                self.first.append(width)
                ends += 1
                at += 2
            elif word == '{':
                stack.append(len(self.names) - 1)
                at += 1
            elif word == '}':
                stack.pop()
                at += 1
            elif word == 'OFFSET':
                self.offset[stack[-1]] = tuple(float(w) for w in words[at + 1:at + 4])
                at += 4
            elif word == 'CHANNELS':
                count = int(words[at + 1])
                self.channels[stack[-1]] = words[at + 2:at + 2 + count]
                width += count
                at += 2 + count
            else:
                raise ValueError('unexpected %r in the hierarchy' % word)
        if words[at + 1] != 'Frames:' or words[at + 3] != 'Frame' or words[at + 4] != 'Time:':
            raise ValueError('no frame count and frame time after MOTION')
        count = int(words[at + 2])
        self.frame_time = float(words[at + 5])
        numbers = [float(w) for w in words[at + 6:]]
        if width == 0 or len(numbers) != count * width or not all(math.isfinite(n) for n in numbers):
            raise ValueError('the frames do not fit the channels')
        self.frames = [numbers[i * width:(i + 1) * width] for i in range(count)]
