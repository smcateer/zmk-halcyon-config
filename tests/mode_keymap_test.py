"""Ensure every mode can select every other one and check the actual tap bindings."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "scripts"))
from render_kyria import LAYERS, read_layer
from generate_layout import load_layout, positions

source = (root / "config/halcyon_kyria.keymap").read_text()
names = ["BASE", "MNUM", "NUM", "FUNC", "NAV", "SYM"]
assert re.findall(r"^        (\w+_layer) \{", source, re.M) == list(LAYERS)
assert not re.search(r"&(sl|mo|tog|to)\s", source)
ids = positions(load_layout())
layers = {}
for index, (name, layer) in enumerate(zip(names, LAYERS)):
    assert re.search(rf"^#define {name}\s+{index}$", source, re.M)
    bindings, sensors = read_layer(source, layer)
    assert all(item.startswith("&kyria_encoder_rot ") for item in sensors[:2])
    layers[name] = bindings


def resolve(name, pos):
    action = layers[name][pos]
    return layers["BASE"][pos] if action == "&trans" else action


selectors = {ids[a]: mode for a, mode in {"LL1":"FUNC", "LL2":"NUM", "LL4":"NAV", "RL4":"SYM"}.items()}
for name in names:
    for pos, target in selectors.items():
        assert resolve(name, pos) == "&mode " + target
    assert resolve(name, ids["LU1"]) == "&mode_toggle BASE"
    assert resolve(name, ids["M7"]) == "&mode_toggle MNUM"
    if name in selectors.values():
        assert resolve(name, ids["LT0"]) == "&mode_toggle " + name
    for pos in [ids[f"{side}L{i}"] for side in "LR" for i in range(5)]:
        assert resolve(name, pos) == layers["BASE"][pos]

# The same RT4 distinguishes all four temporary maps in hardware tests.
assert resolve("NUM", ids["RT4"]) == "&kp N7"
assert resolve("FUNC", ids["RT4"]) == "&kp F7"
assert resolve("NAV", ids["RT4"]) == "&enc ENC_MODE_RIGHT_NAV_PAGE HOME"
assert resolve("SYM", ids["RT4"]) == "&kp LESS_THAN"
assert resolve("MNUM", ids["LT4"]) == "&kp N7"
assert resolve("NAV", ids["RM3"]) == "&kp DOWN"
for addr, report in (("LT1", "PERFORMANCE"), ("LT2", "EM06"), ("LT3", "FIRMWARE"), ("LT4", "BATTERY")):
    assert resolve("FUNC", ids[addr]) == "&kyria_status STATUS_" + report
assert resolve("BASE", ids["LT3"]) == "&kp F"
print("All thumb selectors, reset, M7, LT0, encoder routes and RT4 bindings passed")
