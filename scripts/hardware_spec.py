"""Read the common physical/replay test specification."""
import json
from pathlib import Path
import re

import replay_diagnostics
import replay_stress

ROOT = Path(__file__).resolve().parents[1]


def load_spec(path):
    return validate_spec(json.loads(Path(path).read_text(encoding="utf-8")))


def validate_spec(spec):
    if not isinstance(spec, dict) or set(spec) not in ({"type", "steps"}, {"type", "cases"}):
        raise ValueError("Expected a spec object with 'type' and either 'steps' or 'cases'")
    test_type = spec["type"]
    if not isinstance(test_type, str) or not re.fullmatch(r"[a-z0-9][a-z0-9_-]{0,63}", test_type):
        raise ValueError("Test type must be a lowercase identifier using letters, digits, hyphens or underscores")
    return spec


# The one registry used both for CLI help and for resolving built-in suites.
BUILTINS = {
    "physical": ("physical load and concurrent input (guided)",
                 lambda: load_spec(ROOT / "routines/physical-load.json")),
    "functional": ("short functional checks (guided)",
                   lambda: load_spec(ROOT / "routines/kyria.json")),
    "maps": ("interaction mapping checks (replay)",
             lambda: load_spec(ROOT / "routines/maps.json")),
    "smoke": ("functional smoke tests (replay)",
              lambda: load_spec(ROOT / "routines/replay.json")),
    "timing": ("timing boundaries and USB capacity (replay)",
               replay_diagnostics.generate),
    "boundaries": ("focused timing boundaries, 10 rounds (replay)",
                   lambda: replay_diagnostics.generate(rounds=10, only="boundaries")),
    "usb": ("focused USB capacity tests (replay)",
            lambda: replay_diagnostics.generate(only="usb")),
    "stress": ("extended deterministic stress tests (replay)",
               replay_stress.generate),
}


def builtin_spec(name):
    return validate_spec(BUILTINS[name][1]())
