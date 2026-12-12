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


def baseline_profile(source):
    default = prepare(source)
    return source if struct.unpack_from("<i", source, 8)[0] == 4 else default


def profiles(source):
    base = baseline_profile(source)
    yield "baseline", base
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
    yield from adjust_gains(base, options)


def adjust_gains(base, options):
    gains = struct.unpack_from("<26f", base, len(base) - 104)
    for name, changes in options.items():
        candidate = list(gains)
        for index, value in changes.items():
            candidate[index] = value
        yield name, base[:-104] + struct.pack("<26f", *candidate)


def velocity_damping(base, gain=1.3):
    """Scale only the relative linear velocities in nbTrackObserve before clamping."""
    _, bones, dofs, inputs, _, layers = struct.unpack_from("<6i", base, 8)
    # The final channels are linear and angular velocity errors, then previous actions.
    first = inputs - dofs - 6 * bones
    start = 32 + 4 * (layers + 1) + 3 * 4  # layer widths, control rate, clamp, lift
    result = bytearray(base)
    # (x - mean / g) / (spread / g) = (g * x - mean) / spread. The velocity
    # correction stays active even when the distance-based feedback fades out.
    for offset in (first, inputs + first):
        for index in range(offset, offset + 3 * bones):
            at = start + 4 * index
            value, = struct.unpack_from("<f", base, at)
            struct.pack_into("<f", result, at, value / gain)
    return bytes(result)


def refinements(source, refine_profiles, trackers):
    if refine_profiles:
        base = baseline_profile(source)
        yield "velocity", velocity_damping(base)
        yield from adjust_gains(base, {
            "stride": {0: 1.6, 1: 0.26, 25: 0.55},
            "trunk": {5: 0.3, 6: 0.3, 7: 0.3},
        })
    for path in trackers:
        yield str(path), path.read_bytes()


def center_motion(source, destination):
    """Match the translation used by BuildTrackScene, after mirror_motion validated the clip."""
    data = bytearray(source.read_bytes())
    ground, x, _, z = struct.unpack_from("<4f", data, 24)
    struct.pack_into("<f", data, 24, 0.0)
    for offset in range(28, len(data), 13 * 4):
        px, py, pz = struct.unpack_from("<3f", data, offset)
        struct.pack_into("<3f", data, offset, px - x, py - ground, pz - z)
    destination.write_bytes(data)


def peak_profiles(source, previous):
    # The locomotion variants start from the input network. The joint variants
    # retain the network and feedback of the best complete tracker so far.
    base = baseline_profile(source)
    yield from adjust_gains(velocity_damping(base, 1.7), {
        "braking": {0: 1.6, 1: 0.26, 25: 0.65},
    })
    yield from adjust_gains(velocity_damping(base, 1.4), {
        "pivot": {0: 1.8, 1: 0.23, 2: 0.19, 3: 0.47, 25: 0.65},
    })
    current = baseline_profile(previous)
    yield from adjust_gains(current, {"soft-ankles": {19: 0.12, 22: 0.12}})
    yield from adjust_gains(velocity_damping(current, 1.1), {
        "arm-swing": {19: 0.16, 22: 0.16, 24: 1.8},
    })


def reduce_peaks(checker, clips, source, selected, previous, target):
    """Check the same model at both origins, keeping the recorded means as upper bounds."""
    work = selected.parent
    centered = work / "centered.bin"
    reflected = work / "centered-mirror.bin"
    center_motion(clips[0], centered)
    mirror_motion(centered, reflected)
    locations = (*clips, centered, reflected)
    reference = previous + [measure(checker, selected, clip) for clip in locations[2:]]
    best = rank(reference)
    print(f"Peak across recording and demo origins: {best[0]*100:.3f} cm")
    if best[0] < target:
        return None

    trial = work / "candidate.bin"
    winner = None
    for name, model in peak_profiles(source, selected.read_bytes()):
        trial.write_bytes(model)
        scores = []
        for index, clip in enumerate(locations):
            mean, peak = measure(checker, trial, clip)
            if peak >= target or (index < len(previous) and mean > previous[index][0]):
                break
            scores.append((mean, peak))
        else:
            if rank(scores) < best:
                best = rank(scores)
                winner = name
                os.replace(trial, selected)
    if winner is None:
        print(f"No profile met the target of less than {target*100:g} cm. Keeping the previous tracker.")
    else:
        print(f"{winner} peak across recording and demo origins: {best[0]*100:.3f} cm")
    return winner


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


def calibrate(checker, tracker, motion, output, candidates=(), *, refine=False, refine_with=(), peak_cm=None):
    if peak_cm is not None and (not math.isfinite(peak_cm) or peak_cm <= 0):
        raise ValueError("peak target must be a positive finite distance in cm")
    if output.resolve() in (motion.resolve(), checker.resolve()):
        raise ValueError("output must be a tracker file")
    if any(output.resolve() == path.resolve() for path in (*candidates, *refine_with)):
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
        # Compare each pass with the previous winner. An extra model can improve
        # on the initial profile and still lose ground to an earlier candidate.
        for models in (refinements(source, False, candidates),
                       refinements(source, refine, refine_with)):
            alternative, scores = select_tracker(checker, clips, models, selected, scores)
            if alternative is not None:
                winner = alternative
        if peak_cm is not None:
            winner = reduce_peaks(checker, clips, source, selected, scores, peak_cm / 100) or winner
        os.replace(selected, output)
    return winner


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--checker", required=True, type=Path, help="path to nebenan_track_check")
    parser.add_argument("--candidate", action="append", type=Path, default=[],
                        help="additional complete tracker to compare after calibration (repeatable)")
    parser.add_argument("--refine", action="store_true",
                        help="try velocity, stride and trunk profiles against the calibrated winner")
    parser.add_argument("--refine-with", action="append", type=Path, default=[],
                        help="compare another full tracker in the refinement pass (repeatable)")
    parser.add_argument("--peak-cm", type=float,
                        help="try to stay below this peak at both the recording and demo origins")
    parser.add_argument("tracker", type=Path)
    parser.add_argument("motion", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        print("Profile       Original mean / peak     Mirrored mean / peak")
        winner = calibrate(args.checker.resolve(), args.tracker, args.motion, args.output, args.candidate,
                           refine=args.refine, refine_with=args.refine_with, peak_cm=args.peak_cm)
        print(f"Selected {winner} for {args.motion.name}")
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
