"""Upload bounded physical input cases, capture Linux outputs, compare and report."""
from halcyon_devices import discover_halcyon, usb_parent
import argparse
import json
import math
import re
import sys
import time
from contextlib import ExitStack
from pathlib import Path
from input_capture import Capture, wait_for_release
from result_log import open_result_log

ROOT = Path(__file__).resolve().parents[1]
POSITIONS = {k: int(v) for k, v in re.findall(
    r"^#define (\w+) (\d+)$", (ROOT/"config/layout.generated.h").read_text(), re.M)}
ALLOWED = set("LT1 LT2 LT4 LT5 RT4 RT5 LM1 LM2 LM3 LM4 LM5 RM1 RM2 RM3 RM4 RM5 LL2 LL4 RL4 LU1 M1 M2 M4 M5 M6 M7".split())


def compile_case(case):
    rows, held = [], set()
    for ms, op, *args in case["inputs"]:
        if type(ms) != int or not (rows[-1][0] if rows else 0) <= ms <= 15000:
            raise ValueError("Use ordered integer times from 0 to 15000 ms")
        if op in ("down", "up"):
            p, = args
            if p not in ALLOWED or (p in held) == (op == "down"):
                raise ValueError(f"Invalid {op} for {p}")
            held.symmetric_difference_update([p])
            row = (ms, int(op == "down"), POSITIONS[p], 0)
        elif op == "turn":
            side, ticks = args
            if side not in ("left", "right") or type(ticks) != int or abs(ticks) != 1:
                raise ValueError("Use one signed detent per turn")
            row = (ms, 4, int(side == "right"), ticks)
        elif op in ("move", "scroll"):
            a, b = args
            limit = 127 if op == "scroll" else 32767
            if not all(type(n) == int and abs(n) <= limit for n in args):
                raise ValueError("Invalid displacement")
            row = (ms, 2 if op == "move" else 3, a, b)
        else:
            raise ValueError(f"Unknown action {op}")
        rows.append(row)
    if held or not 1 <= len(rows) <= 1024:
        raise ValueError(f"Need 1–1024 events and balanced edges. Held {held}")
    return rows


def load(path):
    cases = json.loads(Path(path).read_text())
    if not isinstance(cases, list) or not cases:
        raise ValueError("Expected a nonempty array")
    for case in cases:
        if not case["name"].isprintable() or not isinstance(case["expected"], list):
            raise ValueError("Invalid case")
        compile_case(case)
    return cases


class Link:
    def __init__(self, port):
        self.port = port

    def ask(self, cmd, expected="OK"):
        self.port.write((cmd+"\n").encode("ascii"))
        raw = self.port.readline()
        if not raw.endswith(b"\n"):
            raise OSError(f"No complete reply to {cmd}. Check the replay image and port")
        reply = raw.decode("ascii").strip()
        if expected is not None and reply != expected:
            raise OSError(f"{cmd} returned {reply!r}. Check Base mode and release all controls")
        return reply

    def state(self):
        state, cursor = map(int, self.ask("?", None).split())
        if state in (0, 5):
            raise OSError(f"Replay stopped after {cursor} inputs")
        return state


def equivalent(expected, observed, groups):
    # Only reorder adjacent, independent changes of the same polarity
    # within one evdev report. Never move a release across a press or axis.
    if len(expected) != len(observed):
        return False
    i = 0
    while i < len(observed):
        j = i+1
        op = observed[i][0]
        if op in ("up","down"):
            while j < len(observed) and groups[j] == groups[i] and observed[j][0] == op:
                j += 1
        if sorted(expected[i:j]) != sorted(observed[i:j]):
            return False
        i = j
    return True


def assess(case, events, actual):
    events = sorted(events, key=lambda x: x[0])
    observed = [row[1] for row in events]
    groups = [row[2] if len(row)>2 else i for i,row in enumerate(events)]
    late = [us - row[0]*1000 for row, us in zip(case["inputs"], actual)]
    ordered = sorted(late)
    timing = {str(p): ordered[math.ceil(len(ordered)*p/100)-1] for p in (50,95,99,100)}
    ok = equivalent(case["expected"], observed, groups) and len(actual) == len(case["inputs"])
    return dict(name=case["name"], passed=ok, expected=case["expected"], observed=observed,
                report_ids=groups, output_ms=[round((row[0]-events[0][0])*1000, 3) for row in events],
                inputs=case["inputs"], actual_us=actual, lateness_us=timing)


