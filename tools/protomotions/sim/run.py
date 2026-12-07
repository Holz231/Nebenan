"""run.py script [arguments]: runs a script of ProtoMotions with the simulator nebenan known to it, from the root of a
checkout of ProtoMotions, as
  python <Nebenan>/tools/protomotions/sim/run.py protomotions/train_agent.py --simulator nebenan --robot-name nebenan ...
ProtoMotions has the names of its simulators fixed in its code; this adds one more without changing its files, see
nebenan/simulator.py beside this file."""
import os
import runpy
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from nebenan import simulator  # noqa: E402

if len(sys.argv) < 2:
    sys.exit('run.py script [arguments], from the root of a checkout of ProtoMotions')
simulator.register()
sys.argv = sys.argv[1:]
sys.path.insert(0, os.path.dirname(os.path.abspath(sys.argv[0])))
runpy.run_path(sys.argv[0], run_name='__main__')
