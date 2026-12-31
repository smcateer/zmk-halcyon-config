import json
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/"scripts"))
import replay

cases = replay.load(root/"routines/replay.json")
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    stress = path/"stress.json"
    stress.write_bytes(subprocess.check_output([sys.executable,root/"scripts/replay_stress.py"]))
    cases += replay.load(stress)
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
