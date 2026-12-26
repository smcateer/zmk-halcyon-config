#!/usr/bin/env python3
"""Convert the ZMK Halcyon Kyria keymap into keymap-drawer input.

The Kyria's firmware has 60 positions: 0-49 are physical keys, 50 and 59
are encoder push buttons, and 51-58 are EM06 virtual/reserved positions.
The drawing includes all 60 positions plus a decorative trackball (not a key).
This converter expects one key binding and its numeric // position on each line.
"""
import argparse
import json
from pathlib import Path
import re

LAYERS = ("base_layer", "mirror_num_layer", "num_layer", "function_layer", "nav_layer", "sym_layer")
VISIBLE_POSITIONS = list(range(60))
# Geometry uses QMK units (top-left coordinates); one unit per ordinary key.
HALF_GAP = 0.8
MOUSE_X = 18.5
EM06_GEOMETRY = {
    51: (MOUSE_X, 0),       # M1: DPI
    52: (MOUSE_X + 1, 0),   # M2: Copy
    53: (MOUSE_X + 2, 0),   # M3: Paste
    54: (MOUSE_X + 3, 0),   # M4: Drag scroll
    55: (MOUSE_X + 3, 3),   # M5: Right
    56: (MOUSE_X + 1.5, 3), # M6: Middle
    57: (MOUSE_X, 3),       # M7: Left
    58: (MOUSE_X - 1.25, 1.5), # M8: left-side button
}
UNUSED_POSITIONS = {51, 54}  # M1 and M4 are onboard EM06 actions
# Symbolic modifier labels are for the SVG only; the ZMK keymap is unchanged.
MODIFIERS = {"LG": "⌘", "LC": "∧", "LS": "⇧", "LA": "⎇",
             "RG": "⌘", "RC": "∧", "RS": "⇧", "RA": "⎇"}
KEY_NAMES = {
    "LGUI": "⌘", "RGUI": "⌘", "LEFT_GUI": "⌘", "RIGHT_GUI": "⌘",
    "LALT": "⎇", "RALT": "⎇", "LEFT_ALT": "⎇", "RIGHT_ALT": "⎇",
    "LCTRL": "∧", "RCTRL": "∧", "LEFT_CTRL": "∧", "RIGHT_CTRL": "∧",
    "LSHIFT": "⇧", "RSHIFT": "⇧", "LEFT_SHIFT": "⇧", "RIGHT_SHIFT": "⇧",
    "SPACE": "Space", "BSPC": "Bksp", "BACKSPACE": "Bksp", "DEL": "Del",
    "ENTER": "Enter", "ESC": "Esc", "ESCAPE": "Esc", "TAB": "Tab",
    "SQT": "'", "MINUS": "-", "EQUAL": "=", "PLUS": "+", "STAR": "*",
    "FSLH": "/", "BSLH": "\\", "DOT": ".", "COMMA": ",",
    "COLON": ":", "SEMI": ";", "AT": "@", "HASH": "#", "DLLR": "$",
    "PRCNT": "%", "CARET": "^", "AMPS": "&", "QMARK": "?",
    "EXCL": "!", "PIPE": "|", "LPAR": "(", "RPAR": ")",
    "LBKT": "[", "RBKT": "]", "LBRC": "{", "RBRC": "}",
    "LESS_THAN": "<", "GREATER_THAN": ">", "TILDE": "~",
    "LEFT": "←", "RIGHT": "→", "UP": "↑", "DOWN": "↓",
    "PG_DN": "PgDn", "PG_UP": "PgUp", "PRINTSCREEN": "PrtSc",
    "SCRL_DOWN": "Wheel↓", "SCRL_UP": "Wheel↑",
    "SCRL_LEFT": "Wheel←", "SCRL_RIGHT": "Wheel→",
    "FAST_SCRL_DOWN": "Wheel↓ ×5", "FAST_SCRL_UP": "Wheel↑ ×5",
}


def code_label(code):
    code = code.strip()
    match = re.fullmatch(r"([A-Z]+)\((.*)\)", code)
    if match and match.group(1) in MODIFIERS:
        return MODIFIERS[match.group(1)] + code_label(match.group(2))
    if re.fullmatch(r"N[0-9]", code):
        return code[1:]
    return KEY_NAMES.get(code, code)


