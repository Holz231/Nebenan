"""pushes.py: the pushes of recordings as forces on the figures of the simulator nebenan, E16 in the roadmap. A motion
of CrowdDNA was recorded while a pole pushed the person; pushes_of.py wrote, for every piece of a motion the training
learns, when the push comes in it, the force of the pole over its time, where it points, the bone it met and where.
RecordedPushes makes forces of them at the time of the motion every figure follows, for nbsim_force, so the figure is
pushed when and as the person was, and the motion it follows is what the push did to the person.

The strength: the person had another mass and size than the figure. The motion keeps the time of the recording and is
scaled by scale, the legs of the library by those of the person, so its velocities are scale times those of the
person, and the figure needs the impulse of the pole times scale times its mass over that of the person for the same
change of motion. Over a step of the controller the force is the mean of the curve over the step, so a push gives the
impulse of the recording whatever the steps; it keeps the direction and the point of its peak."""
import json
import os

import numpy as np
import torch


class RecordedPushes:
    def __init__(self, path, motion_files, body_names, figure_mass, device):
        """path: the out.json of pushes_of.py; motion_files: those of the motion library, in the order of its motion
        ids; body_names: the bodies of the model in the order of the library; figure_mass: the mass of a figure in
        kilograms"""
        with open(path) as f:
            table = json.load(f)
        names = [os.path.splitext(os.path.basename(str(m)))[0] for m in motion_files]
        rows = [table.get(name) for name in names]
        found = [r for r in rows if r is not None]
        self.motions, self.pushed = len(names), len(found)
        row_of = np.full(len(names), -1, np.int64)
        row_of[[k for k, r in enumerate(rows) if r is not None]] = np.arange(len(found))
        longest = max([len(r['curve']) for r in found], default=1)
        # the impulse from the start of the push up to each sample, linear between them as the curve is constant
        # over a sample
        integral = np.zeros((max(len(found), 1), longest + 2), np.float64)
        start, length, rate, bone = (np.zeros(max(len(found), 1), t) for t in (np.float64, np.float64, np.float64,
                                                                                 np.int64))
        push, local = np.zeros((max(len(found), 1), 3), np.float64), np.zeros((max(len(found), 1), 3), np.float64)
        for k, r in enumerate(found):
            curve = np.clip(np.array(r['curve'], np.float64), 0.0, None)
            integral[k, 1:len(curve) + 1] = np.cumsum(curve) / r['rate']
            integral[k, len(curve) + 1:] = integral[k, len(curve)]
            start[k], length[k], rate[k] = r['start'], len(curve) / r['rate'], r['rate']
            if r['bone'] not in body_names:
                raise ValueError('the push of %s meets %s, which the model does not have' % (r['trial'], r['bone']))
            bone[k] = body_names.index(r['bone'])
            push[k] = np.array(r['direction']) * r['scale'] * figure_mass / r['mass']
            local[k] = r['local']
        self.impulse = float(np.sum([integral[k, -1] * np.linalg.norm(push[k]) for k in range(len(found))]))
        tensor = lambda a, t=torch.float: torch.tensor(a, dtype=t, device=device)  # noqa: E731
        self.row_of = tensor(row_of, torch.long)
        self.integral, self.start, self.length, self.rate = (tensor(a) for a in (integral, start, length, rate))
        self.bone, self.push, self.local = tensor(bone, torch.long), tensor(push), tensor(local)

    def _impulse(self, rows, seconds):
        """The force of the curves of rows from their start to seconds after it, in newton seconds per newton second
        of the recording"""
        at = (seconds * self.rate[rows]).clamp(0.0, float(self.integral.shape[1] - 1))
        low = at.floor().long().clamp(max=self.integral.shape[1] - 2)
        part = at - low
        values = self.integral[rows]
        below = values.gather(1, low[:, None])[:, 0]
        above = values.gather(1, (low + 1)[:, None])[:, 0]
        return below + part * (above - below)

    def forces(self, ids, times, seconds):
        """The forces over the next step of the controller, seconds long, of the figures following the motions ids at
        times: the figures a pole pushes, their bones, the forces in newtons in the world and the points in the frames
        of the bones, both in the axes of the model, as numpy arrays for Sim.force"""
        rows = self.row_of[ids]
        envs = torch.nonzero(rows >= 0)[:, 0]
        rows = rows[envs]
        since = times[envs].to(self.start.dtype) - self.start[rows]
        on = (since + seconds > 0.0) & (since < self.length[rows])
        envs, rows, since = envs[on], rows[on], since[on]
        mean = (self._impulse(rows, since + seconds) - self._impulse(rows, since)) / seconds
        force = mean[:, None] * self.push[rows]
        return (envs.cpu().numpy().astype(np.int32), self.bone[rows].cpu().numpy().astype(np.int32),
                force.cpu().numpy().astype(np.float32), self.local[rows].cpu().numpy().astype(np.float32))
