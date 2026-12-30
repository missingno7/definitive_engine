import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from inspect_poses import inspect


class Coverage(unittest.TestCase):
    def setUp(self):
        self.parts = [
            dict(object="actor", pose=pose, variant="left", order=order, role=role, asset=1)
            for pose, roles in [("a", ["arm", "body"]), ("b", ["body", "arm"]), ("c", ["body"])]
            for order, role in enumerate(roles)
        ]
        self.steps = [dict(object="actor", clip="hit", variant="left", step=i, pose=pose,
                           observed_ticks=count) for i, (pose, count) in enumerate([("a", 2), ("b", 0)])]

    def test_partial_replay(self):
        report = inspect(self.parts, self.steps)
        self.assertEqual(report["table_poses"], 3)
        self.assertEqual(report["referenced_poses"], 2)
        self.assertEqual(report["observed_ticks"], 2)
        self.assertEqual(report["unobserved_steps"], [("actor", "hit", 1, "left")])
        self.assertEqual(len(report["draw_orders"]), 2)
        self.assertEqual(report["assets_with_multiple_roles"][0]["roles"], ["arm", "body"])

    def test_mismatched_evidence(self):
        for change in (dict(variant="right"), dict(object="other"), dict(pose="unknown"),
                       dict(step=0), dict(observed_ticks=-1)):
            with self.subTest(change=change), self.assertRaises(ValueError):
                inspect(self.parts, [self.steps[0], {**self.steps[1], **change}])
        with self.assertRaises(ValueError):
            inspect(self.parts[1:], self.steps)


if __name__ == "__main__":
    unittest.main()