def binding_label(binding):
    tokens = binding.split()
    behavior = tokens[0]
    args = tokens[1:]
    if behavior == "&none":
        return {"tap": "–"}
    if behavior == "&trans":
        return {"tap": "▽", "type": "trans"}
    if behavior == "&kyria_status":
        return {"tap": {"STATUS_FIRMWARE": "Status", "STATUS_EM06": "EM06"}[args[0]]}
    if behavior == "&zoom":
        return {"tap": "Ctrl+↑" if args[0] == "ZOOM_IN" else "Ctrl+↓", "hold": "Wheel"}
    if behavior == "&mouse_control":
        return {"tap": "Pair" if args[0] == "EM06_PAIR" else "Unpair"}
    if behavior in ("&hml", "&hmr", "&phtl", "&phtr", "&enc"):
        if len(args) != 2:
            raise ValueError("Expected 2 args for hold-tap: " + binding)
        modes = {
            "ENC_MODE_LEFT_TAB": "Enc ⎇Tab",
            "ENC_MODE_RIGHT_NAV_VERTICAL": "Enc ↑↓",
            "ENC_MODE_LEFT_CTRL_TAB": "Enc ∧Tab",
            "ENC_MODE_RIGHT_HORIZONTAL_SCROLL": "Enc ↔",
            "ENC_MODE_RIGHT_FAST_SCROLL": "Enc Fast",
            "ENC_MODE_RIGHT_NAV_PAGE": "Enc Pg",
        }
        hold = modes.get(args[0], code_label(args[0]))
        return {"tap": code_label(args[1]) if args[1] != "0" else "–", "hold": hold}
    if behavior == "&kp":
        return {"tap": code_label(" ".join(args))}
    if behavior == "&sk":
        return {"tap": "Sticky " + code_label(" ".join(args))}
    if behavior == "&mode":
        return {"tap": args[0], "hold": "Hold"}
    if behavior == "&mode_toggle":
        return {"tap": "Reset" if args[0] == "BASE" else "Tog " + args[0]}
    if behavior == "&to":
        return {"tap": "To " + " ".join(args)}
    if behavior == "&mkp":
        return {"tap": {"MB1": "Left", "MB2": "Right", "MB3": "Middle",
                        "MB4": "Back", "MB5": "Forward"}.get(" ".join(args), "Mouse " + " ".join(args))}
    if behavior == "&dot_qmark":
        return {"tap": ".", "shifted": "?"}
    if behavior == "&comma_excl":
        return {"tap": ",", "shifted": "!"}
    special = {"&num_lock_bell": "Bell", "&caps_word": "CapsWord",
               "&m_amp_c_dot": "&c.", "&em06_copy": "Copy",
               "&em06_paste": "Paste", "&em06_screenshot": "Screenshot"}
    return {"tap": special.get(behavior, binding.replace("&", "", 1))}


def read_layer(source, name):
    match = re.search(r"(?ms)^\s*" + re.escape(name) + r"\s*\{(.*?)^\s*\};", source)
    if not match:
        raise ValueError("Missing layer: " + name)
    body = match.group(1)
    bindings = re.search(r"\bbindings\s*=\s*<(.+?)>;", body, re.S)
    if not bindings:
        raise ValueError("Missing bindings in " + name)
    entries = re.findall(r"(?m)^\s*(&[^\n/]*?)\s*//\s*(\d{1,2})\s*$", bindings.group(1))
    positions = {}
    for action, number in entries:
        position = int(number)
        if position in positions:
            raise ValueError(f"Duplicate position {position} in {name}")
        positions[position] = action.strip()
    if set(positions) != set(range(60)):
        raise ValueError(f"Expected positions 0-59 in {name}; got {sorted(positions)}")
    for pos in UNUSED_POSITIONS:
        if positions[pos] != "&none":
            raise ValueError(f"Nonempty unused module position {pos} on {name}")
    rotary = re.search(r"\bsensor-bindings\s*=\s*(.*?);", body, re.S)
    sensors = re.findall(r"<([^<>]+)>", rotary.group(1)) if rotary else []
    if sensors and len(sensors) != 4:
        raise ValueError(f"Expected four sensor bindings in {name}")
    return positions, sensors


def annotate_encoder(key, name, sensor, layer):
    if key["tap"] == "–" and layer != "mirror_num_layer":
        key["tap"] = "Enc " + name
    if not sensor or sensor.startswith("&noop_sensor"):
        return
    parts = sensor.split()
    if len(parts) == 3 and parts[0] == "&kyria_encoder_rot":
        # Only regular-layer defaults are shown; held modes are documented
        # separately because their effect is independent of these layers.
        pair = {
            ("base_layer", "L"): ("⌘∧→", "⌘∧←"),
            ("base_layer", "R"): ("Wheel↓", "Wheel↑"),
            ("nav_layer", "R"): ("→", "←"),
        }.get((layer, name))
        if pair:
            key["shifted"], key["hold"] = "↻ " + pair[0], "↺ " + pair[1]
        return
    raise ValueError("Unsupported encoder binding: " + sensor)


