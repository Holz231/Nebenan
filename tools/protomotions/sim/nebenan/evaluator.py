"""The evaluation of the experiments of Nebenan. Importable as nebenan.evaluator where run.py runs ProtoMotions, so that
a saved configuration names it by that path and a resumed training finds it again."""
from protomotions.agents.evaluators.metrics import MotionMetrics
from protomotions.agents.evaluators.mimic_evaluator import MimicEvaluator


class LeanMimicEvaluator(MimicEvaluator):
    """MimicEvaluator that keeps of every motion only the two series of steps its metrics read: the positions of the
    bodies (the smoothness of the motion) and the actions (their smoothness). MimicEvaluator keeps nine, the other seven
    only to write the predicted motions to a file every few evaluations (save_predicted_motion_lib_every), which no tool
    of Nebenan reads; it wrote 0.67 GB at every third evaluation, 31 GB in all for training 6. With 450 values a step
    instead of 103, the 301 steps of the about 12 000 pieces of training 8d took 6.5 GB of the 12 of the card besides
    the 4.7 GB of the motions (17 December 2026). Which motions are lost and how far the bodies were from the motion
    come from the failure components step by step, as before; the logged metrics are the same."""

    KEPT = ('rigid_body_pos',)

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        if self.config.save_predicted_motion_lib_every is not None:
            raise ValueError('LeanMimicEvaluator keeps too little to save the predicted motions: set '
                             'save_predicted_motion_lib_every to None')

    def _add_robot_state_metrics(self, metrics, num_motions, motion_num_frames, max_eval_steps):
        state = self.env.simulator.get_robot_state()
        for key, shape in state.get_shape_mapping(flattened=True).items():
            if key in self.KEPT:
                metrics[key] = MotionMetrics(num_motions, motion_num_frames, max_eval_steps,
                                             num_sub_features=shape[0], device=self.device)
