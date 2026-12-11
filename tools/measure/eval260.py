"""eval260.py: the lines of docs/Regeln/RULE260.txt, the network of training 5 on a figure walking after a bank, on
fresh styles and the fresh seed 71.

    python3 -I tools/measure/eval260.py check tracker.bin bank.nbbank ...   T1 to T4 as eval258.py, with the network
    python3 -I tools/measure/eval260.py --steer check bank.nbbank ...       S, the lines M1 to M6 of eval257.py, without

check is nebenan_match_check. Run with python3 -I, needs numpy."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import eval257  # noqa: E402
import eval258  # noqa: E402

SEED = '71'

if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == '--steer':
        del sys.argv[1]
        eval257.main(SEED)
    else:
        eval258.main(SEED)
