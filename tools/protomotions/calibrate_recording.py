"""Choose a feedback profile for one recording using the Nebenan physics checker."""

import argparse
from array import array
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from prepare_tracking_profile import prepare


# Sagittal reflection in the exported Box3D axes. Linear quantities are vectors,
# while quaternion vector parts and angular velocities are axial vectors.
MIRROR_BONES = (0, 1, 2, 3, 4, 5, 6, 10, 11, 12, 7, 8, 9, 16, 17, 18, 13, 14, 15)
NEGATE = (0, 4, 5, 7, 11, 12)


def mirror_motion(source, destination):
    data = source.read_bytes()
    if len(data) < 28 or data[:8] != b"NBMOTION":
        raise ValueError("expected an NBMOTION file")
    version, bones, frames, rate, ground = struct.unpack_from("<3i2f", data, 8)
    if (version != 1 or bones != len(MIRROR_BONES) or frames < 1 or
            not math.isfinite(rate) or rate <= 0 or not math.isfinite(ground) or
            len(data) != 28 + 4 * frames * bones * 13):
        raise ValueError("invalid motion header or length")
    source_values = array("f")
    source_values.frombytes(data[28:])
    if sys.byteorder != "little":
        source_values.byteswap()
    if not all(math.isfinite(value) for value in source_values):
        raise ValueError("motion contains nonfinite coordinates")
    mirrored = array("f")
    for start in range(0, len(source_values), bones * 13):
        for peer in MIRROR_BONES:
            offset = start + peer * 13
            row = source_values[offset:offset + 13]
            for column in NEGATE:
                row[column] = -row[column]
            mirrored.extend(row)
    if sys.byteorder != "little":
        mirrored.byteswap()
    with destination.open("wb") as file:
        file.write(data[:28])
        mirrored.tofile(file)


def profiles(source):
    default = prepare(source)
    base = source if struct.unpack_from("<i", source, 8)[0] == 4 else default
    yield "baseline", base
    gains = list(struct.unpack_from("<26f", base, len(base) - 104))
    # Indices 0..3 set observation gains and fade distances. Indices 4..22
    # are the 19 joint gains in rig order (left arm 11..13, right 14..16).
    options = {
        "wide-fade": {2: 0.12, 3: 0.43},
        "extended-fade": {2: 0.19, 3: 0.62},
        "early-fade": {2: 0.12, 3: 0.29},
        "elbow": {11: 0.55, 12: 1.0, 13: 0.5, 14: 0.55, 15: 1.0, 16: 0.5},
        "position": {0: 2.2, 1: 0.13},
        "ankle": {19: 0.6, 22: 0.6},
    }
    for name, changes in options.items():
        candidate = gains.copy()
        for index, value in changes.items():
            candidate[index] = value
        yield name, base[:-104] + struct.pack("<26f", *candidate)


def measure(checker, tracker, motion):
    run = subprocess.run([str(checker), "--score", str(tracker), str(motion)],
                         capture_output=True, text=True)
    if run.returncode == 2:
        return math.inf, math.inf
    if run.returncode:
        raise ValueError((run.stderr or run.stdout).strip() or f"checker exited {run.returncode}")
    score = json.loads(run.stdout)
    values = (score["mean"], score["peak"])
    if not all(math.isfinite(value) and value >= 0 for value in values):
        raise ValueError("checker returned a nonfinite or negative distance")
    return values


def select_tracker(checker, clips, models, selected, reference=None):
    """Compare every trial against the same reference within a selection pass."""
    trial = selected.with_name("candidate.bin")
    winner = None
    chosen = reference
    best = rank(reference) if reference is not None else (math.inf, math.inf)
    for name, model in models:
        trial.write_bytes(model)
        scores = [measure(checker, trial, clip) for clip in clips]
        print(f"{name:12}  " + "  ".join(f"{mean*100:.3f} / {peak*100:.3f} cm"
                                          for mean, peak in scores), flush=True)
        if reference is None:
            if any(not math.isfinite(mean) for mean, _ in scores):
                raise ValueError("the baseline could not complete the recording in both directions")
            reference = scores
        eligible = all(mean <= ref_mean and peak <= ref_peak
                       for (mean, peak), (ref_mean, ref_peak) in zip(scores, reference))
        if eligible and rank(scores) < best:
            best = rank(scores)
            chosen = scores
            winner = name
            os.replace(trial, selected)
    if chosen is None:
        raise ValueError("no tracking profiles available")
    return winner, chosen


def rank(scores):
    return max(peak for _, peak in scores), sum(mean for mean, _ in scores)


def calibrate(checker, tracker, motion, output, candidates=()):
    if output.resolve() in (motion.resolve(), checker.resolve()):
        raise ValueError("output must be a tracker file")
    if any(output.resolve() == path.resolve() for path in candidates):
        raise ValueError("choose a separate output for the selected tracker")
    source = tracker.read_bytes()
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        work = output.parent / Path(temp).name
        reflected = work / "mirrored.bin"
        mirror_motion(motion, reflected)
        clips = (motion, reflected)
        selected = work / "selected.bin"
        winner, scores = select_tracker(checker, clips, profiles(source), selected)
        if candidates:
            models = ((str(path), path.read_bytes()) for path in candidates)
            alternative, _ = select_tracker(checker, clips, models, selected, scores)
            if alternative is not None:
                winner = alternative
        os.replace(selected, output)
    return winner


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--checker", required=True, type=Path, help="path to nebenan_track_check")
    parser.add_argument("--candidate", action="append", type=Path, default=[],
                        help="additional complete tracker to compare after calibration (repeatable)")
    parser.add_argument("tracker", type=Path)
    parser.add_argument("motion", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        print("Profile       Original mean / peak     Mirrored mean / peak")
        winner = calibrate(args.checker.resolve(), args.tracker, args.motion, args.output, args.candidate)
        print(f"Selected {winner} for {args.motion.name}")
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
