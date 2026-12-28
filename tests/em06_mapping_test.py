"""Protect the physical EM06 addresses across the driver, keymap and diagrams."""
import json
from pathlib import Path
import re
import sys
import tempfile
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "scripts"))
from render_kyria import LAYERS, read_layer, read_combos, run

header = (root / "config/kyria.h").read_text()
keymap = (root / "config/halcyon_kyria.keymap").read_text()
driver = (root / "src/em06_input.c").read_text()

# Physical addressing is independent of HID button-bit order and ZMK MB codes.
positions = {name: int(pos) for name, pos in
             re.findall(r"^#define (KY_M\d+) (\d+)$", header, re.M)}
assert positions == {f"KY_M{i}": 51 + i for i in range(8)}
hid_map = re.search(r"mouse_positions\[\]\s*=\s*\{([^}]+)\}", driver)
assert hid_map
assert [positions[name.strip()] for name in hid_map[1].split(",")] == [57, 55, 56, 53, 52]
# The middle tap and side-button modifier paths bypass the ordinary bit map.
assert "position_event(KY_M5, true, r->timestamp)" in driver
assert "position_event(KY_M5, false, r->timestamp)" in driver
assert "position_event(KY_M7, mods != 0, timestamp)" in driver

expected = ["&none", "&em06_copy", "&em06_paste", "&none",
            "&mkp MB2", "&mkp MB3", "&mkp MB1", "&mode_toggle MNUM"]
base, _ = read_layer(keymap, LAYERS[0])
for name in LAYERS:
    bindings, _ = read_layer(keymap, name)
    resolved = [base[pos] if bindings[pos] == "&trans" else bindings[pos]
                for pos in range(51, 59)]
    assert resolved == expected, (name, resolved)

combo = next(c for c in read_combos(keymap, header) if c["k"]["tap"] == "Screenshot")
assert combo["p"] == [52, 53]
assert re.search(r"em06_screenshot_combo\s*\{[^}]*timeout-ms\s*=\s*<100>;", keymap)

# Verify all six generated layers, as well as the checked-in diagram labels.
labels = [f"M{i}" for i in range(8)]
with tempfile.TemporaryDirectory() as tmp:
    run(root, Path(tmp))
    data = json.loads((Path(tmp) / "halcyon_kyria.yaml").read_text())
    assert len(data["layers"]) == len(LAYERS)
    for keys in data["layers"].values():
        assert [key["tl"] for key in keys[51:59]] == labels
        assert keys[51]["tap"] == "DPI" and keys[54]["tap"] == "Drag scroll"

for path, count in (("docs/images/key-addresses.svg", 1),
                    ("diagrams/halcyon_kyria.svg", len(LAYERS))):
    svg = ET.parse(root / path)
    svg_labels = [el.text for el in svg.iter()
                  if el.tag.endswith("}text") and re.fullmatch(r"M\d+", el.text or "")]
    assert svg_labels == labels * count, path

print("EM06 physical addresses, HID mapping, all layer actions, combo and diagrams passed")
