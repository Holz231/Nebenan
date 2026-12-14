"""Diagnosis only, in a worktree of its own (14 December 2026, whether the old foot system ran as the motions of
training 8 were recorded: it did not): counts every call of the parts of the old foot system (IK and computed
gait), whatever the state of the figure, and prints the counts to stderr as the program ends."""
import io
import os
import sys

p = os.path.join(os.path.expanduser(sys.argv[1]), "src/figure.c")
s = io.open(p, encoding="utf-8").read()
NAMES = ["nbPlaceFeet", "nbSteerFeet", "nbReachAnkle", "nbGaitPose", "nbFollowGround", "nbStepFeet",
         "nbComeDownForGait", "nbRollForAnkle", "nbAnimate"]
for k, name in enumerate(NAMES):
    at = -1
    for kind in ("void", "bool", "float"):
        at = s.find("static %s %s(" % (kind, name))
        if at >= 0:
            break
    assert at >= 0, name
    brace = s.find("\n{\n", at)
    assert brace > 0 and s.count("static", at + 10, brace) == 0, name
    s = s[:brace + 3] + "\tnbDiagAnyIK[%d]++;\n" % k + s[brace + 3:]
first = s.find("\nstatic ")
names = ", ".join('"%s"' % n for n in NAMES)
s = s[:first] + """
#include <stdio.h>
static int nbDiagAnyIK[%d];
__attribute__( ( destructor ) ) static void nbDiagPrintIK( void )
{
	static const char* names[] = { %s };
	fprintf( stderr, "old foot system calls:" );
	for ( int k = 0; k < %d; ++k )
	{
		fprintf( stderr, " %%s %%d", names[k], nbDiagAnyIK[k] );
	}
	fprintf( stderr, "\\n" );
}
""" % (len(NAMES), names, len(NAMES)) + s[first:]
io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("counters in", ", ".join(NAMES))
