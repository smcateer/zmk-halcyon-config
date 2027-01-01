"""Linux input discovery for guided and replay tests."""
from contextlib import ExitStack
from pathlib import Path


def usb_parent(kind, path):
    node = (Path("/sys/class")/kind/Path(path).resolve().name/"device").resolve()
    for device in node.parents:
        if (device/"idVendor").exists() and (device/"idProduct").exists():
            return device
    raise ValueError(f"Cannot identify the USB device for {path}")


def discover_halcyon(evdev, usb=None, by_id=Path("/dev/input/by-id")):
    """Select one USB device by stable identity, then inspect its event roles."""
    aliases = {p.resolve() for p in by_id.glob("*") if "halcyon" in p.name.lower()}
    groups = {}
    matched = set()
    c = evdev.ecodes
    for path in evdev.list_devices():
        try:
            parent = usb_parent("input", path)
        except ValueError:
            continue
        if usb is not None and parent != usb:
            continue
        with ExitStack() as stack:
            device = evdev.InputDevice(path)
            stack.callback(device.close)
            product = parent / "product"
            if (Path(path).resolve() in aliases or "halcyon" in device.name.lower()
                    or (product.exists() and "halcyon" in product.read_text().lower())):
                matched.add(parent)
            caps = device.capabilities()
            keys = caps.get(c.EV_KEY, [])
            keyboard, pointer = groups.setdefault(parent, ([], []))
            if {c.KEY_ESC, c.KEY_ENTER, c.KEY_V}.issubset(keys):
                keyboard.append(path)
            if c.BTN_LEFT in keys and {c.REL_X, c.REL_Y}.issubset(caps.get(c.EV_REL, [])):
                pointer.append(path)
    pairs = [(k, m) for parent in matched for k in groups[parent][0] for m in groups[parent][1]]
    if len(pairs) != 1:
        raise ValueError(f"Found {len(pairs)} Halcyon keyboard/pointer pairs. "
                         "Use input_gaps.py --list and connect only the dongle being tested.")
    return list(dict.fromkeys(pairs[0]))


def discover_replay_port(devices, dev_dir=Path("/dev")):
    """Find the single USB CDC serial interface on the selected input device."""
    parents = {usb_parent("input", path) for path in devices}
    if len(parents) != 1:
        raise ValueError("Keyboard and pointer must belong to the same USB dongle")
    usb = parents.pop()
    ports = []
    for path in dev_dir.glob("ttyACM*"):
        try:
            if usb_parent("tty", path) == usb:
                ports.append(str(path))
        except ValueError:
            continue
    if len(ports) != 1:
        raise ValueError(f"Found {len(ports)} serial ports on the Halcyon dongle. "
                         "Check the USB connection and replay firmware.")
    return ports[0]
