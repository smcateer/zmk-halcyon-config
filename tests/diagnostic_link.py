"""Check the final diagnostic ELF, including strong overrides of weak fork hooks."""
import subprocess
import sys
from pathlib import Path

nm, elf = sys.argv[1:]
config = Path(elf).with_name(".config").read_text().splitlines()
for name in ("KYRIA_DIAGNOSTIC", "ZMK_BLE_MOUSE_HOST", "ZMK_POINTING_SMOOTH_SCROLLING",
             "ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING", "INPUT_MODE_SYNCHRONOUS"):
    if f"CONFIG_{name}=y" not in config:
        sys.exit(f"Missing diagnostic option {name}")
for name in ("ZMK_STUDIO", "KYRIA_REPLAY", "ZMK_KEYMAP_SETTINGS_STORAGE",
             "ZMK_BLE_MOUSE_HOST_FORGET_ON_BOOT", "ZMK_BEHAVIOR_KYRIA_ENCODER",
             "ZMK_BEHAVIOR_KYRIA_STATUS"):
    if f"CONFIG_{name}=y" in config:
        sys.exit(f"Unexpected diagnostic option {name}")
symbols = {}
for line in subprocess.check_output([nm, "--defined-only", elf], text=True).splitlines():
    fields = line.split()
    if len(fields) == 3:
        symbols[fields[2]] = fields[:2]
for name in ("zmk_split_ble_input", "zmk_hid_tx_start", "zmk_hid_tx_complete",
             "zmk_hid_tx_cancel", "zmk_usb_hid_abort_pending",
             "__wrap_zmk_usb_is_hid_ready", "__wrap_hid_int_ep_write",
             "__wrap_zmk_usb_hid_send_keyboard_report", "__wrap_zmk_usb_hid_send_mouse_report"):
    if symbols.get(name, [None, None])[1] != "T":
        sys.exit(f"Missing strong symbol {name}")
    print("Kyria diagnostic link", *symbols[name], name)
for name in ("kyria_zoom_roll", "kyria_type", "kyria_replay_base", "kyria_mode_action",
             "layout_migration_init", "layout_routes"):
    if name in symbols:
        sys.exit(f"Unexpected personal symbol {name}")
