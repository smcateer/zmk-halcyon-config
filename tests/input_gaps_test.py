import io
import json
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch
from contextlib import redirect_stdout

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "scripts"))
import input_gaps as g

plan = g.load_plan(root / "routines/kyria.json")


class Feed:
    held = set()

    def __init__(self, *events):
        self.events = list(events)
        self.now = 0

    def read(self, timeout):
        self.now += timeout
        if self.events and self.events[0][0] <= self.now:
            return [self.events.pop(0)]
        return []


class Test(unittest.TestCase):
    def test_order(self):
        for gap, expected in [(.099, "pass"), (.1, "pass"), (.101, "fail")]:
            events = [(1, "KEY_V"), (1+gap, "KEY_W")]
            self.assertEqual(g.evaluate(plan[1], events)["status"], expected)
            self.assertEqual(g.evaluate(plan[1], events[::-1])["status"], "fail")

    def test_retry(self):
        f = Feed((.1, "KEY_ESC"), (.3, "KEY_R"), (.5, "BTN_MIDDLE"), (1, "KEY_ENTER"))
        out = io.StringIO()
        with patch.object(g.time, "monotonic", lambda: f.now), redirect_stdout(io.StringIO()):
            self.assertEqual(g.guide(f, [plan[2]], out), 0)
        self.assertEqual([json.loads(x)["status"] for x in out.getvalue().splitlines()],
                         ["fail", "pass"])

    def test_timing(self):
        f = Feed((.1, "MOVE"), (1, "KEY_T"), (3.9, "BTN_LEFT"), (4, "KEY_T"))
        with patch.object(g.time, "monotonic", lambda: f.now), redirect_stdout(io.StringIO()):
            events, reason = g.attempt(f, plan[3])
        self.assertIsNone(reason)
        self.assertEqual(len(events), 2)
        self.assertEqual(g.evaluate(plan[3], events)["status"], "fail")
        self.assertEqual(g.evaluate(plan[3], events*5)["status"], "pass")

    def test_no_input(self):
        f = Feed()
        with patch.object(g.time, "monotonic", lambda: f.now):
            self.assertEqual(g.attempt(f, plan[0]), ([], "no input"))

    def test_legacy(self):
        data = "".join(f"(EV_REL) (REL_X)\ntime {t:.3f}, SYN_REPORT\n" for t in [1, 1.01])
        output = subprocess.check_output([sys.executable, g.__file__], text=True, input=data)
        self.assertIn("100.0 frames/s", output)


if __name__ == "__main__":
    unittest.main()
