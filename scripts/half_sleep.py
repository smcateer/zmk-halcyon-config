"""Observe staggered Kyria half sleep and EM06 battery refresh on Linux."""
from contextlib import ExitStack
from datetime import datetime
import json
from select import select
import sys
import time

from halcyon_devices import discover_halcyon, discover_replay_port
from input_capture import Capture, wait_for_release
from result_log import open_result_log
from suspend import parse_snapshot, sleep_clock

TAPS = {"left": ("LT1", "V"), "right": ("RT2", "Y")}
SLEEP = 7200
STAGGER = 600


def source(before, after):
    delta = [after[k]-before[k] for k in ("slot0", "slot1")]
    if delta not in ([2, 0], [0, 2]):
        raise ValueError(f"Expected a single press and release from one half, got {delta}")
    return delta.index(2)


def refreshed(a, b):
    # Compare the low 32 bits of confirmed sample time in one continuous link.
    elapsed = (b["mouseSampleMs"]-a["mouseSampleMs"]) % 2**32
    return (a["boot"] == b["boot"] and a["mouseLost"] == b["mouseLost"]
            and a["mouseLink"] and b["mouseLink"]
            and min(a["mouseBattery"], b["mouseBattery"]) >= 0
            and 0 < elapsed < 2**31)


def check_wait(start, now, slot, seconds):
    if now[f"slot{slot}"] != start[f"slot{slot}"]:
        raise ValueError("Resting half sent input during the wait")
    losses = now[f"lost{slot}"] - start[f"lost{slot}"]
    if losses:
        if losses != 1 or not SLEEP-10 <= seconds <= SLEEP+180:
            raise ValueError(f"Unexpected disconnect after {seconds:.0f} s")
        return True
    if seconds > SLEEP+180:
        raise TimeoutError("No disconnect observed within 123 minutes")
    return False


def matches(step, events):
    if step == "ball":
        return bool(events) and all(e[0] == "move" for e in events)
    if step == "right dial":
        return bool(events) and all(e[0] == "wheel" and e[1] < 0 for e in events)
    if step == "left dial":
        keys = {"KEY_LEFTCTRL", "KEY_LEFTMETA", "KEY_RIGHT"}
        return (len(events) == 6 and {tuple(e) for e in events} ==
                {(op, k) for k in keys for op in ("down", "up")})
    key = "KEY_"+TAPS[step][1]
    return events == [["down", key], ["up", key]]


def prompt(step):
    if step == "ball":
        return "Roll the EM06 briefly, then stop."
    if step.endswith("dial"):
        return f"Turn the {step} ONE click clockwise."
    address, letter = TAPS[step]
    return f"Tap {address} ({letter}) once."


def action(capture, step, log, wake=False):
    capture.read(0)
    capture.events.clear()
    if capture.held:
        raise ValueError("Release all controls before the next step")
    print(("WAKE — " if wake else "")+prompt(step), flush=True)
    cue = time.monotonic()
    first = last = None
    while time.monotonic()-cue < 12:
        n = len(capture.events)
        capture.read(.03)
        now = time.monotonic()
        if len(capture.events) > n:
            if first is None:
                first = now
            last = now
        if last and not capture.held and now-last > .4:
            break
    events = [e[1] for e in capture.events]
    ok = matches(step, events) and not capture.held
    # Retain only test outcomes and counts, never arbitrary keystrokes.
    log("action", step=step, wake=wake, count=len(events), matched=ok,
        cue_ms=None if first is None else round(1000*(first-cue), 1))
    if not ok:
        if wake and not events:
            print("No first tap seen. Checking a second tap.", flush=True)
            action(capture, step, log)
            return False
        raise ValueError(f"Unexpected or missing output for {step}")
    return True


def guided(api, paths, read, log, steps, wake=None):
    # Never hold an exclusive input grab during either long wait.
    with ExitStack() as stack:
        devices = []
        for path in paths:
            device = api.InputDevice(path)
            stack.callback(device.close)
            devices.append(device)
        wait_for_release(devices)
        for d in devices:
            d.grab()
            stack.callback(d.ungrab)
        capture = Capture(devices, api.ecodes)
        recent = read()
        slots = {}
        passed = True
        for step in steps:
            ok = action(capture, step, log, step == wake)
            passed &= ok
            current = read()
            if step in TAPS:
                slots[step] = source(recent, current)
            if step.endswith("dial"):
                side = step.split()[0]
                if side in slots and current[f"slot{slots[side]}"] == recent[f"slot{slots[side]}"]:
                    raise ValueError("Dial output without input from the expected half")
            if step == "ball" and (not current["mouseLink"] or
                                   current["mouseRx"] <= recent["mouseRx"]):
                raise ValueError("No EM06 reports during movement")
            recent = current
        return slots, recent, passed


def confirm(message):
    print("\a"+message+" Press Enter on the LAPTOP keyboard within 5 minutes.", flush=True)
    if not select([sys.stdin], [], [], 300)[0]:
        raise TimeoutError("Missed confirmation, releasing sleep inhibitor")
    input()


