"""The mean of one network at several checkpoints, as one file for the library.

Usage: python average_trackers.py OUT.bin IN.bin IN.bin [IN.bin ...]

Every input is a file of export_tracker.py from the same run: the same header, the same layers. Every number after
the header is averaged: the weights, the biases and the normalization of the inputs; the springs and the ranges of
the joints are the same in all of them and stay as they are. Taken from tracking-v4-astra, which averaged three
epochs of nebenan_mimic_match3. With epochs 5000, 6000, 7000 and 7433 of training 5 the figure fell on fresh seeds
after the banks less often than with any one of them (see the README, Hände, Füße und Haltezeit). Needs only
Python 3.
"""
import array
import os
import struct
import sys


def read(path):
    with open(path, 'rb') as file:
        data = file.read()
    if len(data) < 32 or data[:8] != b'NBTRACK1':
        raise SystemExit(f'{path}: not a file of export_tracker.py')
    version, bones, dofs, inputs, anchor, count = struct.unpack_from('<6i', data, 8)
    if version not in (1, 2, 3, 4) or not 1 <= count <= 16:
        raise SystemExit(f'{path}: version {version}, {count} layers: not a network this tool knows')
    head = 32 + 4 * (count + 1)
    if (len(data) - head) % 4 != 0:
        raise SystemExit(f'{path}: its numbers do not end on a float')
    return data, head


def main():
    if len(sys.argv) < 4:
        raise SystemExit(__doc__)
    out, sources = sys.argv[1], sys.argv[2:]
    files = [read(path) for path in sources]
    first, head = files[0]
    for (data, size), path in zip(files, sources):
        if size != head or len(data) != len(first) or data[:head] != first[:head]:
            raise SystemExit(f'{path}: not the same network as {sources[0]}')
    total = array.array('d', bytes(8 * ((len(first) - head) // 4)))
    for data, _ in files:
        numbers = array.array('f')
        numbers.frombytes(data[head:])
        if sys.byteorder != 'little':
            numbers.byteswap()
        for i, value in enumerate(numbers):
            total[i] += value
    mean = array.array('f', (value / len(files) for value in total))
    if sys.byteorder != 'little':
        mean.byteswap()
    pending = out + '.part'
    with open(pending, 'wb') as file:
        file.write(first[:head])
        file.write(mean.tobytes())
    os.replace(pending, out)
    print(f'{out}: the mean of {len(files)} networks, {len(mean)} numbers')


if __name__ == '__main__':
    main()
