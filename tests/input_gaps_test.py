import io
import json
import os
import stat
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
import diagnostic
import suspend
import half_sleep as half
import input_capture
import result_log
from hardware_spec import BUILTINS, builtin_spec, load_spec

plan = g.validate_steps(load_spec(root / "routines/kyria.json")["steps"])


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


class HalfSleepTest(unittest.TestCase):
    def test_link_and_stagger(self):
        a = dict(slot0=12, slot1=42, lost1=3)
        self.assertEqual(half.source(a, dict(a, slot1=44)), 1)
        with self.assertRaises(ValueError):
            half.source(a, dict(a, slot0=14, slot1=44))
        self.assertFalse(half.check_wait(a, a, 1, 7190))
        self.assertTrue(half.check_wait(a, dict(a, lost1=4), 1, 7205))
        for row, t in [(dict(a, lost1=4), 300), (dict(a, slot1=44), 7200),
                       (dict(a, lost1=5), 7200), (a, 7400)]:
            with self.assertRaises((TimeoutError, ValueError)):
                half.check_wait(a, row, 1, t)

    def test_battery_refresh(self):
        a = dict(boot=4, mouseLost=0, mouseLink=1, mouseBattery=65, mouseSampleMs=2**32-100)
        b = dict(a, mouseSampleMs=899900)
        self.assertTrue(half.refreshed(a, b))
        for bad in (a, dict(b, mouseLost=1), dict(b, boot=5), dict(b, mouseBattery=-1)):
            self.assertFalse(half.refreshed(a, bad))

    def test_outputs(self):
        self.assertTrue(half.matches("left", [["down", "KEY_V"], ["up", "KEY_V"]]))
        self.assertFalse(half.matches("right", [["down", "KEY_Y"]]))
        self.assertTrue(half.matches("right dial", [["wheel", -.5]]))
        self.assertFalse(half.matches("ball", [["wheel", 1]]))
        chord = [[op, k] for op in ("down", "up")
                 for k in ("KEY_LEFTMETA", "KEY_LEFTCTRL", "KEY_RIGHT")]
        self.assertTrue(half.matches("left dial", chord))
        self.assertFalse(half.matches("left dial", chord[:-1]))

    def test_staggered_run(self):
        from types import SimpleNamespace
        now = 0
        rows = []
        state = dict(fw="865448e", boot=1, ms=0, pending=0, errors=0, drops=0, reset=0,
                     suspend=0, detach=0, ready=1, selected=1, slot0=0, slot1=0,
                     lost0=0, lost1=0, mouseLink=1, mouseLost=0, mouseSampleMs=5,
                     mouseBattery=60, mouseRx=0)

        def advance(seconds):
            nonlocal now
            now += seconds
            state.update(ms=now*1000, lost1=int(now >= 7205), lost0=int(now >= 7805),
                         mouseSampleMs=5+(now//900)*900000)

        def reply(*args):
            return ("WAKE1 "+" ".join(f"{k}={v}" for k,v in state.items())).encode()

        def act(capture, step, log, wake):
            if step == "ball":
                state["mouseRx"] += 12
            else:
                state["slot1" if step.startswith("left") else "slot0"] += 2
            return True

        port = SimpleNamespace(write=lambda cmd: self.assertEqual(cmd, b"WAKE\n"),
                               read_until=reply)
        with patch.object(half.time, "monotonic", lambda: now), patch.object(half.time, "sleep", advance), \
                patch.object(half, "sleep_clock", return_value=0), patch.object(half, "confirm"), \
                patch.object(half, "action", act), patch.object(half, "wait_for_release"), \
                redirect_stdout(io.StringIO()):
            self.assertEqual(half.run(SimpleNamespace(ecodes=None), [], port, lambda k, **v: rows.append((k,v))), 0)
        self.assertEqual([r["side"] for k,r in rows if k=="disconnect"], ["left", "right"])
        self.assertTrue(rows[-1][1]["refreshed"])


class SuspendTest(unittest.TestCase):
    def test_parse(self):
        raw = "WAKE1 fw=fe7bdb0 boot=77 ms=4294967295 pending=1 mouseBattery=-1"
        self.assertEqual(suspend.parse_snapshot(raw)["mouseBattery"], -1)
        for bad in ("ERR", "BUSY", "", raw.split(" pending")[0]):
            with self.assertRaises(ValueError):
                suspend.parse_snapshot(bad)

    def test_resume_device_paths(self):
        with patch.object(suspend, "usb_parent", return_value="dongle"), \
                patch.object(Path, "glob", side_effect=[[Path("event2")], [Path("ttyACM0")]]):
            self.assertEqual(suspend.interfaces("dongle", "input", "event*"), ["/dev/input/event2"])
            self.assertEqual(suspend.interfaces("dongle", "tty", "ttyACM*"), ["/dev/ttyACM0"])

    def test_suspend_duration(self):
        # 1800 seconds asleep, 3 seconds awake. Only the former should count.
        with patch.object(suspend.time, "clock_gettime", side_effect=[100, 1903]), \
                patch.object(suspend.time, "monotonic", side_effect=[90, 93]):
            origin = suspend.sleep_clock()
            self.assertEqual(suspend.sleep_clock() - origin, 1800)

    def test_kernel_filter(self):
        from types import SimpleNamespace as NS
        lines = ["0 kernel: PM: suspend entry (deep)", "1 kernel: PM: suspend exit",
                 "2 kernel: usb 1-2.3: reset full-speed USB device number 7 using xhci_hcd",
                 "3 kernel: usb 1-2.4: USB disconnect", "4 kernel: unrelated"]
        with patch.object(suspend.subprocess, "run", return_value=NS(stdout="\n".join(lines))):
            self.assertEqual(suspend.kernel_events(0, "1-2.3"), [
                ("0", "PM: suspend entry (deep)"), ("1", "PM: suspend exit"),
                ("2", "usb 1-2.3: reset full-speed USB device number 7")])

    def test_reconnect(self):
        from types import SimpleNamespace as NS
        rows = []
        device = NS(read=lambda: [], close=lambda: None)
        api = NS(InputDevice=lambda path: device, ecodes=None)
        # Gone, then present without CDC, then a different tty. A transient
        # serial failure must not prevent later evidence from being recorded.
        nodes = [[], [], ["event1"], ["ttyACM1"], ["event2"], ["ttyACM2"], ["event2"], ["ttyACM2"]]
        state = dict(idVendor="abc", idProduct="def")
        with patch.object(suspend, "usb_state", side_effect=[dict.fromkeys(state), state, state, state, state]), \
                patch.object(suspend, "interfaces", side_effect=nodes), \
                patch.object(suspend, "snapshot", side_effect=[OSError("offline"), {"boot": 10}, {"boot": 10}]), \
                patch.object(suspend.time, "monotonic", side_effect=[0, 0, 10, 20, 40, 60]), \
                patch.object(suspend.time, "sleep"):
            suspend.observe(api, None, None, ("abc", "def"), lambda k, **v: rows.append(k))
        self.assertEqual(rows.count("unavailable"), 2)
        self.assertEqual(rows.count("dongle"), 2)
        self.assertEqual(rows.count("linux"), 4)


class Test(unittest.TestCase):
    def test_diagnostic_trace(self):
        self.assertEqual(len(diagnostic.addresses), 68)
        self.assertEqual(len(set(diagnostic.fitted)), 60)
        self.assertEqual(set(diagnostic.addresses.values()) - set(diagnostic.fitted),
                         {f"{side}D{i}" for side in "LR" for i in range(1, 5)})
        edge = diagnostic.decode("K 17 255 65 0 1 0")
        self.assertEqual((edge["key"], edge["cancel"]), ("M5", 1))
        self.assertEqual(diagnostic.decode("M 18 255 3 -4 1 -2")["frame"], [3, -4, 1, -2])
        self.assertEqual(diagnostic.decode("R 19 1 1 -18 0 -1")["ticks"], -1)

    def test_diagnostic_probe(self):
        events = [[edge, key] for key in ("KEY_F13", "KEY_MUTE", "BTN_MIDDLE")
                  for edge in ("down", "up")]
        events += [["move", 12, -9], ["wheel", 7/120], ["pan", -7/120]]
        self.assertTrue(diagnostic.check_probe(events))
        for i in range(len(events)):
            self.assertFalse(diagnostic.check_probe(events[:i] + events[i+1:]))
        self.assertFalse(diagnostic.check_probe(events[:-1] + [["pan", 7/120]]))
        self.assertFalse(diagnostic.check_probe(events + [["down", "KEY_T"]]))

    def test_ctrl_ownership(self):
        def edge(code, down, report):
            return (0, ["down" if down else "up", code], report)
        ctrl = edge("KEY_LEFTCTRL", True, 1)
        shift = edge("KEY_LEFTSHIFT", True, 2)
        release = edge("KEY_LEFTSHIFT", False, 5)
        up = edge("KEY_LEFTCTRL", False, 6)
        tap = [edge("KEY_F13", True, 3), edge("KEY_F13", False, 4)]
        plain = [edge("KEY_F13", True, 7), edge("KEY_F13", False, 8)]
        first = [ctrl, shift, *tap, release, up, *plain]
        last = [ctrl, shift, (0, release[1], 3), (0, tap[0][1], 4), (0, tap[1][1], 5), up, *plain]
        self.assertTrue(diagnostic.check_recovery("FIRST", first))
        self.assertTrue(diagnostic.check_recovery("LAST", last))
        self.assertFalse(diagnostic.check_recovery("FIRST", last))
        self.assertFalse(diagnostic.check_recovery("FIRST", [ctrl, shift, up, *tap, release, *plain]))

    def test_recovery_reports(self):
        rows = [("down", "KEY_F13", 1), ("down", "KEY_LEFTCTRL", 1),
                ("up", "KEY_LEFTCTRL", 2), ("up", "KEY_F13", 2),
                ("down", "KEY_F13", 3), ("up", "KEY_F13", 4),
                ("down", "BTN_MIDDLE", 5), ("up", "BTN_MIDDLE", 6),
                ("down", "BTN_MIDDLE", 7), ("up", "BTN_MIDDLE", 8)]
        events = [(0, [action, key], group) for action, key, group in rows]
        for command in ("FAIL", "LOSS"):
            self.assertTrue(diagnostic.check_recovery(command, events))
            self.assertTrue(diagnostic.check_recovery(command, events[6:] + events[:6]))
            for i in range(len(events)):
                self.assertFalse(diagnostic.check_recovery(command, events[:i] + events[i+1:]))
            self.assertFalse(diagnostic.check_recovery(command, events + [(0, ["wheel", 1], 9)]))

    def test_recovery_requires_exactly_one_injected_error(self):
        from types import SimpleNamespace as NS
        for deltas, failures in [([0, 0, 1, 0], []), ([0, 0, 0, 0], ["FAIL"]),
                                 ([0, 0, 2, 1], ["FAIL", "LOSS"])]:
            counters = [(0, 7)]
            capture = NS(events=[], held=set(), read=lambda timeout: None)

            def request(command, end):
                if command == "STATUS":
                    counters.append((0, counters[-1][1] + deltas[len(counters) - 1]))
                return command + " 0"

            rows = []
            with patch.object(diagnostic, "check_recovery", return_value=True), \
                    patch.object(diagnostic.time, "monotonic", side_effect=range(8)), \
                    redirect_stdout(io.StringIO()):
                result = diagnostic.recovery_run(request, capture, lambda **r: rows.append(r), counters)
            self.assertEqual(result, bool(failures))
            self.assertEqual(rows[-1]["failed"], failures)

    def test_result_logs(self):
        with TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            log_dir = tmp / "logs"
            with patch.object(result_log, "LOG_DIR", log_dir), patch.object(result_log, "datetime") as clock:
                clock.now.return_value = datetime(2027, 1, 1, 11, 26, 23)
                expected = log_dir / "20270101112623-physical.jsonl"
                with result_log.open_result_log("physical") as out:
                    self.assertEqual(Path(out.name), expected)
                    out.write('{"status":"pass"}\n')
                self.assertEqual(expected.read_text(), '{"status":"pass"}\n')
                self.assertEqual(expected.stat().st_mode & 0o777, 0o600)
                with self.assertRaises(FileExistsError):
                    result_log.open_result_log("physical")
                with result_log.open_result_log("maps") as out:
                    self.assertEqual(Path(out.name), log_dir / "20270101112623-maps.jsonl")
                clock.now.return_value = datetime(2027, 1, 1, 11, 26, 24)
                with result_log.open_result_log("physical") as out:
                    self.assertEqual(Path(out.name), log_dir / "20270101112624-physical.jsonl")
                self.assertEqual(expected.read_text(), '{"status":"pass"}\n')

    def test_sudo_log_ownership(self):
        with TemporaryDirectory() as tmp:
            log_dir = Path(tmp) / "logs"
            changes = []
            real_fstat = os.fstat

            def record_chown(fd, uid, gid):
                changes.append((stat.S_ISDIR(real_fstat(fd).st_mode), uid, gid))

            with patch.object(result_log, "LOG_DIR", log_dir), \
                 patch.dict(os.environ, {"SUDO_UID": "1234", "SUDO_GID": "5678"}), \
                 patch.object(os, "geteuid", return_value=0), \
                 patch.object(os, "fstat", return_value=type("Stat", (), {"st_uid": 0})()), \
                 patch.object(os, "fchown", side_effect=record_chown):
                with result_log.open_result_log("physical") as out:
                    out.write("{}\n")
                self.assertEqual(changes, [(True, 1234, 5678), (False, 1234, 5678)])
                changes.clear()
                # An existing directory owned by the user need not be changed.
                with patch.object(os, "fstat", return_value=type("Stat", (), {"st_uid": 1234})()):
                    with result_log.open_result_log("smoke"):
                        pass
                self.assertEqual(changes, [(False, 1234, 5678)])
                changes.clear()
                with patch.object(os, "geteuid", return_value=1234):
                    with result_log.open_result_log("maps"):
                        pass
                self.assertEqual(changes, [])
                with patch.dict(os.environ, {}, clear=True):
                    with result_log.open_result_log("timing"):
                        pass
                self.assertEqual(changes, [])

    def test_log_directory_symlink_rejected(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "actual").mkdir()
            (root / "logs").symlink_to(root / "actual", target_is_directory=True)
            with patch.object(result_log, "LOG_DIR", root / "logs"):
                with self.assertRaises(OSError):
                    result_log.open_result_log("physical")
            self.assertEqual(list((root / "actual").iterdir()), [])

    def test_offline_checks_do_not_create_logs(self):
        with TemporaryDirectory() as tmp:
            log_dir = Path(tmp) / "logs"
            with patch.object(result_log, "LOG_DIR", log_dir), redirect_stdout(io.StringIO()):
                with patch.object(sys, "argv", [g.__file__, str(root/"routines/kyria.json"), "--check"]):
                    self.assertEqual(g.main(), 0)
                with patch.object(sys, "argv", [g.__file__, str(root/"routines/replay.json"), "--check"]):
                    self.assertEqual(g.main(), 0)
                self.assertFalse(log_dir.exists())

    def test_spec_dispatch(self):
        import replay
        with patch.object(g, "ROOT", Path.cwd().resolve()), redirect_stdout(io.StringIO()):
            with patch.object(g, "run_guided", return_value=0) as guided:
                with patch.object(sys, "argv", [g.__file__, str(root/"routines/physical-load.json")]):
                    self.assertEqual(g.main(), 0)
                guided.assert_called_once_with(load_spec(root/"routines/physical-load.json")["steps"], "physical")
            with patch.object(replay, "run", return_value=0) as automatic:
                with patch.object(sys, "argv", [g.__file__, str(root/"routines/maps.json")]):
                    self.assertEqual(g.main(), 0)
                automatic.assert_called_once_with(load_spec(root/"routines/maps.json")["cases"], "maps")

    def test_builtin_dispatch(self):
        import replay
        with patch.object(g, "ROOT", Path.cwd().resolve()), redirect_stdout(io.StringIO()):
            for name in BUILTINS:
                spec = builtin_spec(name)
                runner, kind = (g, "run_guided") if "steps" in spec else (replay, "run")
                with patch.object(runner, kind, return_value=0) as run:
                    with patch.object(sys, "argv", [g.__file__, "--" + name]):
                        self.assertEqual(g.main(), 0)
                    run.assert_called_once_with(spec.get("steps", spec.get("cases")), spec["type"])

    def test_generated_specs_are_fresh(self):
        for name, count in (("stress", 82), ("timing", 36), ("boundaries", 60), ("usb", 6)):
            first = builtin_spec(name)
            self.assertEqual(len(first["cases"]), count)
            self.assertEqual(first, builtin_spec(name))
            first["cases"].clear()
            self.assertEqual(len(builtin_spec(name)["cases"]), count)

    def test_cli_help_and_conflicting_options(self):
        for args in ([], ["--help"]):
            result = subprocess.run([sys.executable, g.__file__, *args], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0)
            self.assertTrue(all("--" + name in result.stdout for name in BUILTINS))
        for args in (["--physical", "--stress"], ["--physical", str(root/"routines/maps.json")],
                     ["--check"], ["--list", "--check"]):
            result = subprocess.run([sys.executable, g.__file__, *args], capture_output=True, text=True)
            self.assertEqual(result.returncode, 2)
        with TemporaryDirectory() as tmp:
            for flag in ("--timing", "--diagnostics", "--stress", "--physical"):
                result = subprocess.run([sys.executable, g.__file__, flag, "--check"],
                                        cwd=tmp, capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(list(Path(tmp).iterdir()), [])

    def test_invalid_spec_and_root(self):
        with TemporaryDirectory() as tmp:
            p = Path(tmp) / "spec.json"
            for bad in [[], {"steps": []}, {"type": "../outside", "steps": []},
                        {"type": "physical", "steps": [], "cases": []}, {"type": "", "cases": []}]:
                p.write_text(json.dumps(bad))
                with self.assertRaises(ValueError):
                    load_spec(p)
            with patch.object(g, "ROOT", Path(tmp)), patch.object(sys, "argv", [g.__file__, str(root/"routines/kyria.json")]):
                with self.assertRaisesRegex(ValueError, "repository root"):
                    g.main()

    def test_replay_port_discovery(self):
        import halcyon_devices as hd
        with TemporaryDirectory() as tmp:
            devdir = Path(tmp)
            for name in ("ttyACM0", "ttyACM2", "ttyACM9"):
                (devdir/name).touch()
            def parent(kind, path):
                if Path(path).name in ("event4", "event5", "ttyACM2"):
                    return Path("selected")
                if Path(path).name in ("event6", "ttyACM0"):
                    return Path("other")
                raise ValueError("No USB parent")
            with patch.object(hd, "usb_parent", parent):
                self.assertEqual(hd.discover_replay_port(["/dev/input/event4", "/dev/input/event5"], devdir),
                                 str(devdir/"ttyACM2"))
                with self.assertRaisesRegex(ValueError, "same USB"):
                    hd.discover_replay_port(["/dev/input/event4", "/dev/input/event6"], devdir)
                (devdir/"ttyACM2").unlink()
                with self.assertRaisesRegex(ValueError, "Found 0 serial ports"):
                    hd.discover_replay_port(["/dev/input/event4", "/dev/input/event5"], devdir)

    def test_mute_alias(self):
        from types import SimpleNamespace as NS
        codes = NS(EV_KEY=1, EV_REL=2, EV_SYN=0, SYN_REPORT=0, SYN_DROPPED=3, keys={})
        for alias in (["KEY_MIN_INTERESTING", "KEY_MUTE"], ("KEY_MUTE", "KEY_MIN_INTERESTING"),
                      "KEY_MIN_INTERESTING", "KEY_MUTE"):
            codes.keys[113] = alias
            dev = NS(fd=1, read=lambda: [
                NS(type=1, code=113, value=1, timestamp=lambda: 1),
                NS(type=0, code=0, timestamp=lambda: 1),
                NS(type=1, code=113, value=0, timestamp=lambda: 2),
                NS(type=0, code=0, timestamp=lambda: 2)])
            capture = diagnostic.Capture([dev], codes)
            with patch.object(input_capture, "select", return_value=([dev], [], [])):
                capture.read(0)
            self.assertEqual(capture.events, [(1, ["down", "KEY_MUTE"], 1),
                                              (2, ["up", "KEY_MUTE"], 2)])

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
        output = subprocess.check_output([sys.executable, g.__file__, "--stream"], text=True, input=data)
        self.assertIn("100.0 frames/s", output)


if __name__ == "__main__":
    unittest.main()
