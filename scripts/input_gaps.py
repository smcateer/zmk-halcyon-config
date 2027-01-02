#!/usr/bin/python3
"""Run Kyria hardware tests from the repository root."""
import math
import re
import sys

import argparse
import json
import time
from collections import Counter
from contextlib import ExitStack
from pathlib import Path
from hardware_spec import ROOT, BUILTINS, builtin_spec, load_spec
from halcyon_devices import discover_halcyon
from input_capture import Reader, wait_for_release
from result_log import open_result_log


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


def validate_steps(steps):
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


def run_guided(steps, test_type):
    import evdev
    with ExitStack() as stack:
        devices = []
        for path in discover_halcyon(evdev):
            device = evdev.InputDevice(path)
            stack.callback(device.close)
            print(path, device.name, device.phys)
            devices.append(device)
        keys = set().union(*(d.capabilities().get(evdev.ecodes.EV_KEY, []) for d in devices))
        if not {evdev.ecodes.KEY_ESC, evdev.ecodes.KEY_ENTER} <= keys:
            raise ValueError("The Halcyon keyboard must supply Esc and Enter")
        print("Selected devices will be grabbed exclusively. Reports include key names.")
        input("Release all buttons. Press Enter to start or Ctrl+C to cancel. ")
        wait_for_release(devices)
        out = stack.enter_context(open_result_log(test_type))
        print(f"Saving results to {out.name}", flush=True)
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


def main():
    parser = argparse.ArgumentParser(
        description=__doc__,
        epilog="Guided tests work with normal firmware; replay tests require the "
               "replay image and physical LT3 confirmation. Results go to ./logs/ "
               "automatically. See docs/hardware-tests.md.")
    selection = parser.add_mutually_exclusive_group()
    for name, (description, _) in BUILTINS.items():
        flags = ["--" + name]
        if name == "timing":
            flags.append("--diagnostics")
        selection.add_argument(*flags, dest="suite", action="store_const",
                               const=name, help=description)
    selection.add_argument("--interrupt", action="store_true",
                           help="test replay timeout and manual cancellation on build 308")
    selection.add_argument("spec", nargs="?", type=Path, help="custom JSON test spec")
    selection.add_argument("--list", action="store_true", help="list Linux input interfaces")
    selection.add_argument("--stream", action="store_true", help="summarise evtest from stdin")
    parser.add_argument("--check", action="store_true", help="validate and preview without hardware")
    args = parser.parse_args()
    if args.check and (args.list or args.stream or not (args.suite or args.spec or args.interrupt)):
        parser.error("--check requires a test selection")
    if args.stream:
        return legacy()
    if args.list:
        import evdev
        for path in evdev.list_devices():
            with ExitStack() as stack:
                device = evdev.InputDevice(path)
                stack.callback(device.close)
                print(path, device.name, device.phys)
        return 0
    if not (args.suite or args.spec or args.interrupt):
        parser.print_help()
        return 0
    if not args.check and Path.cwd().resolve() != ROOT:
        raise ValueError("Run hardware tests from the repository root")
    if args.interrupt:
        import replay
        if args.check:
            print("Replay holds M6 twice. Check automatic timeout and LT3 cancellation, then V after each.")
            return 0
        return replay.run([], "interrupt", interruptions=True)
    spec = builtin_spec(args.suite) if args.suite else load_spec(args.spec)
    if "steps" in spec:
        steps = validate_steps(spec["steps"])
        if args.check:
            for i, step in enumerate(steps, 1):
                print(i, step["prompt"])
            return 0
        return run_guided(steps, spec["type"])
    import replay
    cases = replay.validate_cases(spec["cases"])
    for case in cases:
        print(case["name"], len(case["inputs"]), "inputs")
    if args.check:
        return 0
    return replay.run(cases, spec["type"])


if __name__ == "__main__":
    try:
        sys.exit(main())
    except ModuleNotFoundError:
        sys.exit("Install python3-evdev and python3-serial for live tests")
    except (OSError, ValueError, KeyError, TypeError, EOFError, KeyboardInterrupt) as error:
        sys.exit(f"Stopped. {error}")
