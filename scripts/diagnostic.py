#!/usr/bin/env python3
"""Exercise the inert diagnostic dongle. Start before flashing if needed."""
import argparse
from contextlib import ExitStack
import json
from pathlib import Path
import time

from halcyon_devices import discover_halcyon, discover_replay_port, usb_parent
from input_capture import Capture, wait_for_release
from result_log import open_result_log

ROOT = Path(__file__).resolve().parents[1]
positions = json.loads((ROOT / "config/layout.json").read_text())["positions"]
addresses = {p["position"]: p["address"] for p in positions}
fitted = [p["address"] for p in positions if p["kind"] != "module"]


def decode(line):
    kind, *fields = line.split()
    ms, source, a, b, c, d = map(int, fields)
    row = dict(ms=ms, source=source, kind=kind)
    if kind == "K":
        row.update(key=addresses[a], down=b, cancel=c)
    elif kind == "R":
        row.update(sensor=a, raw=[b, c], ticks=d)
    elif kind == "M":
        row.update(frame=[a, b, c, d])
    elif kind != "X":
        raise ValueError(f"Unexpected trace {line}")
    return row


def connect(evdev, serial, stack):
    print("Waiting up to 3 minutes for kyria-diagnostic.uf2. Flash the dongle now if needed.")
    deadline = time.monotonic() + 180
    reason = "no diagnostic response"
    while time.monotonic() < deadline:
        try:
            paths = discover_halcyon(evdev)
            port = discover_replay_port(paths)
            with ExitStack() as attempt:
                link = attempt.enter_context(serial.Serial(
                    port, 115200, timeout=.2, write_timeout=1, exclusive=True))
                time.sleep(.25)
                link.reset_input_buffer()
                link.write(b"ID\n")
                hello = link.readline().decode("ascii", "replace").strip()
                if hello.startswith("KYRIA-DIAG 1 "):
                    stack.enter_context(attempt.pop_all())
                    return paths, link, hello
                reason = f"{port} did not identify as diagnostic"
        except (ValueError, OSError) as exc:
            reason = str(exc)
        time.sleep(1)
    raise TimeoutError(reason)


def check_probe(events):
    expected = {"KEY_F13", "KEY_MUTE", "BTN_MIDDLE"}
    for key in expected:
        if [e[0] for e in events if e[1] == key] != ["down", "up"]:
            return False
    motion = [e for e in events if e[0] == "move"]
    wheel = [e[1] for e in events if e[0] == "wheel"]
    pan = [e[1] for e in events if e[0] == "pan"]
    return (len(events) == 9 and motion == [["move", 12, -9]]
            and len(wheel) == len(pan) == 1 and wheel[0] > 0 and pan[0] < 0)


RECOVERY = {
    "FIRST": "Release the first Ctrl owner, keeping Ctrl and Shift",
    "LAST": "Release the second owner, keeping only Ctrl",
    "FAIL": "Reject one release, retry it and check fresh input",
    "LOSS": "Remove and restore the USB output without rebooting",
}


def check_recovery(command, events):
    # Compare *changes* per Linux report, independently for keyboard and
    # mouse. Reads of separate devices need not be in transmission order.
    keyboard, mouse = {}, {}
    for _, event, report in events:
        if len(event) != 2 or event[0] not in ("down", "up"):
            return False
        target = mouse if event[1] == "BTN_MIDDLE" else keyboard
        target.setdefault(report, []).append(("+" if event[0] == "down" else "-") + event[1])
    ctrl, shift, key = "KEY_LEFTCTRL", "KEY_LEFTSHIFT", "KEY_F13"
    tap = [["+" + key], ["-" + key]]
    click = [["+BTN_MIDDLE"], ["-BTN_MIDDLE"]]
    if command in ("FIRST", "LAST"):
        before = [["+" + ctrl], ["+" + shift]]
        release = [["-" + shift]]
        expected = before + (tap + release if command == "FIRST" else release + tap)
        expected += [["-" + ctrl]] + tap
        return list(keyboard.values()) == expected and not mouse
    if command not in ("FAIL", "LOSS"):
        return False
    chord = [["+" + key, "+" + ctrl], ["-" + key, "-" + ctrl]]
    return ([sorted(row) for row in keyboard.values()] == chord + tap
            and list(mouse.values()) == click * 2)


def recovery_run(request, capture, save, counters):
    print("Leave the controls alone. Testing USB recovery automatically.", flush=True)
    failed = []
    capture.read(.1)
    if capture.events or capture.held:
        raise ValueError("Unexpected input before recovery checks")
    for command, label in RECOVERY.items():
        print(label, flush=True)
        capture.events.clear()
        response = request(command, command + " ")
        deadline = time.monotonic() + .45
        while time.monotonic() < deadline:
            capture.read(.05)
        before = counters[-1]
        request("STATUS", "END")
        drops, errors = counters[-1]
        delta = errors - before[1]
        passed = (drops == before[0] and delta == int(command == "FAIL")
                  and response == command + " 0" and not capture.held
                  and check_recovery(command, capture.events))
        save(test=command, passed=passed, usb_error_delta=delta, observed=[e for _, e, _ in capture.events],
             reports=[r for _, _, r in capture.events])
        if not passed:
            failed.append(command)
        if capture.held or response != command + " 0":
            break
    save(failed=failed)
    print("Review:", failed or "all recovery checks passed")
    return bool(failed)


