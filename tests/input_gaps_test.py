import io
import json
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch
from contextlib import redirect_stdout
from datetime import datetime
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "scripts"))
import input_gaps as g
import input_capture
import result_log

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
    def test_result_logs(self):
        with TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            log_dir = tmp / "logs"
            with patch.object(result_log, "LOG_DIR", log_dir), patch.object(result_log, "datetime") as clock:
                clock.now.return_value = datetime(2027, 1, 1, 11, 3, 4, 123456)
                expected = log_dir / "run-physical-load-20270101-110304-123456.jsonl"
                with result_log.open_result_log("run", "routines/physical-load.json") as out:
                    self.assertEqual(Path(out.name), expected)
                    out.write('{"status":"pass"}\n')
                self.assertEqual(expected.read_text(), '{"status":"pass"}\n')
                self.assertEqual(expected.stat().st_mode & 0o777, 0o600)
                with self.assertRaises(FileExistsError):
                    result_log.open_result_log("run", "routines/physical-load.json")
                clock.now.return_value = datetime(2027, 1, 1, 11, 3, 4, 123457)
                with result_log.open_result_log("run", "routines/physical-load.json") as out:
                    self.assertNotEqual(Path(out.name), expected)
                with result_log.open_result_log("replay", "routines/maps.json") as out:
                    self.assertEqual(Path(out.name), log_dir / "replay-maps-20270101-110304-123457.jsonl")
                override = tmp / "custom" / "trial.jsonl"
                with result_log.open_result_log("replay", "routines/maps.json", override) as out:
                    self.assertEqual(Path(out.name), override)
                with self.assertRaises(FileExistsError):
                    result_log.open_result_log("replay", "routines/maps.json", override)
                self.assertEqual(expected.read_text(), '{"status":"pass"}\n')

    def test_offline_checks_do_not_create_logs(self):
        import replay
        with TemporaryDirectory() as tmp:
            log_dir = Path(tmp) / "logs"
            with patch.object(result_log, "LOG_DIR", log_dir), redirect_stdout(io.StringIO()):
                with patch.object(sys, "argv", [g.__file__, "--check", str(root/"routines/kyria.json")]):
                    self.assertEqual(g.main(), 0)
                with patch.object(sys, "argv", [replay.__file__, str(root/"routines/replay.json"), "--check"]):
                    self.assertEqual(replay.main(), 0)
                self.assertFalse(log_dir.exists())

    def test_left_alias(self):
        import replay
        from types import SimpleNamespace as NS
        codes = NS(EV_KEY=1, EV_REL=2, EV_SYN=0, SYN_REPORT=0, SYN_DROPPED=3, keys={})
        for alias in (("BTN_LEFT", "BTN_MOUSE"), ["BTN_MOUSE", "BTN_LEFT"], "BTN_LEFT"):
            codes.keys[272] = alias
            dev = NS(fd=1, read=lambda: [NS(type=1, code=272, value=1, timestamp=lambda: 1), NS(type=0, code=0, timestamp=lambda: 1)])
            with patch.object(input_capture, "select", return_value=([dev], [], [])):
                self.assertEqual(g.Reader([dev], codes).read(0), [(1, "BTN_LEFT")])
            with patch.object(input_capture, "select", return_value=([dev], [], [])):
                capture = replay.Capture([dev], codes)
                capture.read(0)
                self.assertEqual(capture.events, [(1, ["down", "BTN_LEFT"], 1)])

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

    def test_halcyon_discovery(self):
        import halcyon_devices as hd
        from tempfile import TemporaryDirectory
        from types import SimpleNamespace as NS
        c = NS(EV_KEY=1, EV_REL=2, KEY_ESC=1, KEY_ENTER=28, KEY_V=47,
               BTN_LEFT=272, REL_X=0, REL_Y=1)
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            nodes = {str(root/f"event{i}"): root/f"usb{i//2}" for i in range(4)}
            k, m, other, mouse = nodes
            def device(path):
                caps = {1: [1, 28, 47]} if path in (k, other) else {1: [272], 2: [0, 1]}
                return NS(name="HID", capabilities=lambda: caps, close=lambda: None)
            api = NS(ecodes=c, list_devices=lambda: list(nodes), InputDevice=device)
            with patch.object(hd, "usb_parent", lambda kind, path: nodes[path]):
                with self.assertRaises(ValueError):
                    hd.discover_halcyon(api, None, root)
                (root/"usb-Halcyon-event-kbd").symlink_to(k)
                self.assertEqual(hd.discover_halcyon(api, None, root), [k, m])
                (root/"HALCYON-event-mouse").symlink_to(mouse)
                with self.assertRaises(ValueError):
                    hd.discover_halcyon(api, None, root)
                self.assertEqual(hd.discover_halcyon(api, nodes[other], root), [other, mouse])
                del nodes[m]
                with self.assertRaises(ValueError):
                    hd.discover_halcyon(api, nodes[k], root)

    def test_legacy(self):
        data = "".join(f"(EV_REL) (REL_X)\ntime {t:.3f}, SYN_REPORT\n" for t in [1, 1.01])
        output = subprocess.check_output([sys.executable, g.__file__], text=True, input=data)
        self.assertIn("100.0 frames/s", output)


if __name__ == "__main__":
    unittest.main()
