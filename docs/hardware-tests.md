# Hardware tests on Linux

Use **kyria-dongle.uf2** for daily use, Studio and guided physical tests. Only [automatic replay](#automatic-replay) needs **kyria-replay.uf2**. Both images support the physical routines. Start on Base and run the commands from the repository root.

## Running tests

Use one command from the repository root. For help, run:

```sh
./scripts/input_gaps.py --help
```

| Option | Test | Firmware |
|---|---|---|
| `--physical` | Keyboard and trackball physical load | Normal or replay |
| `--functional` | Short guided functional checks | Normal or replay |
| `--maps` | Mapping checks including M0 precision and M3 scroll | Replay |
| `--smoke` | Replay smoke suite | Replay |
| `--timing` (or `--diagnostics`) | Timing boundaries and USB capacity | Replay |
| `--boundaries` | Ten rounds of timing boundaries | Replay |
| `--usb` | USB capacity only | Replay |
| `--stress` | Extended stress suite | Replay |

Use one test option per invocation. The runner loads the appropriate maintained specification from `routines/`, or generates the stress and timing specifications in memory on every run. There is no generated JSON file to maintain or regenerate separately. The result files retain the inputs and expected outputs for replay cases. Custom tests can still be run by passing their JSON spec path instead of a named test option (e.g. `sudo ./scripts/input_gaps.py routines/custom.json`). Add `--check` to validate and preview any test without hardware or logs.

## Repeat the physical load test

On Ubuntu, install `python3-evdev` once. Keep the ball still until the first prompt.

```sh
sudo apt install python3-evdev
sudo ./scripts/input_gaps.py --physical
```

The test option is the only argument needed for a standard hardware test. The script selects guided testing or replay, detects the devices and creates `./logs/` if needed. Results are named `YYYYMMDDHHMMSS-type.jsonl` using the local start time and the specification's `type` (e.g. `logs/20270101112623-physical.jsonl`). The runner prints the filename before collecting input. Existing reports are never overwritten; if the same test type starts twice in one second, retry in the next second. Both `logs/` and `*.jsonl` files are ignored by Git. When invoked with sudo, the runner gives new logs and any root-owned log directory to the invoking user. Reports retain their private permissions (0600) and can be read without sudo. Existing report files are left unchanged.

Check the displayed device names and press <kbd>Enter</kbd>. Roll alone, then repeat while typing V/W, clicking and tapping T, and turning the right encoder. Finish with M5 zoom. Keep rolling for the full interval. If you lose your rhythm, press <kbd>R</kbd> at review to repeat the step. Press <kbd>Enter</kbd> to accept it. Use <kbd>Esc</kbd> during a step to record a missed input and <kbd>Q</kbd> at review to quit.

Compare each step with rolling alone in the same run. See the [January results](#2027-01-01-test-results) for examples and limitations.

## Short functional checks

```sh
sudo apt install python3-evdev
./scripts/input_gaps.py --functional --check
sudo ./scripts/input_gaps.py --list
sudo ./scripts/input_gaps.py --functional
```

Both modes detect the Halcyon by USB product, interface name or /dev/input/by-id. Replay also matches the serial port. If detection is ambiguous, use `--list` to inspect the input interfaces and connect only the Halcyon dongle being tested. Check the printed names before hitting <kbd>Enter</kbd>. Only select the interfaces you intend to test. The script takes exclusive control of those interfaces while running so clicks and shortcuts don't reach the desktop. A second unselected keyboard can interrupt the foreground process with <kbd>Ctrl</kbd>+<kbd>C</kbd>. With no input a step times out after 20 seconds, then unattended review exits after 30 seconds.

* Follow the prompt. Tap <kbd>Esc</kbd> (`LT0`) if nothing happened or you want to mark a failed attempt.
* At the result, tap <kbd>Enter</kbd> (`LB0`) to advance, <kbd>R</kbd> to repeat or <kbd>Q</kbd> to exit. Release the controls before continuing. Only the last accepted attempt counts towards the final score.
* Each attempt is saved immediately as one JSON line, including retries. Reports contain observed key names and counts, so avoid typing anything private. Read the file normally using the filename printed by the script. No coordinates or raw event stream are saved.
* Exit codes are 0 for all accepted steps passing, 1 for failure or error, and 2 for a manual quit or invalid command line.

## Writing a routine

Use a JSON object with a `type` (the log filename suffix) and a `steps` array containing one object per prompt. Duplicate a step to run it several times. The type is a lowercase identifier of up to 64 characters (letters, digits, hyphens and underscores, starting with a letter or digit).

```json
{
  "type": "physical",
  "steps": [
    {"prompt":"Tap V then W quickly.","sequence":["KEY_V","KEY_W"],"max_gap_ms":100},
    {"prompt":"Spam left click and T for three seconds.","seconds":3,"minimum":{"BTN_LEFT":5,"KEY_T":5}}
  ]
}
```

A sequence checks exact down-event order, ignoring releases and autorepeat. After the requested number of events it watches another 200 ms for extras. Optional `max_gap_ms` applies to every adjacent pair. An incomplete sequence waits for <kbd>Esc</kbd> or the timeout. The report includes observed order and inter-press gaps. Movement and scrolling are ignored unless named.

A timed step starts on the first requested event. Each named count must reach its minimum. Other events are counted without affecting the verdict. This tests throughput, with no requirement for strict alternation. The movement figures use the same nearest-rank percentiles as the original evtest pipeline.

Use Linux event names for the outputs the computer should receive. `M6` produces `BTN_LEFT`, while tapping `LM3` produces `KEY_T`. `MOVE`, `WHEEL` and `PAN` count reports containing displacement on the corresponding axes. Direction and magnitude are ignored. <kbd>Esc</kbd> is reserved. An internal mode change may produce no Linux event. Test it by following it with a key whose output depends on that mode.

These timings measure Linux delivery. They include firmware decisions such as the home-row tap delay. They cannot distinguish a missed physical press from an omitted one. Use the [dongle statistics](unified.md#measuring-the-dongle) alongside them.

## Automatic replay

The [replay suite](../routines/replay.json) runs on a separate dongle image. Choose **kyria-replay.uf2** from the firmware ZIP. It replaces Studio on the serial port. Keep the ordinary **kyria-dongle.uf2** from the same ZIP for rollback. Double-tap reset and copy the chosen image. Keep the existing 68-position halves and bonds.

On Ubuntu, run from the checkout root.

```sh
sudo apt install python3-serial python3-evdev
sudo ./scripts/input_gaps.py --smoke
```

The keyboard, pointer and replay serial port are detected automatically. The runner matches the serial port to the same USB dongle as the selected input interfaces and refuses an ambiguous match. Close Studio and any serial monitor. Use a spare text editor as a fallback and avoid sensitive applications. The suite emits real HID events. The runner checks for a common USB parent, opens the serial port exclusively and grabs the two input interfaces. If keyd already holds a grab, release it before testing. Return to Base and release all controls.

Press <kbd>Enter</kbd> at the terminal prompt. Wait for the start message, then tap **`LT3`** (the <kbd>F</kbd> position) once without <kbd>FUNC</kbd>. Outside the armed session it follows the normal keymap (`F` on Base, [firmware status](status.md#what-did-i-just-flash) on FUNC). One tap authorises the whole suite. Leave the ball still. Another tap aborts, as do other physical key or button presses and turns. A missed heartbeat for 750 ms or a closed serial connection stops injection. The dongle releases owned positions and returns to Base. Deferred ZMK actions may still finish. Do not unplug during a shortcut. Reset the dongle if input state looks wrong. Only use the test image with a trusted host and trusted plans.

The runner uploads one case at a time to RAM. No rebuild is needed. It waits 600 ms for typing suppression to expire and captures for another 450 ms after the final injection. Each completed case gets one line in the report, including scheduled events, actual injection offsets in microseconds, lateness percentiles, observed Linux outputs and relative output times. The final line contains cumulative dongle metrics. The runner prints the report filename. It belongs to the invoking user and can be read without sudo.

### Writing and checking suites

Use a JSON object with a `type` (e.g. `smoke`, `maps`, `timing` or `stress`) and a `cases` array, instead of `steps`. Each case has a name, inputs and expected outputs. The bundled replay specifications and the internally generated suites use this format. An old array-only spec needs this wrapper before it can be run. Times are integer milliseconds from the start of each case. Inputs with equal timestamps retain their listed order. The firmware allows up to 1024 events within 15 seconds per case and requires paired edges. See ALLOWED in [replay.py](../scripts/replay.py) for supported positions. Pairing and settings controls are excluded. The test image uses compiled bindings. Saved Studio overrides may differ.

* `[0,"down","M5"]` and `[100,"up","M5"]` go through the resolver.
* `[30,"move",0,-96]` injects signed x and y. `[40,"scroll",2,0]` sends vertical then horizontal source counts.
* `[50,"turn","left",1]` sends one detent through the ZMK sensor path. Use -1 for the opposite direction.
* Expected output is ordered. Within one Linux SYN_REPORT frame, independent presses may swap order, as may independent releases. The comparison preserves press versus release order and duplicate counts. Use Linux key names, including releases. Wheel and pan use conventional detents, with high-resolution reports preferred. Autorepeat is ignored. Timing is diagnostic and does not decide pass/fail. USB events on different interfaces may arrive in a different order.

```sh
./scripts/input_gaps.py --smoke --check
./scripts/input_gaps.py --stress --check
sudo ./scripts/input_gaps.py --stress
```

The stress suite is generated afresh for each run. It probes 279–281 ms home-row holds, 249–251 ms encoder taps, detents around release, all press/release orders for M4–M6, 125/500/1000 Hz motion plus typing, a seeded burst and 2000 NAV excursions. It can take several minutes. Compare actual injection times when a boundary test fails. Scheduled intervals are targets. Injection uses the system workqueue and shares time with synchronous USB submissions. Stress failures and Linux report combining are possible.

This exercises the resolver, behaviour engine and host path. It bypasses the radios, physical switches and ingress queues. Run the mock overflow tests with `python3 tests/unified_test.py` and the guided routine for physical checks, especially the EM06 middle/side conflict. Reflash the ordinary image for everyday use.

## Checking the eight-button profile

Use the [arctopro-hub setup and verification steps](plumbing.md#button-assignments) to check the raw report first. Flash this branch’s replay image and run `sudo ./scripts/input_gaps.py --maps`. The first five of twelve cases check M0 toggling, signed motion, M3 hold and lock, and scroll resolution. The fifth requires high-resolution scrolling. Each axis should produce four separate quarter-detents. If you get one whole tick per axis instead, check host resolution negotiation and the captured device. The M5 reversal case checks one Ctrl hold across two steps, release before typing, reacquisition and return to precision. Also try M5 on a web page. The runner grabs the devices and cannot check application zoom. Replay injects positions after HID decoding, so check the [physical controls](build.md#checking-the-build) on the ordinary image too.

## Checking the timing changes

Flash the new replay image. Start replay with LT3 when prompted. After replay, run the second command involving input_gaps for a separate physical check.

```sh
sudo ./scripts/input_gaps.py --timing
sudo ./scripts/input_gaps.py --physical
```

The generator runs five rounds of 30 holds each (150 total). At 249 ms the encoder keys should tap. At 250 and 251 ms they should stay silent. At 279 ms the home row should tap. At 280 and 281 ms it should produce modifiers. Use `--boundaries` for a longer run of ten rounds. Check actual injection times before interpreting failures close to a deadline.

Use `--usb` for the six capacity cases. The previous 1,000 Hz run delivered all 1,020 outputs over about 1,020 ms. To check whether the shared endpoint explains the drift, compare 0, 10 and 20 extra key reports at 1,000 Hz. Compare those with 500, 950 and 980 Hz at 20 extra reports. Increasing delay with extra reports would support that explanation.

* `over_1ms` counts injections more than 1 ms behind schedule.
* With KYRIA2, `usb_completion_us` gives the time from each injection to the last immediately associated USB IN completion. A null entry has no linked completion. Deferred actions can escape this measurement.
* `report_ids` groups Linux outputs by report. Linux output times and firmware injection times have separate origins. Subtracting them directly cannot establish absolute end-to-end latency.

The physical routine compares rolling alone with rolling during typing, clicks and encoder turns, then checks zoom. It uses the real wireless links. Compare movement gaps across the first four steps. Passing the minimum counts alone cannot rule out stalls.

## 2027-01-01 test results

Kyria and ProtoArc EM06 on Ubuntu, using the experimental unified input branch. The [firmware build](https://github.com/smcateer/zmk-halcyon-config/actions/runs/52927200805) was from `7377f24`. The [runner at 3529935](https://github.com/smcateer/zmk-halcyon-config/tree/352993572016f7910807452641916ed1b0a2c35f) includes automatic interface selection.

### Physical runs

Both runs passed all five minimum-count checks. The largest gaps varied considerably between runs.

| Activity | Run 1 Hz | Worst gap (ms) | Run 2 Hz | Worst gap (ms) |
|---|---:|---:|---:|---:|
| Roll alone | 123.95 | 104.993 | 125.05 | 15.434 |
| V and W | 77.38 | 1109.951 | 125.01 | 15.294 |
| M6 and T | 119.22 | 119.277 | 102.55 | 345.020 |
| Right encoder | 124.84 | 23.025 | 125.05 | 15.287 |

In the second run, 46 V presses and 46 W presses coincided with essentially the baseline movement rate. So did 112 wheel reports from the encoder. Zoom produced equal Ctrl and wheel counts in both runs (403 each, then 476 each). Counts alone cannot establish event order.

The 1.11 s gap occurred between two movement reports. Its position in the first run is unknown. Clicking while rolling one-handed was difficult and could explain some of the variation. Neither run establishes a reproducible block. The summary cannot distinguish a physical pause from a stall. If gaps recur, repeat the affected step and the baseline, note any pauses and retain both logs. A useful follow-up is to record each gap's start time and duration alongside key activity.

### Automatic replay

The diagnostic suite passed 31 of 36 cases. All five failures were at 280 ms. All eight home-row keys tapped in every round at that setting, despite the expected modifier output. The 279 and 281 ms cases passed, as did the encoder cases at 249, 250 and 251 ms. These results predate the [positional self-release fix](programming.md#test-on-the-dongle). After a timing change, rerun the boundary suite with `sudo ./scripts/input_gaps.py --boundaries`. Check all 60 cases and inspect actual durations for any failures.

| Motion Hz | Extra key reports | Last Linux output (ms from first) | Injections over 1 ms late |
|---:|---:|---:|---:|
| 500 | 20 | 997.751 | 0 |
| 950 | 20 | 997.723 | 0 |
| 980 | 20 | 999.742 | 0 |
| 1000 | 0 | 998.946 | 0 |
| 1000 | 10 | 1008.807 | 832 |
| 1000 | 20 | 1018.724 | 943 |

All six cases delivered the expected events. Firmware counters showed zero drops and zero USB errors. At 1,000 Hz each additional key report extended the run by about 1 ms. This is consistent with saturating the shared USB path. The physical trackball ran at about 125 Hz. Replay bypasses Bluetooth and cannot establish switch-to-screen latency.

### Returning to daily use

Finish or abort replay and let the runner exit. Double-tap the dongle reset button, then copy **kyria-dongle.uf2** from the same firmware ZIP to the bootloader drive. Leave the halves and bonds alone. This restores Studio and keeps the unified input implementation. Check typing, pointer movement and scrolling, or repeat the guided test above. The January reference image at `7377f24` predates the 280 ms fix.
