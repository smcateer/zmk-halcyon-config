"""Read the common physical/replay test specification."""
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]


def load_spec(path):
    spec = json.loads(Path(path).read_text(encoding="utf-8"))
    if not isinstance(spec, dict) or set(spec) not in ({"type", "steps"}, {"type", "cases"}):
        raise ValueError("Expected a spec object with 'type' and either 'steps' or 'cases'")
    test_type = spec["type"]
    if not isinstance(test_type, str) or not re.fullmatch(r"[a-z0-9][a-z0-9_-]{0,63}", test_type):
        raise ValueError("Test type must be a lowercase identifier using letters, digits, hyphens or underscores")
    return spec
