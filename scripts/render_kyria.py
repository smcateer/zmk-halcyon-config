#!/usr/bin/env python3
"""Convert the ZMK Halcyon Kyria keymap into keymap-drawer input.

Geometry and position order come from config/layout.json.
This converter expects one binding and its physical // address on each line.
"""
import argparse
import json
from pathlib import Path
import re

from generate_layout import load_layout, positions as address_positions

LAYERS = ("base_layer", "mirror_num_layer", "num_layer", "function_layer", "nav_layer", "sym_layer")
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
        return {"tap": {"STATUS_FIRMWARE": "FW", "STATUS_BATTERY": "Batt",
                        "STATUS_EM06": "EM06", "STATUS_PERFORMANCE": "Perf"}[args[0]]}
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


def read_layer(source, name, layout=None):
    layout = layout or load_layout()
    ids = address_positions(layout)
    match = re.search(r"(?ms)^\s*" + re.escape(name) + r"\s*\{(.*?)^\s*\};", source)
    if not match:
        raise ValueError("Missing layer: " + name)
    body = match.group(1)
    bindings = re.search(r"\bbindings\s*=\s*<(.+?)>;", body, re.S)
    if not bindings:
        raise ValueError("Missing bindings in " + name)
    entries = re.findall(r"(?m)^\s*(&[^\n/]*?)\s*//\s*([A-Z0-9]+)\s*$", bindings.group(1))
    expected = list(ids)
    if [address for _, address in entries] != expected:
        raise ValueError(f"Wrong binding address order in {name}; expected {expected}")
    positions = {ids[address]: action.strip() for action, address in entries}
    for key in layout["positions"]:
        if key["kind"] == "onboard" and positions[key["position"]] != "&none":
            raise ValueError(f"Onboard control {key['address']} cannot be remapped on {name}")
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


def draw_geometry(layout):
    return [{"x": k["draw"][0], "y": k["draw"][1]} for k in layout["positions"]] + [layout["ball"]]


def annotate_em06(key, physical, binding):
    if physical["kind"] == "onboard":
        key.update(tap=physical["onboard_action"], type="onboard")
    elif physical["address"] == "M5" and binding == "&mkp MB3":
        key["hold"] = "Zoom"
    elif binding == "&mode_toggle MNUM":
        key.update(tap="MNUM", hold="Toggle")


def read_combos(source, layout=None):
    ids = address_positions(layout or load_layout())
    result = []
    for body in re.findall(r"(?ms)^        \w+ \{\s*key-positions = <(.*?)^        \};", source):
        positions = body.split(">")[0].split()
        action = re.search(r"bindings = <([^>]+)>;", body).group(1)
        result.append({"p": [ids[p] for p in positions],
                       "k": binding_label(action), "a": "top", "o": 0.30,
                       "w": 90 if action == "&em06_screenshot" else 42, "h": 19, "d": True})
    return result


def run(root, output_dir):
    source = (root / "config/halcyon_kyria.keymap").read_text(encoding="utf-8")
    layout = load_layout(root)
    geometry = draw_geometry(layout)
    assert len(geometry) == len(layout["positions"]) + 1

    labels = {"base_layer": "Base", "num_layer": "Number", "function_layer": "Function",
              "nav_layer": "Navigation", "sym_layer": "Symbols", "mirror_num_layer": "Mirror Number"}
    layers = {}
    for name in LAYERS:
        positions, sensors = read_layer(source, name, layout)
        keys = []
        for physical in layout["positions"]:
            pos = physical["position"]
            address = physical["address"]
            key = binding_label(positions[pos])
            key["tl"] = address
            if physical["device"] == "EM06":
                annotate_em06(key, physical, positions[pos])
            elif physical["kind"] == "encoder":
                side = address[0]
                annotate_encoder(key, side, sensors[0 if side == "L" else 1] if sensors else "", name)
            elif physical["kind"] == "module" and positions[pos] == "&none":
                key["type"] = "module"
            keys.append(key)
        keys.append({"tap": "", "type": "ball"})
        assert len(keys) == len(geometry)
        layers[labels[name]] = keys

    output_dir.mkdir(exist_ok=True, parents=True)
    (output_dir / "halcyon_kyria-layout.json").write_text(json.dumps(geometry, indent=2) + "\n", encoding="utf-8")
    # JSON is valid YAML; avoiding extra runtime dependencies for this conversion step.
    (output_dir / "halcyon_kyria.yaml").write_text(json.dumps({"layers": layers, "combos": read_combos(source, layout)}, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"Generated {len(layers)} layers of {len(layout['positions'])} positions plus decorative ball")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path("."))
    parser.add_argument("--output", type=Path, default=Path("diagrams"))
    args = parser.parse_args()
    run(args.root, args.output)
