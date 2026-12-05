#!/usr/bin/env python3
# cost_functions.py [mode] [a] [b] [rows]: where the instructions of cost_count.sh went, function by function. It reads
# out/cost/cg/<a><mode>.out and <b><mode>.out, by default old and new in mode 3, with callgrind_annotate and prints the
# functions whose own count changed most: the change, the two counts, the name. A function GCC builds into its callers
# has no row of its own, so a change can show in a caller, and one that lost that shows as a new row, see round 232:
# nbGaitCadence worked out a rate no figure without a stance of its own needed, and nbBlendRoots was called out of line.
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def counts(path):
    out = subprocess.run(['callgrind_annotate', '--threshold=100', path], capture_output=True, text=True, check=True).stdout
    table = {}
    for line in out.split('\n'):
        m = re.match(r'\s*([0-9,]+)\s+(?:\([^)]*\)\s+)?(\S.*)$', line)
        if m is None:
            continue
        name = re.sub(r'\s*\[.*\]$', '', m.group(2)).split(':')[-1]
        # the clones GCC makes of a function count as that function
        name = re.sub(r'\.(isra|constprop|part|cold)\.\d+', '', name)
        table[name] = table.get(name, 0) + int(m.group(1).replace(',', ''))
    return table


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else '3'
    a = sys.argv[2] if len(sys.argv) > 2 else 'old'
    b = sys.argv[3] if len(sys.argv) > 3 else 'new'
    rows = int(sys.argv[4]) if len(sys.argv) > 4 else 20
    folder = os.path.join(os.environ.get('NB_MEASURE_OUT', os.path.join(HERE, 'out')), 'cost', 'cg')
    one, two = counts(os.path.join(folder, a + mode + '.out')), counts(os.path.join(folder, b + mode + '.out'))
    names = sorted(set(one) | set(two), key=lambda n: -abs(two.get(n, 0) - one.get(n, 0)))
    print('%12s %13s %13s  %s' % ('change', a, b, 'function'))
    for name in names[:rows]:
        print('%+12d %13d %13d  %s' % (two.get(name, 0) - one.get(name, 0), one.get(name, 0), two.get(name, 0), name))


main()
