"""Run the portable resolver and the dongle worker with a mock workqueue."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as temp:
    for header in ("zephyr/kernel.h", "zmk/split/transport/central.h", "zmk/events/sensor_event.h"):
        path = Path(temp) / header
        path.parent.mkdir(parents=True, exist_ok=True)
        path.touch()
    for name in ("input", "split"):
        exe = Path(temp) / name
        subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2",
                        "-fsanitize=undefined", "-fno-sanitize-recover=all", "-I", temp,
                        root / f"tests/{name}_test.c", "-o", exe], check=True)
        subprocess.run([exe], check=True)
