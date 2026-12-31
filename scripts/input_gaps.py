"""Summarise evtest output or run a guided Linux hardware test."""
import math
import re
import sys

import os
import argparse
import json
import time
from collections import Counter
from contextlib import ExitStack
from pathlib import Path
from select import select


def legacy():
    frames = []
    motion = False
    keys = 0
    for line in sys.stdin:
        if "(EV_REL)" in line and ("(REL_X)" in line or "(REL_Y)" in line):
            motion = True
        if "(EV_KEY)" in line and "value 1" in line:
            keys += 1
        if "SYN_REPORT" in line:
            match = re.search(r"time (\d+\.\d+)", line)
            if match and motion:
                frames.append(float(match[1]))
            motion = False
    if len(frames) < 2 or frames[-1] <= frames[0]:
        sys.exit("Need two or more timed movement reports. Check the pointer event device.")
    gaps = sorted((b-a)*1000 for a,b in zip(frames,frames[1:]))
    print(f"{len(frames)} movement frames, {keys} button/key presses on this interface")
    print(f"{len(gaps)/(frames[-1]-frames[0]):.1f} frames/s")
    for p in (50,95,99,100):
        print(f"p{p} gap {gaps[math.ceil(p*len(gaps)/100)-1]:.3f} ms")


def load_plan(path):
    steps = json.loads(Path(path).read_text())
    if not isinstance(steps, list) or not steps:
        raise ValueError("Expected a nonempty array of steps")
    for i, s in enumerate(steps, 1):
        def check(ok):
            if not ok:
                raise ValueError(f"Invalid step {i}. See docs/hardware-tests.md")
        check(isinstance(s, dict) and set(s) <=
              {"prompt", "sequence", "max_gap_ms", "seconds", "minimum"})
        check(isinstance(s.get("prompt"), str) and s["prompt"].strip()
              and s["prompt"].isprintable())
        if "sequence" in s:
            check("seconds" not in s and "minimum" not in s)
            names = s["sequence"]
            check(isinstance(names, list) and names)
            limit = s.get("max_gap_ms", 1000)
            check(type(limit) in (float, int) and 0 < limit <= 60000)
        else:
            check("max_gap_ms" not in s and type(s.get("seconds")) in (float, int)
                  and 0 < s["seconds"] <= 120)
            names = s.get("minimum")
            check(isinstance(names, dict) and names and
                  all(type(v) is int and v > 0 for v in names.values()))
        check(all(isinstance(n, str) and n != "KEY_ESC" and
                  re.fullmatch(r"(?:KEY|BTN)_[A-Z0-9_]+|MOVE|WHEEL|PAN", n) for n in names))
    return steps


def evaluate(step, events):
    # Events are (Linux timestamp, token). Ignore incidental ball movement
    # in sequence tests unless the routine explicitly asks for it.
    expected = step.get("sequence")
    counts = Counter(n for _, n in events)
    result = {"counts": dict(counts)}
    if expected:
        hits = [(t, n) for t, n in events if n in expected or n.startswith(("KEY_", "BTN_"))]
        actual = [n for _, n in hits]
        gaps = [(b[0]-a[0])*1000 for a, b in zip(hits, hits[1:])]
        result.update(observed=actual, gaps_ms=[round(g, 3) for g in gaps])
        ok = actual == expected and all(g <= step.get("max_gap_ms", math.inf)+0.001 for g in gaps)
    else:
        ok = all(counts[n] >= value for n, value in step["minimum"].items())
    times = [t for t, n in events if n == "MOVE"]
    if len(times) > 1 and times[-1] > times[0]:
        gaps = sorted((b-a)*1000 for a, b in zip(times, times[1:]))
        result["movement_hz"] = round(len(gaps)/(times[-1]-times[0]), 2)
        result["movement_gaps_ms"] = {f"p{p}": round(gaps[math.ceil(p*len(gaps)/100)-1], 3)
                                      for p in (50, 95, 99, 100)}
    result["status"] = "pass" if ok else "fail"
    return result


class Reader:
    def __init__(self, devices, codes):
        self.devices = devices
        self.codes = codes
        self.axes = {d.fd: set() for d in devices}
        self.held = set()

    def read(self, timeout):
        c = self.codes
        batch = []
        for d in select(self.devices, [], [], timeout)[0]:
            axes = self.axes[d.fd]
            for e in d.read():
                if e.type == c.EV_SYN:
                    if e.code == c.SYN_DROPPED:
                        raise OSError("Linux lost input events. Repeat the run.")
                    if e.code == c.SYN_REPORT:
                        batch.extend((e.timestamp(), n) for n in sorted(axes))
                        axes.clear()
                elif e.type == c.EV_REL and e.value:
                    if e.code in (c.REL_X, c.REL_Y):
                        axes.add("MOVE")
                    elif e.code in (8, 11):
                        axes.add("WHEEL")
                    elif e.code in (6, 12):
                        axes.add("PAN")
                elif e.type == c.EV_KEY:
                    key = (d.fd, e.code)
                    if e.value == 0:
                        self.held.discard(key)
                    elif e.value == 1:
                        self.held.add(key)
                        name = c.keys.get(e.code, f"KEY_{e.code}")
                        if isinstance(name, (tuple, list)):
                            name = next((n for n in name if n != "BTN_MOUSE"), name[0])
                        batch.append((e.timestamp(), name))
        return sorted(batch, key=lambda pair: pair[0])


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


