# Guided hardware tests on Linux

Start on Base. Both firmware versions can run the same [routine](../routines/kyria.json). No firmware changes needed.

```sh
sudo apt install python3-evdev
/usr/bin/python3 scripts/input_gaps.py --check routines/kyria.json
sudo /usr/bin/python3 scripts/input_gaps.py --list
sudo /usr/bin/python3 scripts/input_gaps.py --run routines/kyria.json --out trial.jsonl /dev/input/event7 /dev/input/event8
```

Replace the example paths with the dongle keyboard and pointer from the list. Check the printed names before hitting <kbd>Enter</kbd>. Only select the interfaces you intend to test. The script takes exclusive control of those interfaces while running so clicks and shortcuts don't reach the desktop. A second unselected keyboard can interrupt the foreground process with <kbd>Ctrl</kbd>+<kbd>C</kbd>. With no input a step times out after 20 seconds, then unattended review exits after 30 seconds.

* Follow the prompt. Tap <kbd>Esc</kbd> (`LT0`) if nothing happened or you want to mark a failed attempt.
* At the result, tap <kbd>Enter</kbd> (`LB0`) to advance, <kbd>R</kbd> to repeat or <kbd>Q</kbd> to exit. Release the controls before continuing. Only the last accepted attempt counts towards the final score.
* Each attempt is saved immediately as one JSON line, including retries. Use a fresh filename per run. Reports contain observed key names and counts, so avoid typing anything private. With sudo the file belongs to root. Read it with `sudo cat trial.jsonl`. No coordinates or raw event stream are saved.
* Exit codes are 0 for all accepted steps passing, 1 for failure or error, and 2 for a manual quit or invalid command line.

## Writing a routine

Use a JSON array with one object per prompt. Duplicate a step to run it several times.

```json
[
  {"prompt":"Tap V then W quickly.","sequence":["KEY_V","KEY_W"],"max_gap_ms":100},
  {"prompt":"Spam left click and T for three seconds.","seconds":3,"minimum":{"BTN_LEFT":5,"KEY_T":5}}
]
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
ls -l /dev/serial/by-id/
sudo /usr/bin/python3 scripts/input_gaps.py --list
sudo /usr/bin/python3 scripts/input_gaps.py --replay routines/replay.json /dev/input/event7 /dev/input/event8 --port /dev/ttyACM0 --out trial.jsonl
```

Substitute the dongle's actual keyboard and pointer interfaces and serial port. Close Studio and any serial monitor. Use a spare text editor as a fallback and avoid sensitive applications. The suite emits real HID events. The runner checks for a common USB parent, opens the serial port exclusively and grabs the two input interfaces. If keyd already holds a grab, release it before testing. Return to Base and release all controls.

Press <kbd>Enter</kbd> at the terminal prompt. Wait for the start message, then tap **`LT3`** (the <kbd>F</kbd> position) once without <kbd>FUNC</kbd>. Outside the armed session it retains its original binding. One tap authorises the whole suite. Leave the ball still. Another tap aborts, as do other physical key or button presses and turns. A missed heartbeat for 750 ms or a closed serial connection stops injection. The dongle releases owned positions and returns to Base. Deferred ZMK actions may still finish. Do not unplug during a shortcut. Reset the dongle if input state looks wrong. Only use the test image with a trusted host and trusted plans.

The runner uploads one case at a time to RAM. No rebuild is needed. It waits 600 ms for typing suppression to expire and captures for another 450 ms after the final injection. Each completed case gets one line in the report, including scheduled events, actual injection offsets in microseconds, lateness percentiles, observed Linux outputs and relative output times. The final line contains cumulative dongle metrics. Use `sudo cat trial.jsonl` or `sudo chown "$USER" trial.jsonl` to retrieve the report. Use a fresh name each run.

### Writing and checking suites

