#!/usr/bin/env python3
"""Observe one Linux sleep cycle. Never suspend, reset, grab or inject input."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import time

from halcyon_devices import discover_halcyon, discover_replay_port, usb_parent
from result_log import open_result_log


def read(path):
    try:
        return path.read_text().strip()
    except OSError:
        return None


def sleep_clock():
    # CLOCK_BOOTTIME includes time asleep. CLOCK_MONOTONIC excludes it.
    return time.clock_gettime(time.CLOCK_BOOTTIME) - time.monotonic()


def parse_snapshot(line):
    if not line.startswith("WAKE1 "):
        raise ValueError("No WAKE1 response. Check the replay image and close other serial tools.")
    fields = dict(item.split("=", 1) for item in line.split()[1:])
    if not {"fw", "boot", "ms", "pending", "mouseBattery"} <= fields.keys():
        raise ValueError("Incomplete dongle response")
    return {key: value if key == "fw" else int(value) for key, value in fields.items()}


def snapshot(serial, port):
    with serial.Serial(port, 115200, timeout=1.5, write_timeout=1, exclusive=True) as link:
        time.sleep(.25)
        link.reset_input_buffer()
        link.write(b"WAKE\n")
        return parse_snapshot(link.read_until(b"\n", 768).decode("ascii"))


def interfaces(parent, kind, pattern):
    result = []
    for node in Path("/sys/class", kind).glob(pattern):
        try:
            if usb_parent(kind, node) == parent:
                result.append(("/dev/input/" if kind == "input" else "/dev/") + node.name)
        except (ValueError, OSError):
            continue
    return sorted(result)


def usb_state(parent):
    return {k: read(parent / k) for k in
            ("idVendor", "idProduct", "busnum", "devnum", "power/runtime_status", "power/control")}


def kernel_events(start, port):
    # Only retain power transitions and reset/enumeration facts for this USB port.
    pattern = (r"PM: (?:suspend (?:entry(?: \([a-z0-9]+\))?|exit)|hibernation (?:entry|exit))"
               r"|usb " + re.escape(port) + r": (?:USB disconnect|(?:new|reset) [\w-]+ USB device number \d+"
               r"|device (?:descriptor read/\d+|not accepting address \d+), error -?\d+)")
    try:
        result = subprocess.run(["journalctl", "-k", "-b", "--no-pager", "-o", "short-unix",
                                 "--since", f"@{int(start)}", "--grep", pattern],
                                capture_output=True, text=True, timeout=8)
    except (OSError, subprocess.TimeoutExpired):
        return []
    return [(line.split()[0], m[0]) for line in result.stdout.splitlines()
            if (m := re.search(pattern, line))]


def counts(device, codes):
    # No key values, movement coordinates or key timestamps are logged.
    presses = motion = overflow = 0
    for event in device.read():
        if event.type == codes.EV_KEY and event.value == 1:
            presses += 1
        elif event.type == codes.EV_REL:
            motion += 1
        elif event.type == codes.EV_SYN and event.code == codes.SYN_DROPPED:
            overflow += 1
    return presses, motion, overflow


def observe(evdev, serial, parent, identity, log):
    # Rediscover nodes even when Linux enumerates the same dongle under new numbers.
    devices = {}
    totals = [0, 0, 0]
    previous = None
    due = iter((10, 20, 40, 60))
    next_query = next(due)
    start = time.monotonic()
    try:
        while True:
            elapsed = time.monotonic() - start
            state = usb_state(parent)
            same = (state["idVendor"], state["idProduct"]) == identity
            nodes = interfaces(parent, "input", "event*") if same else []
            ports = interfaces(parent, "tty", "ttyACM*") if same else []
            current = state, nodes, ports
            if current != previous:
                log("usb", state=state, inputs=nodes, ports=ports)
                previous = current
            for path in list(devices):
                if path not in nodes:
                    devices.pop(path).close()
            for path in nodes:
                try:
                    if path not in devices:
                        devices[path] = evdev.InputDevice(path)
                    values = counts(devices[path], evdev.ecodes)
                    totals = [x+y for x, y in zip(totals, values)]
                except BlockingIOError:
                    pass
                except OSError as exc:
                    if path in devices:
                        devices.pop(path).close()
                    log("input_error", path=path, errno=exc.errno)
            if elapsed >= next_query:
                log("linux", elapsed=round(elapsed, 2), presses=totals[0],
                    relative=totals[1], overflow=totals[2])
                try:
                    if len(ports) != 1:
                        raise ValueError(f"Found {len(ports)} serial interfaces")
                    data = snapshot(serial, ports[0])
                    log("dongle", **data)
                except (OSError, ValueError) as exc:
                    log("unavailable", reason=str(exc))
                next_query = next(due, None)
                if next_query is None:
                    return
            time.sleep(.1)
    finally:
        for device in devices.values():
            device.close()


def run(evdev, serial, log):
    inputs = discover_halcyon(evdev)
    parent = usb_parent("input", inputs[0])
    port = discover_replay_port(inputs)
    state = usb_state(parent)
    identity = state["idVendor"], state["idProduct"]
    if not all(identity):
        raise ValueError("Cannot identify dongle")
    data = snapshot(serial, port)
    log("baseline", state=state, port=parent.name, inputs=inputs, dongle=data,
        mem_sleep=read(Path("/sys/power/mem_sleep")), disk=read(Path("/sys/power/disk")))
    if not data.get("ready") or not data.get("selected"):
        raise ValueError("USB is not the active keyboard output")
    if not data.get("config"):
        print("No USB configuration callback recorded. Keep the log for review.")
    print(f"Ready ({data['fw']}). Let Linux sleep as usual. Leave this process running.", flush=True)
    print("On wake, try both halves and roll the ball immediately, then repeat after 20 s.")
    print("Wait at least 70 s after wake before resetting the dongle.", flush=True)
    origin = sleep_clock()
    previous = time.time()
    while True:
        time.sleep(.25)
        asleep = sleep_clock() - origin
        if asleep >= 1:
            break
        previous = time.time()
    log("resume", asleep_seconds=round(asleep, 2), mem_sleep=read(Path("/sys/power/mem_sleep")))
    print("Wake detected. Try both halves and the ball now and again after 20 s.", flush=True)
    observe(evdev, serial, parent, identity, log)
    log("kernel", events=kernel_events(previous - 30, parent.name))
    print("Capture complete. Reset the dongle if needed. Keep the report even if USB was absent.")


def main():
    argparse.ArgumentParser(description=__doc__).parse_args()
    import evdev
    import serial
    with open_result_log("suspend") as out:
        print("Report", out.name, flush=True)

        def log(kind, **fields):
            print(json.dumps(dict(at=time.time(), kind=kind, **fields)), file=out, flush=True)

        try:
            run(evdev, serial, log)
        except (OSError, ValueError, KeyboardInterrupt) as exc:
            log("stopped", reason=str(exc))
            print("Stopped", exc)
            return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
