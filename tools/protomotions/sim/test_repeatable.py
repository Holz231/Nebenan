"""test_repeatable.py: with repeatable.py in place torch chooses no layout of a sum by timing, see there. Compiles two
sums one after the other in an empty folder, once as ProtoMotions would and once with repeatable.py, and looks at what
torch timed. As ProtoMotions would, it has to time them, or this check sees nothing. Needs a graphics card, without one
torch times nothing. In the environment of ProtoMotions, from the root of its checkout, through run.py."""
import glob
import json
import os
import re
import sys
import tempfile
from types import SimpleNamespace

import torch

from nebenan import repeatable
from protomotions.envs.component_manager import ComponentManager


def change(a, b):
    return torch.linalg.vector_norm(a - b, dim=-1)


def likeness(a, b):
    return torch.exp(-2.0 * ((a - b) ** 2).mean(dim=-1))


def compiled(folder, get):
    """The sums torch timed in this folder and how many of its kernels have the option, after both were computed"""
    from torch._inductor.utils import clear_caches

    os.environ['TORCHINDUCTOR_CACHE_DIR'] = folder
    clear_caches()
    torch._dynamo.reset()
    values = torch.rand(1024, 92, device='cuda')
    manager = ComponentManager(torch.device('cuda'))
    for kernel in (change, likeness):
        get(manager, SimpleNamespace(compute_func=kernel))(values[:, :46], values[:, 46:])
    timed = []
    for path in glob.glob(folder + '/**/*.best_config', recursive=True):
        with open(path) as file:
            kernel = json.load(file)['triton_cache_hash']
        names = [os.path.basename(p) for p in glob.glob('%s/**/%s/*.cubin' % (folder, kernel), recursive=True)]
        timed += [name for name in names if '_poi_' not in name]
    options = []
    for path in glob.glob(folder + '/**/*.py', recursive=True):
        with open(path) as file:
            options += re.findall(r"'deterministic': (\w+)", file.read())
    return timed, options


def main():
    if not torch.cuda.is_available():
        print('no graphics card: nothing to check, torch times nothing')
        sys.exit(0)
    if ComponentManager._get_compiled_func is not repeatable.get_compiled_func:
        sys.exit('repeatable.py is not in place')
    with tempfile.TemporaryDirectory() as folder:
        theirs, _ = compiled(folder, repeatable._original)
    with tempfile.TemporaryDirectory() as folder:
        ours, options = compiled(folder, ComponentManager._get_compiled_func)
    print('sums torch chose by timing: %d as ProtoMotions compiles, %d here; %d of %d kernels here have the option' % (
        len(theirs), len(ours), options.count('True'), len(options)))
    sys.exit(0 if len(theirs) == 2 and not ours and options and set(options) == {'True'} else 1)


if __name__ == '__main__':
    main()
