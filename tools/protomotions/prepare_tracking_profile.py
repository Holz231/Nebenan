"""Add Nebenan's measured recorded-motion feedback profile to an exported tracker.

Usage: python prepare_tracking_profile.py SOURCE/tracker.bin OUTPUT/tracker.bin
The trained weights, normalization, actuator parameters and motion files are preserved.
"""
import argparse
import os
from pathlib import Path
import struct
import tempfile


def prepare(data):
    if len(data) < 40 or data[:8] != b"NBTRACK1":
        raise ValueError("expected an NBTRACK1 tracker exported by export_tracker.py")
    version, bones, dofs, inputs, anchor, count = struct.unpack_from("<6i", data, 8)
    if (version not in (1, 2, 3, 4) or bones != 19 or not 1 <= count <= 16 or
            not 0 <= anchor < bones or dofs < 1 or inputs != 39 * bones - 2 + dofs):
        raise ValueError("unsupported tracker header")
    header_size = 32 + 4 * (count + 1)
    if len(data) < header_size:
        raise ValueError("truncated layer list")
    sizes = struct.unpack_from(f"<{count + 1}i", data, 32)
    if sizes[0] != inputs or sizes[-1] != dofs or any(not 1 <= size <= 65536 for size in sizes[1:]):
        raise ValueError("invalid layer sizes")
    floats = 3 + 2 * inputs + 2 * dofs + 4 * bones
    floats += sum((n_in + 1) * n_out for n_in, n_out in zip(sizes, sizes[1:]))
    base_size = header_size + 4 * floats
    profile_floats = {1: 0, 2: 4 + bones, 3: 5 + bones, 4: 7 + bones}[version]
    if len(data) != base_size + 4 * profile_floats:
        raise ValueError("tracker size does not match its header")

    # nbHumanoidBone order: pelvis, six trunk/head bones, six arm bones, six leg bones.
    joint_gains = [0.0] + [0.15] * 6 + [0.75] * 6 + [0.22] * 6
    # Joint-space feedback plus a bounded position correction through each arm and leg.
    trailer = struct.pack("<26f", 1.8, 0.18, 0.16, 0.36, *joint_gains, 0.5, 0.8, 0.45)
    return data[:8] + struct.pack("<i", 4) + data[12:base_size] + trailer


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        result = prepare(args.source.read_bytes())
    except (OSError, ValueError) as error:
        parser.exit(1, f"{args.source}: {error}\n")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=args.output.parent, delete=False) as file:
        pending = Path(file.name)
        try:
            file.write(result)
        except BaseException:
            file.close()
            pending.unlink(missing_ok=True)
            raise
    try:
        os.replace(pending, args.output)
    finally:
        pending.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
