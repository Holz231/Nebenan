"""repeatable.py: a training started again from the same state ends with the same network to the bit, whenever it is
started. apply() puts it in place, simulator.register() calls it. The files of ProtoMotions stay as they are. Checked by
test_repeatable.py.

ProtoMotions compiles its observations, rewards and ends of episodes with torch.compile. On a graphics card torch times
several layouts of a kernel while it compiles and keeps the fastest. In a sum the layout is also the order of the
additions, and the last digit hangs on it. Measured on 25 December 2026 with torch 2.15: from 12 empty folders of
compiled kernels the same state ended 4 times with one network and 8 times with another, by the norm of the change of
the actions alone. 54 of the 16384 rewards of the first epoch were apart, by two units in the last place at most. The
choice lies in that folder, by default in /tmp. Ubuntu in WSL empties /tmp at every start and had ended itself 40 s
after its last program, so after a pause torch chose anew.

With its option deterministic torch takes one fixed layout for every sum. The other kernels it still times, they give
the same numbers in any layout. The option has to go with every single compile, as torch sets it back after each one to
what torch.use_deterministic_algorithms has: TORCHINDUCTOR_DETERMINISTIC=1 holds for the first compile only."""
import torch

_original = None


def get_compiled_func(self, router):
    """ComponentManager._get_compiled_func of protomotions/envs/component_manager.py: what that would compile is
    compiled here, with the option, everything else is left to it"""
    from protomotions.envs import component_manager

    key = self._cache_key(router)
    if (key not in self._compiled and component_manager.TORCH_COMPILE_AVAILABLE
            and not component_manager.is_eager_kernel(router.compute_func)):
        self._compiled[key] = torch.compile(router.compute_func, options={'deterministic': True})
    return _original(self, router)


def apply():
    global _original
    from protomotions.envs.component_manager import ComponentManager

    if _original is None:
        _original = ComponentManager._get_compiled_func
        ComponentManager._get_compiled_func = get_compiled_func
