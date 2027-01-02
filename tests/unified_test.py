"""Run the portable resolver and the dongle worker with a mock workqueue."""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as temp:
    for header in ("zephyr/random/random.h", "zmk/activity.h", "zmk/endpoints.h", "zmk/usb.h",
                   "zmk/split/central.h", "kyria_build_info.h", "zephyr/sys/printk.h", "zephyr/device.h", "zephyr/sys/atomic.h", "zephyr/bluetooth/conn.h",
                   "zmk/keymap.h", "zmk/events/keycode_state_changed.h", "dt-bindings/zmk/keys.h", "zmk/ble_mouse_host.h", "zmk/matrix.h", "zmk/events/position_state_changed.h",
                   "zephyr/kernel.h", "zmk/split/transport/central.h", "zmk/events/sensor_event.h"):
        path = Path(temp) / header
        path.parent.mkdir(parents=True, exist_ok=True)
        path.touch()
    for name in ("input", "split", "ingress", "metrics", "map"):
        exe = Path(temp) / name
        subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2",
                        "-fsanitize=undefined", "-fno-sanitize-recover=all", "-I", temp,
                        root / f"tests/{name}_test.c", "-o", exe], check=True)
        subprocess.run([exe], check=True)

    # Optional test against a checkout of the pinned ZMK fork.
    if "ZMK_APP" in os.environ:
        for header in ("zmk/behavior_queue.h", "zmk/behavior.h", "zephyr/logging/log.h",
                       "drivers/behavior.h"):
            path = Path(temp) / header
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()
        exe = Path(temp) / "queue"
        subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                        "-Wno-unused-parameter", "-I", temp, "-I", Path(os.environ["ZMK_APP"])/"src",
                        root/"tests/queue_test.c", "-o", exe], check=True)
        subprocess.run([exe], check=True)
