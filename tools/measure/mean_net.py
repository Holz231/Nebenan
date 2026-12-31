"""mean_net.py: the mean of networks export_tracker.py wrote, number by number, 31 December 2026. They have to come from
one training or have learnt on from one: then the mean keeps its feet after hits better than each of them, see "Balance
nach Treffern" in docs/Roadmap.md. What is the same in all of them stays bit for bit, the head with its sizes too.
The mean of the files is to the bit the file export_tracker.py writes from the mean of the checkpoints.

  ~/ProtoMotions/.venv/bin/python -I tools/measure/mean_net.py OUT.bin NETWORK.bin NETWORK.bin ..."""
import sys

import numpy as np

raw = [np.fromfile(path, dtype=np.uint32) for path in sys.argv[2:]]
assert len(raw) > 1 and len({len(r) for r in raw}) == 1, 'two networks or more of the same size'
# the mark, version, bodies, coordinates, inputs, anchor and layers
assert all((r[:8] == raw[0][:8]).all() for r in raw), 'networks of different kinds'
same = np.all([r == raw[0] for r in raw], axis=0)
mean = np.mean([r.view(np.float32).astype(np.float64) for r in raw], axis=0).astype(np.float32)
assert np.isfinite(mean[~same]).all()
np.where(same, raw[0], mean.view(np.uint32)).astype(np.uint32).tofile(sys.argv[1])
print('%s: the mean of %d networks, %d of %d numbers the same in all' % (sys.argv[1], len(raw), same.sum(), len(same)))
