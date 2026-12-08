"""merge_motions.py out.pt a.pt b.pt ...: packed motion files of ProtoMotions, as motion_lib.py --output-file writes
them, as one: the motions of a first, then those of b and so on, each with its frames, length, rate and weight as
before. For example the neutral style of 100STYLE together with the gait of the library, see README.md. Run it in the
environment of ProtoMotions; it reads the files as ProtoMotions saved them and runs nothing of them."""
import sys

import torch

FRAMES = ("gts", "grs", "gvs", "gavs", "dvs", "dps", "contacts", "lrs", "rigid_body_pos", "rigid_body_rot")
MOTIONS = ("motion_lengths", "motion_dt", "motion_num_frames", "motion_weights")


def main():
    if len(sys.argv) < 4:
        sys.exit("merge_motions.py out.pt a.pt b.pt ...")
    parts = [torch.load(p, map_location="cpu", weights_only=False) for p in sys.argv[2:]]
    keys = set(parts[0].keys())
    for p, path in zip(parts[1:], sys.argv[3:]):
        if set(p.keys()) != keys:
            sys.exit("%s holds other fields than %s: %s" % (path, sys.argv[2], sorted(set(p.keys()) ^ keys)))
    out = {}
    for key in parts[0]:
        values = [p[key] for p in parts]
        if key == "length_starts":
            starts, offset = [], 0
            for p in parts:
                starts.append(p["length_starts"] + offset)
                offset += int(p["motion_num_frames"].sum())
            out[key] = torch.cat(starts)
        elif key == "motion_files":
            out[key] = tuple(f for v in values for f in v)
        elif torch.is_tensor(values[0]) and (key in FRAMES or key in MOTIONS):
            out[key] = torch.cat(values)
        elif all(v is None for v in values):
            out[key] = None
        else:
            sys.exit("do not know how to join the field %s" % key)
    frames = int(out["motion_num_frames"].sum())
    for key in FRAMES:
        if key in out and out[key] is not None and out[key].shape[0] != frames:
            sys.exit("%s has %d frames, the motions %d" % (key, out[key].shape[0], frames))
    torch.save(out, sys.argv[1])
    print("%s: %d motions, %d frames, %.1f s" % (sys.argv[1], len(out["motion_lengths"]), frames,
                                                float(out["motion_lengths"].sum())))


if __name__ == "__main__":
    main()
