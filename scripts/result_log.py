"""Open private, non-overwriting hardware-test result logs."""
from datetime import datetime
import os
from pathlib import Path

LOG_DIR = Path(__file__).resolve().parents[1] / "logs"


def open_result_log(kind, plan, output=None):
    if output is None:
        stamp = datetime.now().strftime("%Y%m%d-%H%M%S-%f")
        path = LOG_DIR / f"{kind}-{Path(plan).stem}-{stamp}.jsonl"
    else:
        path = Path(output)
    path.parent.mkdir(parents=True, exist_ok=True)
    return open(path, "x", encoding="utf-8",
                opener=lambda name, flags: os.open(name, flags, 0o600))