The top-level JSON array contains cases with a name, inputs and expected outputs. Times are integer milliseconds from the start of each case. Inputs with equal timestamps retain their listed order. The firmware allows up to 1024 events within 15 seconds per case and requires paired edges. See ALLOWED in [replay.py](../scripts/replay.py) for supported positions. Pairing and settings controls are excluded. The test image uses compiled bindings. Saved Studio overrides may differ.

* `[0,"down","M5"]` and `[100,"up","M5"]` go through the resolver.
* `[30,"move",0,-96]` injects signed x and y. `[40,"scroll",2,0]` sends vertical then horizontal source counts.
* `[50,"turn","left",1]` sends one detent through the ZMK sensor path. Use -1 for the opposite direction.
* Expected output is ordered. Within one Linux SYN_REPORT frame, independent presses may swap order, as may independent releases. The comparison preserves press versus release order and duplicate counts. Use Linux key names, including releases. Wheel and pan use conventional detents, with high-resolution reports preferred. Autorepeat is ignored. Timing is diagnostic and does not decide pass/fail. USB events on different interfaces may arrive in a different order.

```sh
python3 scripts/input_gaps.py --replay routines/replay.json --check
python3 scripts/replay_stress.py > stress.json
python3 scripts/input_gaps.py --replay stress.json --check
python3 tests/replay_test.py
```

Run the longer suite with the same command as above, replacing the plan and output filenames. It probes 279–281 ms home-row holds, 249–251 ms encoder taps, detents around release, all press/release orders for M4–M6, 125/500/1000 Hz motion plus typing, a seeded burst and 2000 NAV excursions. It can take several minutes. Compare actual injection times when a boundary test fails. Scheduled intervals are targets. Injection uses the system workqueue and shares time with synchronous USB submissions. Stress failures and Linux report combining are possible.

This exercises the resolver, behaviour engine and host path. It bypasses the radios, physical switches and ingress queues. Run the mock overflow tests with `python3 tests/unified_test.py` and the guided routine for physical checks, especially the EM06 middle/side conflict. Reflash the ordinary image for everyday use.

## Checking the timing changes

Flash the new replay image and use the device paths identified above. Start replay with LT3 when prompted. After replay, run the second command involving input_gaps for a separate physical check.

```sh
python3 scripts/replay_diagnostics.py > diagnostics.json
sudo /usr/bin/python3 scripts/input_gaps.py --replay diagnostics.json /dev/input/event7 /dev/input/event8 --port /dev/ttyACM0 --out diagnostics-results.jsonl
sudo /usr/bin/python3 scripts/input_gaps.py --run routines/physical-load.json --out physical.jsonl /dev/input/event7 /dev/input/event8
```

The generator runs five rounds of 150 holds in total. At 249 ms the encoder keys should tap. At 250 and 251 ms they should stay silent. At 279 ms the home row should tap. At 280 and 281 ms it should produce modifiers. Use `--only boundaries --rounds 10` for a longer run. Check actual injection times before interpreting failures close to a deadline.

Use `--only usb` for the six capacity cases. The previous 1,000 Hz run delivered all 1,020 outputs over about 1,020 ms. To check whether the shared endpoint explains the drift, compare 0, 10 and 20 extra key reports at 1,000 Hz. Compare those with 500, 950 and 980 Hz at 20 extra reports. Increasing delay with extra reports would support that explanation.

* `over_1ms` counts injections more than 1 ms behind schedule.
* With KYRIA2, `usb_completion_us` gives the time from each injection to the last immediately associated USB IN completion. A null entry has no linked completion. Deferred actions can escape this measurement.
* `report_ids` groups Linux outputs by report. Linux output times and firmware injection times have separate origins. Subtracting them directly cannot establish absolute end-to-end latency.

The physical routine compares rolling alone with rolling during typing, clicks and encoder turns, then checks zoom. It uses the real wireless links. Compare movement gaps across the first four steps. Passing the minimum counts alone cannot rule out stalls.
