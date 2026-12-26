"""Ensure every mode can select every other one and check the actual tap bindings."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "scripts"))
from render_kyria import LAYERS, read_layer

source = (root / "config/halcyon_kyria.keymap").read_text()
names = ["BASE", "MNUM", "NUM", "FUNC", "NAV", "SYM"]
assert re.findall(r"^        (\w+_layer) \{", source, re.M) == list(LAYERS)
assert not re.search(r"&(sl|mo|tog|to)\s", source)
layers = {}
for index, (name, layer) in enumerate(zip(names, LAYERS)):
    assert re.search(rf"^#define {name}\s+{index}$", source, re.M)
    bindings, sensors = read_layer(source, layer)
    assert all(item.startswith("&kyria_encoder_rot ") for item in sensors[:2])
    layers[name] = bindings


def resolve(name, pos):
    action = layers[name][pos]
    return layers["BASE"][pos] if action == "&trans" else action


selectors = {41: "FUNC", 42: "NUM", 44: "NAV", 45: "SYM"}
for name in names:
    for pos, target in selectors.items():
        assert resolve(name, pos) == "&mode " + target
    assert resolve(name, 31) == "&mode_toggle BASE"
    assert resolve(name, 58) == "&mode_toggle MNUM"
    if name in selectors.values():
        assert resolve(name, 0) == "&mode_toggle " + name
    for pos in range(40, 50):
        assert resolve(name, pos) == layers["BASE"][pos]

# The same RT4 distinguishes all four temporary maps in hardware tests.
assert resolve("NUM", 7) == "&kp N7"
assert resolve("FUNC", 7) == "&kp F7"
assert resolve("NAV", 7) == "&enc ENC_MODE_RIGHT_NAV_PAGE HOME"
assert resolve("SYM", 7) == "&kp LESS_THAN"
assert resolve("MNUM", 4) == "&kp N7"
assert resolve("NAV", 20) == "&kp DOWN"
print("All thumb selectors, reset, M8, LT0, encoder routes and RT4 bindings passed")
