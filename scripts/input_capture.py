"""Shared Linux event framing for physical tests and replay."""
import time
from collections import defaultdict
from select import select


def key_name(name):
    """evdev may return Linux aliases in either order, or a single label."""
    if isinstance(name, (tuple, list)):
        name = next((n for n in name if n != "BTN_MOUSE"), name[0])
    # Linux defines KEY_MIN_INTERESTING as KEY_MUTE (113).
    return "KEY_MUTE" if name == "KEY_MIN_INTERESTING" else name


class Capture:
    def __init__(self, devices, codes):
        self.devices, self.c = devices, codes
        self.relative = defaultdict(dict)
        self.events = []
        self.keys = defaultdict(list)
        self.report = 0
        self.held = set()

    def read(self, wait):
        c = self.c
        for d in select(self.devices, [], [], wait)[0]:
            axes = self.relative[d.fd]
            for e in d.read():
                t = e.timestamp()
                if e.type == c.EV_KEY and e.value in (0, 1):
                    key = (d.fd, e.code)
                    (self.held.add if e.value else self.held.discard)(key)
                    name = key_name(c.keys.get(e.code, str(e.code)))
                    self.keys[d.fd].append((t, ["down" if e.value else "up", name]))
                elif e.type == c.EV_REL:
                    axes[e.code] = axes.get(e.code, 0) + e.value
                elif e.type == c.EV_SYN and e.code == c.SYN_DROPPED:
                    raise OSError("Linux input overflow")
                elif e.type == c.EV_SYN and e.code == c.SYN_REPORT:
                    self.report += 1
                    self.events.extend((stamp, event, self.report)
                                       for stamp,event in self.keys.pop(d.fd, []))
                    if 0 in axes or 1 in axes:
                        self.events.append((t, ["move", axes.get(0, 0), axes.get(1, 0)], self.report))
                    for axis, low, high in (("wheel", 8, 11), ("pan", 6, 12)):
                        # Linux high-resolution wheel units are 1/120 detent.
                        value = axes.get(high, 120*axes.get(low, 0))
                        if value:
                            self.events.append((t, [axis, value/120], self.report))
                    axes.clear()


def wait_for_release(devices):
    # Grabbing between Enter down and up can leave desktop autorepeat running.
    deadline = time.monotonic() + 10
    quiet_since = None
    while time.monotonic() < deadline:
        if any(device.active_keys() for device in devices):
            quiet_since = None
        elif quiet_since is None:
            quiet_since = time.monotonic()
        elif time.monotonic() - quiet_since >= .15:
            return
        time.sleep(.01)
    raise TimeoutError("Controls still held. Devices were not grabbed.")


class Reader(Capture):
    def read(self, timeout):
        super().read(timeout)
        batch = [(t, e[1] if e[0] == "down" else e[0].upper())
                 for t, e, _ in self.events if e[0] != "up"]
        self.events.clear()
        return sorted(batch, key=lambda row: row[0])