def run(stack, log, recovery=False):
    import evdev
    import serial

    def save(**row):
        print(json.dumps(row), file=log, flush=True)

    paths, link, hello = connect(evdev, serial, stack)
    print(hello)
    save(firmware=hello)
    if len(hello.split()) != 5 or hello.split()[3:] != [str(len(addresses)), "4"]:
        raise ValueError("Address or sensor count mismatch")
    # Consumer reports can have a separate event node. Grab every event node
    # belonging to this USB device, never a second keyboard or virtual input.
    usb = usb_parent("input", paths[0])
    devices = []
    for path in evdev.list_devices():
        try:
            parent = usb_parent("input", path)
        except ValueError:
            continue
        if parent == usb:
            device = evdev.InputDevice(path)
            stack.callback(device.close)
            devices.append(device)
    if not set(paths).issubset({d.path for d in devices}):
        raise ValueError("Device changed during discovery")
    wait_for_release(devices)
    for device in devices:
        device.grab()
        stack.callback(device.ungrab)
    codes = evdev.ecodes
    keys = {k for d in devices for k in d.capabilities().get(codes.EV_KEY, [])}
    if not {codes.KEY_F13, codes.KEY_MUTE, codes.BTN_MIDDLE} <= keys:
        raise ValueError("Missing keyboard, consumer or mouse interface. Probe withheld.")
    capture = Capture(devices, codes)

    counters = []

    def request(cmd, end):
        previous = len(counters)
        link.write((cmd + "\n").encode())
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            line = link.readline().decode("ascii").strip()
            if not line:
                continue
            save(command=cmd, response=line)
            if cmd == "STATUS" and line.startswith("Q "):
                fields = line.split()
                if len(fields) != 8 or fields[::2] != ["Q", "Drop", "USBerr", "Free"]:
                    raise ValueError("Invalid status counters")
                counters.append((int(fields[3]), int(fields[5])))
            if line == "ERR":
                raise ValueError(f"{cmd} rejected")
            if line.startswith(end):
                if cmd == "STATUS" and len(counters) != previous + 1:
                    raise ValueError("Missing or duplicate status counters")
                return line
        raise TimeoutError(cmd)

    request("STATUS", "END")
    if recovery:
        return recovery_run(request, capture, save, counters)
    request("START", "STARTED")
    print("Tap and release each control once as prompted. A missed prompt advances after 12 s.")
    print("The automatic USB probe follows the ball check. Leave all controls alone then.")
    print("LT/LM/LB and RT/RM/RB are top, middle and bottom. Zero is outermost.")
    print("U/L are upper/lower thumbs. LD0 and RD0 are dial presses. M0–M7 are on EM06.")
    failed = []

    def step(label, done, seconds=12):
        print(label, flush=True)
        save(prompt=label)
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            capture.read(0)
            line = link.readline().decode("ascii").strip()
            if not line:
                continue
            event = decode(line)
            save(**event)
            if done(event):
                return
        failed.append(label)
        print("  Missed")

    for index, key in enumerate(fitted, 1):
        pressed = set()

        def tap(e):
            if e.get("key") != key or e["cancel"]:
                return False
            if e["down"]:
                pressed.add(e["source"])
            elif e["source"] in pressed:
                return True
            return False

        step(f"[{index}/{len(fitted)}] Tap {key}", tap)
    for sensor, name in enumerate(("left", "right")):
        for sign, direction in ((1, "clockwise"), (-1, "anticlockwise")):
            step(f"Turn {name} one click {direction}",
                 lambda e: e.get("sensor") == sensor and e["ticks"] * sign > 0)
    step("Roll the ball diagonally", lambda e: e["kind"] == "M" and all(e["frame"][:2]))
    print("Release everything and leave the ball still.")
    time.sleep(.4)
    stop = request("STOP", "STOPPED")
    capture.read(.2)
    physical = [e for _, e, _ in capture.events]
    save(physical_hid=physical)
    if physical or stop != "STOPPED 0 0":
        failed.append("physical HID leakage or trace loss")
    if capture.held:
        raise ValueError("Unexpected held input. Probe withheld.")
    capture.events.clear()
    response = request("PROBE", "PROBE ")
    deadline = time.monotonic() + .65
    while time.monotonic() < deadline:
        capture.read(.05)
    events = [e for _, e, _ in capture.events]
    save(probe=events, reports=[group for _, _, group in capture.events])
    motion_reports = {group for _, e, group in capture.events if e[0] in ("move", "wheel", "pan")}
    if response != "PROBE 0" or not check_probe(events) or len(motion_reports) != 1:
        failed.append("USB output probe")
    request("STATUS", "END")
    save(failed=failed)
    print("Review:", failed or "all checks passed")
    return bool(failed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="preview without opening hardware")
    parser.add_argument("--recovery", action="store_true",
                        help="automatic modifier, send failure and endpoint checks only")
    args = parser.parse_args()
    if args.check:
        if args.recovery:
            print(*RECOVERY.values(), sep="\n")
            return 0
        print("Tap in order:", *fitted)
        print("Then both dials in both directions, diagonal movement, automatic grabbed USB probe.")
        return 0
    with ExitStack() as stack:
        log = stack.enter_context(open_result_log("recovery" if args.recovery else "diagnostic"))
        print("Report:", log.name, flush=True)
        try:
            return run(stack, log, args.recovery)
        except (ValueError, OSError, TimeoutError, KeyboardInterrupt) as exc:
            print(json.dumps(dict(error=repr(exc))), file=log)
            print("Stopped:", repr(exc))
            return 1
        finally:
            print("Restore kyria-dongle.uf2 using the dongle reset button.")


if __name__ == "__main__":
    raise SystemExit(main())
