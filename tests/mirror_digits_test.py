"""Compare just the digit taps, including taps on hold-tap bindings."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "scripts"))
from render_kyria import read_layer

source = (root / "config/halcyon_kyria.keymap").read_text()


def digits(layer):
    bindings, _ = read_layer(source, layer)
    result = {pos: action.split()[-1] for pos, action in bindings.items()
              if re.fullmatch(r"N[0-9]", action.split()[-1])}
    assert len(result) == 10 and set(result.values()) == {f"N{i}" for i in range(10)}, result
    return result


mirror = {right: total - right for start, total in [(6, 11), (18, 35), (34, 63)]
          for right in range(start, start + 6)}
expected = {mirror[pos]: digit for pos, digit in digits("num_layer").items()}
assert digits("mirror_num_layer") == expected, expected
