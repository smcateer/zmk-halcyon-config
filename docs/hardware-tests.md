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
