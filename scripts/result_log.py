"""Open private, non-overwriting hardware-test result logs."""
from datetime import datetime
import os
from pathlib import Path

LOG_DIR = Path("logs")


def open_result_log(test_type):
    stamp = datetime.now().strftime("%Y%m%d%H%M%S")
    path = LOG_DIR / f"{stamp}-{test_type}.jsonl"
    LOG_DIR.mkdir(exist_ok=True)
    return open(path, "x", encoding="utf-8",
                opener=lambda name, flags: os.open(name, flags, 0o600))
