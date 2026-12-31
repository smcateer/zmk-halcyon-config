"""Export ZMK bindings using the native C compiler. Run from a trusted checkout."""
import argparse
from pathlib import Path
import subprocess
import tempfile
from generate_layout import load_layout, positions, source_diagram

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--check", action="store_true")
args = parser.parse_args()
layout = load_layout(root)
with tempfile.TemporaryDirectory() as tmp:
    program = Path(tmp)/"export"
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror",root/"scripts/export_map.c","-o",program],check=True)
    lines = iter(subprocess.check_output([program],text=True).splitlines())
template = (root/"config/keymap.template").read_text()
text = source_diagram(layout) + "\n\n" + template
for name in ("base","mnum","num","func","nav","sym"):
    rows = ["            bindings = <"]
    for p in positions(layout):
        binding = next(lines)
        if p in ("M0","M3") and binding != "&none":
            raise ValueError(f"{p} belongs to the trackball")
        rows.append(f"                {binding:50}// {p}")
    rows.append("            >;")
    text = text.replace(f"@{name}@", "\n".join(rows))
text = text.replace("@COMBOS@", '    combos {\n        compatible = "zmk,combos";\n' + "\n".join(lines) + "\n    };")
target = root/"config/halcyon_kyria.keymap"
if args.check:
    if target.read_text()!=text:
        raise SystemExit("Regenerate with python3 scripts/generate_keymap.py")
else:
    target.write_text(text)
