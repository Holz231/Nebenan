"""private_clips.py idle walk run: the three clips the demo takes from demo/private, see README.md here, made with
make_clip.py from three files that stay on this machine: an idle animation, one cycle or more of a walk and of a run,
each a glTF binary with the skeleton of the mannequin of Unreal Engine 5 or a BVH file. Writes
demo/private/private_idle.h, private_walk.h and private_run.h, says what make_clip.py found, and checks that the walk
is slower than the run. A dash for a file leaves that clip as it is. Run with python3 -I from anywhere."""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', '..', 'demo', 'private')
# name of the clip, file it goes to, switches of make_clip.py and what follows the name of the file: an idle animation
# keeps its feet where they stand on average, a walk has a sole on the ground in every keyframe, a run flies
CLIPS = (('privateIdle', 'private_idle.h', ['--ground'], ['1']),
         ('privateWalk', 'private_walk.h', ['--ground', '--gait', '--still', '--cycle'], []),
         ('privateRun', 'private_run.h', ['--gait', '--still', '--cycle'], []))


def main():
    if len(sys.argv) != 4:
        sys.exit('private_clips.py idle walk run, a dash for one that stays as it is')
    speeds = {}
    for (name, target, switches, tail), source in zip(CLIPS, sys.argv[1:]):
        if source == '-':
            continue
        if not os.path.isfile(source):
            sys.exit('no file %s' % source)
        made = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'make_clip.py')] + switches +
                              [source, name, os.path.join(OUT, target)] + tail, capture_output=True, text=True)
        print('%s from %s' % (target, os.path.basename(source)))
        for line in (made.stdout + made.stderr).strip().split('\n')[-8:]:
            print('  ' + line)
        if made.returncode != 0:
            sys.exit('make_clip.py could not make %s, see above' % target)
        speed = re.search(r'a cycle of a gait at ([0-9.]+) m/s', made.stdout)
        if speed:
            speeds[name] = float(speed.group(1))
    if len(speeds) == 2 and speeds['privateWalk'] >= speeds['privateRun']:
        sys.exit('the walk goes %.2f m/s and the run %.2f: the slower one has to be the walk' % (
            speeds['privateWalk'], speeds['privateRun']))
    print('done: build the demo again, it takes the clips of demo/private')


if __name__ == '__main__':
    main()