def run_case(link, capture, case):
    link.ask("CLEAR")
    rows = compile_case(case)
    for row in rows:
        link.ask("+"+" ".join(map(str, row)))
    # Let prior-idle suppression expire before the next case.
    for _ in range(6):
        time.sleep(.1)
        link.state()
    capture.read(0)
    capture.events.clear()
    link.ask("RUN")
    deadline = time.monotonic()+rows[-1][0]/1000+4
    done = None
    while True:
        capture.read(.01)
        now = time.monotonic()
        if now > deadline:
            raise TimeoutError("Replay did not finish")
        if link.state() == 4 and done is None:
            done = now
        if done is not None and now-done >= .45:
            break
    capture.read(0)
    stamps = [list(map(int,link.ask(f"@{i}", None).split())) for i in range(len(rows))]
    result = assess(case, capture.events, [row[0] for row in stamps])
    result["usb_completion_us"] = [row[1] if len(row)>1 and row[1]!=4294967295 else None
                                   for row in stamps]
    result["over_1ms"] = sum(t[0]-r[0]*1000 > 1000 for t,r in zip(stamps,rows))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("suite", type=Path)
    parser.add_argument("devices", nargs="*")
    parser.add_argument("--port", default="/dev/ttyACM0")
    parser.add_argument("--out", type=Path, help="result file (default: logs/replay-PLAN-TIMESTAMP.jsonl)")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    cases = load(args.suite)
    for case in cases:
        print(case["name"], len(case["inputs"]), "inputs")
    if args.check:
        return 0
    import evdev
    import serial
    with ExitStack() as stack:
        usb = usb_parent("tty", args.port)
        devices = []
        for path in args.devices or discover_halcyon(evdev, usb):
            if usb_parent("input", path) != usb:
                parser.error(f"{path} is on a different USB device to {args.port}")
            d = evdev.InputDevice(path)
            stack.callback(d.close)
            print(path, d.name, d.phys)
            devices.append(d)
        c = evdev.ecodes
        if not any(c.KEY_V in d.capabilities().get(c.EV_KEY, []) for d in devices) or not any(
                c.BTN_LEFT in d.capabilities().get(c.EV_KEY, []) for d in devices):
            parser.error("Select both keyboard and pointer")
        input("Confirm these are the replay dongle interfaces. Base mode. Press Enter to grab. ")
        wait_for_release(devices)
        port = stack.enter_context(serial.Serial(args.port, 115200, timeout=1.5,
                                                write_timeout=1, exclusive=True))
        port.dtr = True
        time.sleep(.25)
        port.reset_input_buffer()
        link = Link(port)
        version = link.ask("HELLO", None)
        if version not in ("KYRIA1","KYRIA2"):
            raise OSError("Unexpected replay protocol")
        if version == "KYRIA1":
            print("Legacy firmware. USB completion timing unavailable.")
        link.ask("STOP")
        out = stack.enter_context(open_result_log("replay", args.suite, args.out))
        print(f"Saving results to {out.name}", flush=True)
        for d in devices:
            d.grab()
            stack.callback(d.ungrab)
        capture = Capture(devices, c)
        failures = 0
        try:
            link.ask("ARM")
            print("Tap LT3 once to start. Tap again to abort. Leave the ball still.", flush=True)
            deadline = time.monotonic()+30
            while link.state() != 2:
                if time.monotonic() > deadline:
                    raise TimeoutError("Start timed out")
                time.sleep(.05)
            for case in cases:
                print(case["name"], flush=True)
                result = run_case(link, capture, case)
                print("PASS" if result["passed"] else "FAIL", "lateness µs", result["lateness_us"])
                result["protocol"] = version
                if result["over_1ms"]:
                    print(result["over_1ms"], "injections over 1 ms late")
                failures += not result["passed"]
                out.write(json.dumps(result)+"\n")
                out.flush()
            stats = [link.ask("STATS", None)]
            for _ in range(12):
                line = port.readline().decode("ascii").strip()
                if not line:
                    break
                stats.append(line)
            print(*stats, sep="\n")
            out.write(json.dumps({"metrics": stats})+"\n")
        finally:
            link.ask("STOP")
            time.sleep(.5)
        print(f"{len(cases)-failures}/{len(cases)} passed. {out.name}")
        return int(bool(failures))


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, TypeError, OSError, KeyboardInterrupt, EOFError, ImportError) as exc:
        sys.exit(f"Stopped. {exc}")
