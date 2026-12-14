"""Diagnosis only, in a worktree of its own: counts every call of the parts of the old foot system (IK and computed
gait) made while the figure is driven by the network, in a global array nbDiagGhostIK."""
import io
import os
import sys

p = os.path.join(os.path.expanduser(sys.argv[1]), "src/figure.c")
s = io.open(p, encoding="utf-8").read()
NAMES = ["nbPlaceFeet", "nbSteerFeet", "nbReachAnkle", "nbGaitPose", "nbFollowGround", "nbStepFeet",
         "nbComeDownForGait", "nbRollForAnkle"]
for k, name in enumerate(NAMES):
    at = s.find("static void %s(" % name)
    if at < 0:
        at = s.find("static bool %s(" % name)
    if at < 0:
        at = s.find("static float %s(" % name)
    assert at >= 0, name
    brace = s.find("\n{\n", at)
    assert brace > 0 and s.count("static", at + 10, brace) == 0, name
    s = s[:brace + 3] + "\tif ( f->state == nb_figureTracked ) { nbDiagGhostIK[%d]++; }\n" % k + s[brace + 3:]
first = s.find("\nstatic ")
s = s[:first] + "\nint nbDiagGhostIK[8];\n" + s[first:]
io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("counters in", ", ".join(NAMES))
