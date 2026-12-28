"""Validate the authoritative layout, generated views and positional ABI."""
import hashlib
import json
from pathlib import Path
import re
import sys
import subprocess
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "scripts"))
from generate_layout import load_layout, positions
from render_kyria import LAYERS, read_layer, read_combos

layout = load_layout(root)
ids = positions(layout)
keys = layout["positions"]
assert len(keys) == 68
assert [ids[f"M{i}"] for i in range(8)] == list(range(60,68))
assert [ids[f"LD{i}"] for i in range(5)] == list(range(50,55))
assert [ids[f"RD{i}"] for i in range(5)] == list(range(59,54,-1))
# Freeze the original 60-entry RC transform from the pinned SplitKB module.
digest = hashlib.sha256(json.dumps([k["matrix"] for k in keys[:60]],
                                    separators=(",",":")).encode()).hexdigest()
assert digest == "c83899c49ac1975f7f6f49f415d445ed616d6e2c1c2876cee17eece9ab357005"
assert layout["halcyon_module_revision"] in (root/"config/west.yml").read_text()
assert [k["matrix"] for k in keys[60:]] == [[5,i] for i in range(8)]

subprocess.run([sys.executable, root/"scripts/generate_layout.py", "--check"], check=True)
keymap=(root/"config/halcyon_kyria.keymap").read_text()
assert '#include "layout.generated.dtsi"' in keymap
assert not re.search(r"\bKY_(?:[LR][TMBULD]\d|M\d)\b", keymap)
for layer in LAYERS:
    bindings,sensors=read_layer(keymap,layer,layout)
    assert len(bindings)==68 and len(sensors)==4
for hand, opposite in (("LEFT","R"),("RIGHT","L")):
    macro=re.search(rf"#define {hand}_HRM_TRIGGERS \\\n(.*?)// encoder",keymap,re.S)
    entries=macro[1].replace("\\","").split()
    expected={a for a in ids if a.startswith(opposite) and ids[a]<50}|{opposite+"D0"}
    assert set(entries)==expected and len(entries)==len(expected)
combo=read_combos(keymap,layout)
assert combo[0]["p"] == [ids["LU0"],ids["LU1"]]
assert combo[1]["p"] == [ids["RU1"],ids["RU0"]]
assert combo[2]["p"] == [ids["M1"],ids["M2"]]
editor=json.loads((root/"config/halcyon_kyria.json").read_text())
assert len(editor["layouts"]["halcyon_transform"]["layout"])==68
svg=ET.parse(root/"docs/images/key-addresses.svg")
assert [e.text for e in svg.iter() if e.tag.endswith("}text")]==list(ids)
print("Unified layout, unchanged Halcyon transform, generated views, bare addresses and combos passed")
