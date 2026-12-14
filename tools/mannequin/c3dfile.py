"""c3dfile.py: reads the 3D points of a C3D motion capture file, as Qualisys, Vicon and others write it. Reads the file
only, runs nothing from it. Needs numpy."""
import struct

import numpy as np


class C3d:
    """The points of a C3D file: their labels, the frames per second, and per frame where each point is, in the units
    and axes of the file (POINT:UNITS, mostly mm), NaN where the cameras did not see it. Only files written for Intel
    processors, as nearly all are today; integer and floating point data both."""

    def __init__(self, path):
        data = open(path, 'rb').read()
        if len(data) < 512 or data[1] != 0x50:
            raise ValueError('not a C3D file')
        start = (data[0] - 1) * 512
        if data[start + 3] != 84:
            raise ValueError('a C3D file for processor %d, only 84 (Intel) is read' % data[start + 3])
        count, analog, first, last = struct.unpack_from('<HHHH', data, 2)
        self.params = self._parameters(data, start)
        scale = float(self._get('POINT', 'SCALE', struct.unpack_from('<f', data, 12)[0]))
        self.rate = float(self._get('POINT', 'RATE', struct.unpack_from('<f', data, 20)[0]))
        self.units = str(self._get('POINT', 'UNITS', 'mm')).strip()
        used = int(self._get('POINT', 'USED', count))
        labels = list(self._get('POINT', 'LABELS', []))
        more = 2
        while len(labels) < used and ('POINT', 'LABELS%d' % more) in self.params:
            labels += list(self.params[('POINT', 'LABELS%d' % more)])
            more += 1
        self.labels = [str(label).strip() for label in labels[:used]]
        block = int(self._get('POINT', 'DATA_START', struct.unpack_from('<H', data, 16)[0]))
        frames = last - first + 1
        width = 4 if scale < 0.0 else 2
        row = width * (4 * used + analog)
        at = (block - 1) * 512
        if at + frames * row > len(data):
            raise ValueError('the file is shorter than its frames')
        kind = '<f4' if width == 4 else '<i2'
        raw = np.frombuffer(data, dtype=kind, count=frames * row // width, offset=at).reshape(frames, row // width)
        points = raw[:, :4 * used].reshape(frames, used, 4).astype(np.float64)
        if width == 2:
            points[:, :, :3] *= scale
        # the fourth word holds the residual and the cameras; a negative one marks a point no camera saw
        points[points[:, :, 3] < 0.0, :3] = np.nan
        self.points = points[:, :, :3]

    def _get(self, group, name, default):
        return self.params.get((group, name), default)

    @staticmethod
    def _parameters(data, start):
        """Every parameter of the file by group and name: a number, a string, or a list of them"""
        groups, found = {}, {}
        at = start + 4
        end = start + data[start + 2] * 512
        while at < end:
            size, ident = struct.unpack_from('<bb', data, at)
            if size == 0:
                break
            name = data[at + 2:at + 2 + abs(size)].decode('ascii', 'replace').upper()
            at += 2 + abs(size)
            step = struct.unpack_from('<h', data, at)[0]
            nxt = at + step if step > 0 else end
            at += 2
            if ident < 0:
                groups[-ident] = name
            else:
                kind, dims = struct.unpack_from('<bB', data, at)
                at += 2
                shape = list(struct.unpack_from('<%dB' % dims, data, at))
                at += dims
                found[(ident, name)] = (kind, shape, at)
            at = nxt
        params = {}
        for (ident, name), (kind, shape, at) in found.items():
            group = groups.get(ident, str(ident))
            if kind == -1:
                if len(shape) <= 1:
                    value = data[at:at + (shape[0] if shape else 1)].decode('ascii', 'replace')
                else:
                    width, n = shape[0], int(np.prod(shape[1:]))
                    value = [data[at + k * width:at + (k + 1) * width].decode('ascii', 'replace') for k in range(n)]
            else:
                code = {1: 'b', 2: 'h', 4: 'f'}[abs(kind)]
                n = int(np.prod(shape)) if shape else 1
                values = struct.unpack_from('<%d%s' % (n, code), data, at)
                if abs(kind) == 2 and name in ('DATA_START', 'USED', 'FRAMES'):
                    values = tuple(v & 0xffff for v in values)
                value = values[0] if not shape else list(values)
            params[(group, name)] = value
        return params