def attempt(reader, step):
    events = []
    start = time.monotonic()
    deadline = start + 20
    timed = "seconds" in step
    running = False
    while True:
        now = time.monotonic()
        if now >= deadline:
            break
        batch = reader.read(min(.05, deadline-now))
        if any(n == "KEY_ESC" for _, n in batch):
            return events, "manual failure"
        for t, name in batch:
            if timed and not running and name not in step["minimum"]:
                continue
            if not timed and name not in step["sequence"] and name in ("MOVE", "WHEEL", "PAN"):
                continue
            if not running:
                running = True
                if timed:
                    deadline = time.monotonic() + step["seconds"]
                    print(f"  GO for {step['seconds']} seconds", flush=True)
                    end_stamp = t + step["seconds"]
            if timed and t >= end_stamp:
                continue
            events.append((t, name))
            if not timed and len(events) == len(step["sequence"]):
                deadline = time.monotonic() + .20
    return events, None if running else "no input"


def guide(reader, steps, out):
    print("Esc = failed attempt. After each result press Enter to continue, R to retry, Q to quit.")
    failed = 0
    for i, step in enumerate(steps, 1):
        while True:
            print(f"\n[{i}/{len(steps)}] {step['prompt']}", flush=True)
            if "seconds" in step:
                print("  Timer starts with the first requested input.", flush=True)
            events, reason = attempt(reader, step)
            result = evaluate(step, sorted(events, key=lambda pair: pair[0]))
            if reason:
                result.update(status="fail", reason=reason)
            print("\n ", json.dumps(result), flush=True)
            out.write(json.dumps({"step": i, **step, **result})+"\n")
            out.flush()
            print("  Enter next / R retry / Q quit", flush=True)
            until = time.monotonic()+30
            while True:
                if time.monotonic() >= until:
                    raise TimeoutError("Review timed out. Devices released.")
                action = next((n for _, n in reader.read(.2)
                               if n in ("KEY_ENTER", "KEY_R", "KEY_Q")), None)
                if action:
                    break
            if action == "KEY_Q":
                return 2
            until = time.monotonic()+5
            while reader.held:
                if time.monotonic() >= until:
                    raise TimeoutError("Release all controls and try again.")
                reader.read(.05)
            if action == "KEY_ENTER":
                failed += result["status"] == "fail"
                break
    print(f"Finished. {len(steps)-failed}/{len(steps)} passed.")
    return int(bool(failed))


def main():
    if len(sys.argv)>1 and sys.argv[1]=="--replay":
        import replay
        del sys.argv[1]
        return replay.main()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--list", action="store_true", help="list Linux input interfaces")
    parser.add_argument("--check", metavar="PLAN", help="preview instructions offline")
    parser.add_argument("--run", metavar="PLAN", help="run a JSON routine")
    parser.add_argument("--out", default="input-results.jsonl")
    parser.add_argument("devices", nargs="*", help="optional event paths (default: detect Halcyon)")
    args = parser.parse_args()
    if not sys.argv[1:]:
        return legacy()
    if args.check:
        for i, step in enumerate(load_plan(args.check), 1):
            print(i, step["prompt"])
        return 0
    if not args.list and not args.run:
        parser.error("Use --run PLAN with optional event paths, --check PLAN or --list")
    import evdev
    if args.list:
        for path in evdev.list_devices():
            with ExitStack() as stack:
                device = evdev.InputDevice(path)
                stack.callback(device.close)
                print(path, device.name, device.phys)
        return 0
    steps = load_plan(args.run)
    if not args.devices:
        from halcyon_devices import discover_halcyon
        args.devices = discover_halcyon(evdev)
    with ExitStack() as stack:
        devices = []
        for path in args.devices:
            device = evdev.InputDevice(path)
            stack.callback(device.close)
            print(path, device.name, device.phys)
            devices.append(device)
        keys = set().union(*(d.capabilities().get(evdev.ecodes.EV_KEY, []) for d in devices))
        if not {evdev.ecodes.KEY_ESC, evdev.ecodes.KEY_ENTER} <= keys:
            parser.error("Include the keyboard interface for Esc and Enter")
        print("Selected devices will be grabbed exclusively. Reports include key names.")
        input("Release all buttons. Press Enter to start or Ctrl+C to cancel. ")
        wait_for_release(devices)
        out = stack.enter_context(open(args.out, "x", encoding="utf8",
                                       opener=lambda path, flags: os.open(path, flags, 0o600)))
        for device in devices:
            device.grab()
            stack.callback(device.ungrab)
        # Discard events queued while answering the terminal prompt.
        for device in devices:
            until = time.monotonic() + 1
            while device.read_one() is not None:
                if time.monotonic() >= until:
                    raise TimeoutError("Keep devices still during startup.")
        reader = Reader(devices, evdev.ecodes)
        return guide(reader, steps, out)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except ModuleNotFoundError:
        sys.exit("Install python3-evdev and python3-serial for live tests")
    except (OSError, ValueError, KeyError, TypeError, EOFError, KeyboardInterrupt) as error:
        sys.exit(f"Stopped. {error}")
