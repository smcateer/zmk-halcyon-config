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
