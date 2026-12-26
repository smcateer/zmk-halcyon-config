"""Exercise production formatting, text worker and battery policy with mock ZMK I/O."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    for header in ("zephyr/kernel.h", "zephyr/sys/printk.h", "zmk/split/central.h",
                   "zmk/events/keycode_state_changed.h", "zmk/events/position_state_changed.h",
                   "zmk/hid.h", "dt-bindings/zmk/keys.h", "kyria_build_info.h"):
        path = Path(tmp) / header
        path.parent.mkdir(exist_ok=True, parents=True)
        path.touch()
    exe = Path(tmp) / "test"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", tmp,
                    root / "tests/status_test.c", "-o", exe], check=True)
    subprocess.run([exe], check=True)
