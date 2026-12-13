"""Frames of 100STYLE that Frame_Cuts.csv keeps although the recording is broken there, for export_bank.py and
export_100style.py: both cut a motion into the pieces around them.

LimpLeft_BR.bvh, frames 2640 to 3057 of the file: head, left collar, shoulder, elbow, wrist and ankle jump by more than
40 degrees from one frame to the next, 32 times in those seven seconds (the head by 160 degrees in 1/30 s). No other
file of the 30 styles of the trainings has a jump of trunk, neck or head. Found on 12 December 2026; the bank of
LimpLeft and the motions of the trainings 5 to 7 had those frames.

Akimbo_SW.bvh, frames 3172 to about 3215: the left wrist speeds up to 20 degrees a frame, turns by 161 degrees from
frame 3179 to 3180 and back over 35 frames, 9 to 26 degrees a frame. Found on 13 December 2026 by turning every joint
of the 288 files of the 36 styles of training 8 frame by frame: these two files are the only ones where a joint turns
by more than 45 degrees in 1/60 s, LimpLeft_BR at chest, neck, head and left wrist, Akimbo_SW at the left wrist. The
bank of Akimbo and the motions of the trainings 5 to 8 had those frames."""

# style, kind of motion: frames of the file, from and to, with a margin
SKIP = {('LimpLeft', 'BR'): [(2600, 3100)], ('Akimbo', 'SW'): [(3140, 3240)]}

# The shortest piece worth keeping, in frames of the file
LEAST = 120


def pieces(style, kind, start, stop):
    """The cut start..stop of a motion without its broken frames: a list of (letters after the name, start, stop), the
    first piece without letters, the next ones b, c and on."""
    spans = [(start, stop)]
    for low, high in SKIP.get((style, kind), []):
        spans = [piece for a, b in spans for piece in ((a, min(b, low)), (max(a, high), b)) if piece[1] - piece[0] >= LEAST]
    return [('' if i == 0 else chr(ord('a') + i), a, b) for i, (a, b) in enumerate(spans)]
