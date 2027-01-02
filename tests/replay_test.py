from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/"scripts"))
import replay
from hardware_spec import load_spec, builtin_spec

cases = replay.validate_cases(load_spec(root/"routines/replay.json")["cases"])
cases += replay.validate_cases(load_spec(root/"routines/maps.json")["cases"])
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    stress_spec = builtin_spec("stress")
    assert stress_spec["type"] == "stress"
    cases += replay.validate_cases(stress_spec["cases"])
    for c in cases:
        rows = replay.compile_case(c)
        times = [r[0]*1000+15 for r in rows]
        events = list(enumerate(c["expected"]))
        assert replay.assess(c, events, times)["passed"]
        assert not replay.assess(c, events+[(99999,["down","KEY_F"])], times)["passed"]
    for name in ("zephyr/init.h","zephyr/kernel.h","zephyr/drivers/uart.h","zephyr/sys/printk.h",
                 "zmk/events/position_state_changed.h","zmk/events/sensor_event.h",
                 "zmk/ble_mouse_host.h","zmk/keymap.h","zmk/endpoints.h"):
        (path/name).parent.mkdir(parents=True,exist_ok=True)
        (path/name).touch()
    exe=path/"replay"
    subprocess.run(["cc","-Wall","-Werror","-std=c11","-I",tmp,root/"tests/replay_test.c",
                    "-o",exe],check=True)
    subprocess.run([exe],check=True)
print(len(cases),"plans compiled and comparison checks passed")

for name, count in (("timing", 36), ("boundaries", 60), ("usb", 6)):
    spec = builtin_spec(name)
    assert spec["type"] == name and len(spec["cases"]) == count
    assert len(replay.validate_cases(spec["cases"])) == count
    for case in spec["cases"]:
        assert len(replay.compile_case(case)) <= 1024
release = [["up","KEY_RIGHT"],["up","KEY_LEFTCTRL"],["up","KEY_LEFTMETA"]]
actual = release[1:] + release[:1]
assert replay.equivalent(release,actual,[1,1,1])
assert not replay.equivalent(release,actual,[1,1,2])
assert not replay.equivalent(release,actual[:-1]+[actual[0]],[1,1,1])
assert not replay.equivalent([["up","A"],["down","B"]],[["down","B"],["up","A"]],[1,1])

# The release must precede STOP and a fresh physical V must still work.
from unittest.mock import Mock, patch
from types import SimpleNamespace

def simulate_abort(mode, status="5 1", release=True, key="KEY_V"):
    clock = SimpleNamespace(now=0)
    capture = SimpleNamespace(events=[], held=set())
    link = Mock()
    replies = iter(["3 1", status])
    link.ask.side_effect = lambda cmd, *args: next(replies) if cmd == "?" else "OK"

    def read(wait):
        clock.now += wait
        if not wait:
            return
        if not capture.events:
            capture.events.append((0, ["down", "BTN_LEFT"], 1))
            capture.held.add(1)
        elif len(capture.events) == 1 and release:
            capture.events.append((.755, ["up", "BTN_LEFT"], 2))
            capture.held.clear()
        elif len(capture.events) == 2 and wait == .05:
            capture.events.extend([(2, ["down", key], 3), (2.1, ["up", key], 4)])

    capture.read = read
    with patch.object(replay.time, "monotonic", lambda: clock.now), \
            patch.object(replay.time, "sleep"), patch.object(replay, "arm"):
        result = replay.interruption(link, capture, mode)
        link.ask.assert_called_with("STOP")
        return result["passed"]

for mode in ("manual", "timeout"):
    assert simulate_abort(mode)
    for fault in ({"release": False}, {"status": "4 2"}, {"key": "KEY_F"}):
        try:
            simulate_abort(mode, **fault)
        except OSError:
            continue
        raise AssertionError(fault)