def draw_geometry(physical):
    geometry = []
    for pos in VISIBLE_POSITIONS:
        if pos in EM06_GEOMETRY:
            x, y = EM06_GEOMETRY[pos]
        elif pos == 50:
            x, y = 6.5, 0
        elif pos == 59:
            x, y = 8.5 + HALF_GAP, 0
        else:
            x, y = physical[pos]["x"], physical[pos]["y"]
            if pos in range(6, 12) or pos in range(18, 24) or pos in range(32, 40) or pos in range(45, 50):
                x += HALF_GAP
        geometry.append({"x": x, "y": y})
    # Decorative ball centered between the two button rows, not a firmware position.
    geometry.append({"x": MOUSE_X + 1.2, "y": 1.2, "w": 1.6, "h": 1.6})
    return geometry


def annotate_em06(key, pos, binding):
    key["tl"] = f"M{pos - 50}"
    if pos in UNUSED_POSITIONS:
        key.update(tap={51: "DPI", 54: "Drag scroll"}[pos], type="onboard")
    elif pos == 56 and binding == "&mkp MB3":
        key["hold"] = "Zoom"
    elif binding == "&mode_toggle MNUM":
        key.update(tap="MNUM", hold="Toggle")


def read_combos(source, header):
    ids = dict(re.findall(r"^#define (KY_\w+) (\d+)$", header, re.M))
    result = []
    for body in re.findall(r"(?ms)^        \w+ \{\s*key-positions = <(.*?)^        \};", source):
        positions = body.split(">")[0].split()
        action = re.search(r"bindings = <([^>]+)>;", body).group(1)
        result.append({"p": [VISIBLE_POSITIONS.index(int(ids.get(p, p))) for p in positions],
                       "k": binding_label(action), "a": "top", "o": 0.30,
                       "w": 90 if action == "&em06_screenshot" else 42, "h": 19, "d": True})
    return result


def run(root, output_dir):
    source = (root / "config/halcyon_kyria.keymap").read_text(encoding="utf-8")
    keymap_editor_layout = json.loads((root / "config/halcyon_kyria.json").read_text(encoding="utf-8"))
    physical = keymap_editor_layout["layouts"]["halcyon_transform"]["layout"]
    # The Keymap Editor JSON contains all 60 firmware positions, including
    # eight unpopulated module slots. Only the first 50 are ordinary keys.
    if len(physical) != 60:
        raise ValueError(f"Expected 60 firmware positions, got {len(physical)}")
    geometry = draw_geometry(physical)
    assert len(geometry) == len(VISIBLE_POSITIONS) + 1 == 61

    labels = {"base_layer": "Base", "num_layer": "Number", "function_layer": "Function",
              "nav_layer": "Navigation", "sym_layer": "Symbols", "mirror_num_layer": "Mirror Number"}
    layers = {}
    for name in LAYERS:
        positions, sensors = read_layer(source, name)
        keys = []
        for pos in VISIBLE_POSITIONS:
            key = binding_label(positions[pos])
            key["tl"] = f"{pos:02}"
            if pos in EM06_GEOMETRY:
                annotate_em06(key, pos, positions[pos])
            if pos in (50, 59):
                annotate_encoder(key, "L" if pos == 50 else "R", sensors[0 if pos == 50 else 1] if sensors else "", name)
            keys.append(key)
        keys.append({"tap": "", "type": "ball"})
        assert len(keys) == len(geometry)
        layers[labels[name]] = keys

    output_dir.mkdir(exist_ok=True, parents=True)
    (output_dir / "halcyon_kyria-layout.json").write_text(json.dumps(geometry, indent=2) + "\n", encoding="utf-8")
    # JSON is valid YAML; avoiding extra runtime dependencies for this conversion step.
    (output_dir / "halcyon_kyria.yaml").write_text(json.dumps({"layers": layers, "combos": read_combos(source, (root / "config/kyria.h").read_text())}, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"Generated {len(layers)} layers of 60 positions plus decorative ball")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path("."))
    parser.add_argument("--output", type=Path, default=Path("diagrams"))
    args = parser.parse_args()
    run(args.root, args.output)