def run(api, paths, port, log):
    origin = sleep_clock()
    initial = None
    previous = None
    battery = False

    def read():
        nonlocal previous, battery
        port.write(b"WAKE\n")
        row = parse_snapshot(port.read_until(b"\n", 768).decode("ascii"))
        if "mouseSampleMs" not in row or row["fw"] != "865448e":
            raise ValueError("Use build 313 kyria-replay.uf2")
        log("sample", **row)
        if abs(sleep_clock()-origin) > 1:
            raise ValueError("PC slept during the test")
        if initial and any(row[k] != initial[k] for k in
                           ("boot", "fw", "errors", "drops", "reset", "suspend", "detach")):
            raise ValueError("Dongle restarted, USB changed or errors/drops increased")
        if not row["ready"] or not row["selected"]:
            raise ValueError("USB unavailable")
        if previous and refreshed(previous, row) and not battery:
            battery = True
            print("Fresh EM06 battery reading confirmed.", flush=True)
        previous = row
        return row

    def wait(start, slot, until, peer_losses, resting_peer=None):
        while True:
            time.sleep(5)
            row = read()
            if row[f"lost{1-slot}"] != peer_losses:
                raise ValueError("Other half disconnected during the wait")
            if resting_peer is not None and row[f"slot{1-slot}"] != resting_peer:
                raise ValueError("Right half sent input before its scheduled wake")
            elapsed = time.monotonic()-until+SLEEP
            if check_wait(start, row, slot, elapsed):
                return row

    initial = read()
    print("Firmware", initial["fw"], "— follow the prompts.", flush=True)
    slots, base, _ = guided(api, paths, read, log, ["ball", "right dial", "left dial", "right", "left"])
    left, right = slots["left"], slots["right"]
    if left == right:
        raise ValueError("Both taps came from the same half")
    log("mapping", **slots)
    left_due = time.monotonic()+SLEEP

    def when(deadline):
        return datetime.fromtimestamp(time.time()+deadline-time.monotonic()).strftime("%H:%M:%S")

    print("Leave both halves untouched. Return at", when(left_due-SLEEP+STAGGER),
          "for a right-hand tap.", flush=True)
    while time.monotonic() < left_due-SLEEP+STAGGER:
        time.sleep(5)
        row = read()
        if any(row[k] != base[k] for k in ("slot0", "slot1", "lost0", "lost1")):
            raise ValueError("A half was used or disconnected during the stagger")
    confirm("Ready for the right tap.")
    ids, second, _ = guided(api, paths, read, log, ["right"])
    right_due = time.monotonic()+SLEEP
    if (ids != {"right": right} or second[f"slot{left}"] != base[f"slot{left}"]
            or any(second[k] != base[k] for k in ("lost0", "lost1"))):
        raise ValueError("Unexpected input or disconnect during stagger")
    print("Leave both halves alone. Return just before", when(left_due),
          "for left wake and", when(right_due), "for right wake.", flush=True)
    asleep = wait(base, left, left_due, base[f"lost{right}"], second[f"slot{right}"])
    for side, slot in (("left", left), ("right", right)):
        due = left_due if side == "left" else right_due
        log("disconnect", side=side, slot=slot, idle_seconds=round(time.monotonic()-due+SLEEP, 1))
        confirm(f"{side.title()} disconnected. Leave it asleep.")
        ready = read()
        if any(ready[k] != asleep[k] for k in ("lost0", "lost1", "slot0", "slot1")):
            raise ValueError("Half state changed before wake prompt")
        steps = ["ball", side, side+" dial", "ball"]
        if side == "right":
            steps.insert(0, "left")
        ids, end, ok = guided(api, paths, read, log, steps, wake=side)
        if (ids[side] != slot or ("left" in ids and ids["left"] != left)
                or any(end[k] != asleep[k] for k in ("lost0", "lost1"))):
            raise ValueError("Unexpected slot change or disconnect at wake")
        if side == "left":
            clean = ok
            asleep = wait(second, right, right_due, end[f"lost{left}"])
    passed = clean and ok and battery
    log("summary", left_first=clean, right_first=ok, refreshed=battery, passed=passed)
    print("PASS" if passed else "Review first taps and battery refresh in log.")
    return int(not passed)


def main():
    import evdev
    import serial
    paths = discover_halcyon(evdev)
    name = discover_replay_port(paths)
    print("Halcyon", *paths, name)
    input("Base mode, halves on battery. Enter to confirm brief exclusive input tests. ")
    with open_result_log("halves") as out:
        print("Saving", out.name, flush=True)

        def log(kind, **fields):
            print(json.dumps(dict(at=time.time(), kind=kind, **fields)), file=out, flush=True)

        try:
            with serial.Serial(name, 115200, timeout=2, write_timeout=1, exclusive=True) as port:
                time.sleep(.3)
                port.reset_input_buffer()
                return run(evdev, paths, port, log)
        except (OSError, ValueError, KeyboardInterrupt, EOFError) as exc:
            log("stopped", reason=str(exc))
            raise


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyboardInterrupt, EOFError, ImportError) as exc:
        sys.exit(f"Stopped. {exc}")
