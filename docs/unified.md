# Unified input experiment

Baseline [85fe6b5](https://github.com/smcateer/zmk-halcyon-config/tree/85fe6b5). The figures in the budget refer to the dongle. [Baseline ZMK](https://github.com/smcateer/zmk/tree/7a494107eb2da56e42c7514d4d7acb039b980715/app/src) imports [Zephyr](https://github.com/zmkfirmware/zephyr/tree/v4.1.0%2Bzmk-fixes).

## Before

| Input | Path on the dongle |
| --- | --- |
| Ordinary down and up | `split/bluetooth/central.c` compares consecutive bitmaps, queues edges, drains on system work. split/central.c stamps uptime. event_manager.c calls listeners inline. keymap.c saves the active layer mask on press and uses it for release. Behaviour raises a keycode, hid_listener.c updates HID and sends. |
| Home row, combo | behavior_hold_tap.c and combo.c can capture positions, defer a decision to delayable work and replay. Combo expiry uses the first press time. No sleep waiting for the next key. |
| Mode | behavior_kyria_mode.c serialises selection, release and keycode consumption under a mutex. Expiry work checks the current deadline again. |
| Encoder | Same split queue, sensor event, layer bindings, sensor rotate accumulator. At detent time encoder_turn selects an adjacent held key. First task switch takes <kbd>Alt</kbd>, release gives it back. Other taps use behavior_queue.c, which may run the first item inline and schedule the rest. |
| Native buttons, side | GATT notification, epoch and arrival time, 64-entry queue, system work. Bit differences become local positions. The original profile used keyboard bit zero for `M7`. `M1` and `M2` can be captured by screenshot. |
| Ball, wheel and pan | Same worker emits separate relative axes with sync on the last. Zephyr input thread calls the pointing listener, patched for signed half ticks and negotiated resolution. An unchecked failed enqueue can separate an axis from sync. |
| Middle | Decoder withholds `M5`, accumulates travel and signed vertical counts. It emits a tap on release or calls the synchronous zoom behaviour shared with NUM. This can overtake earlier queued motion. |
| Disconnect | Split synthesises releases from its bitmap. EM06 invalidates the epoch, purges, schedules releases and clears pending middle. Its host already disconnects on overflow. Split queue puts ignore failure. |

## Choice

Keep ZMK for timed keys, bindings, layer snapshots, Studio, sensors and HID. Put a small, synchronous physical decision function before ordinary bindings and at detent resolution. It can see held addresses without turning every axis into a key or waiting for a home-row decision.

* Additional ZMK event types would preserve listener conventions but scan subscriptions for every sample and still need shared state and replay boundaries.
* [Input processors](https://zmk.dev/docs/keymaps/input-processors/usage) suit layer-dependent scaling. Zephyr's individual axes don't carry a complete frame, split source and press time together.
* A private scheduler and full replacement for ZMK would own all timeouts but duplicate combo, sticky, hold-tap, storage and release semantics. A single extra FIFO would also put typing behind every ball sample.

## Budget

[Baseline job 163756449892](https://github.com/smcateer/zmk-halcyon-config/actions/runs/52895135956/job/163756449892) reports 330184 B flash and 121126 B RAM. Its .config shows system work priority -1, stack 2048 B, input priority 0 with 16 messages, low priority work 10, split central queue 5, behaviour queue 768. Split requests 6 units (7.5 ms), EM06 9–12 (11.25–15 ms), about 133 and 67–89 connection opportunities/s. Several notifications can arrive together. Actual report rates and negotiated intervals need hardware. USB poll interval 1 ms. usb_hid.c can wait 30 ms on the ready semaphore per write. Even a zero-cost decision can't guarantee sub-ms completion of three writes.

Target p99 below 1 ms before transport for ordinary decisions, no lost edges or samples in normal use. Preserve sample boundaries, acceleration, direction reversals and fractional counts. Measure congestion separately.

## What changed

![Inputs and output paths](images/input.svg)

The [fork diff](https://github.com/smcateer/zmk/compare/7a494107eb2da56e42c7514d4d7acb039b980715...460d01e78f340e7d1b73d2ef9ba4e87607a80c0d) is deliberately small. It gives the application first refusal on split positions, sensors and disconnects. It allows Zephyr's synchronous input mode by only selecting the thread priority setting in threaded mode. It also allows a complete encoder tap to occupy one behaviour queue entry. The original queue API remains available. The [current pin](../config/west.yml) also includes hold-tap deadline changes. The fork now excludes self-release from positional checks. See the [regression tests and hardware check](programming.md#test-on-the-dongle). The original branch still pins the original fork. The current upstream [pointing Kconfig](https://github.com/zmkfirmware/zmk/blob/main/app/src/pointing/Kconfig) still selects the thread priority override unconditionally.

[Physical events](../src/kyria_input.h) carry a source and dongle uptime in milliseconds. An edge has an address, state and cancellation flag. A turn has a side and signed count. A frame carries signed x, y, wheel and pan together. Source is a split slot for edges from a half, a sensor index for turns and ZMK's local source for the EM06. Pairing order doesn't determine handedness.

* Press `LT2` on Base. The [split adapter](../src/kyria_split.c) gets the edge before the old queue. The worker records the address as held and forwards the edge to ZMK. Release uses the saved layer mask, even if a thumb has changed mode. Live editing a binding in Studio while it's down is outside that guarantee.
* Roll the ball. The [host](../src/em06_host.c) validates the notification. The [adapter](../src/em06_adapter.h) compares the buttons with their previous states in HID order (`M6`, `M4`, `M5`, `M2`, `M1`, `M0`, `M3`, `M7`) then sends one frame. A release with motion applies the **new** button state to the motion. The adapter knows nothing about zoom.
* Plain frames pass straight to [output](../src/kyria_output.c), including simultaneous wheel and pan. The last nonzero axis synchronises the report. Zephyr now invokes the pointing listener inline. This removes the old 16-message handoff, where even a request to block from system work became a nonblocking put. No coalescing. Existing resolution, half-detent arithmetic and the four-step zoom cap remain.
* With `M5` down, the resolver defers the tap, suppresses ordinary movement and uses the existing 12-count travel threshold and 96-count signed zoom accumulator. Release before 280 ms and below 12 counts sends both tap edges at release time. A lost connection cancels the tap. The first zoom step acquires left <kbd>Ctrl</kbd> and sends the keyboard report before the wheel. Subsequent steps share that reference until the next edge, turn or cleanup event releases it before dispatch. A failed initial keyboard submission skips the wheel. A pending hold-tap can no longer capture the temporary modifier. Zoom explicitly consumes an excursion. It bypasses keycode listeners, including sticky-key logic, for the temporary modifier.
* Hold `LT5` on Base. Its binding arms the left encoder. The ZMK sensor accumulator converts raw samples into detents. The resolver selects the held action and consumes the pending tap. The first turn starts <kbd>Alt</kbd>, each step sends <kbd>Tab</kbd> or its reverse, release ends the hold. Ordinary queued detents keep the existing 40 ms tap duration. A full queue used to be able to accept a press and refuse its release. The fork reserves both together.

## Ordering and failure

Two independent 64-entry FIFOs share the system workqueue. Each worker takes one item and resubmits at the tail if needed. BLE callbacks copy and schedule. They never wait for HID. A steady stream from one producer can't fill the other's queue. A slow USB write can still delay both. There's no lock held over behaviour dispatch or USB I/O.

Order within each FIFO is arrival order. Across FIFOs the worker which runs first wins, including ties. This deliberately allows a new edge to pass a backlog of old frames. We don't sort by clocks on independent devices. Within a report all button changes precede displacement. Split timestamps are now taken before queueing, which can affect borderline taps. Timers run in workqueue order, with ZMK's captured timestamps and the mode deadline recheck. Physical state updates before delayed ZMK decisions. The dedicated test image can inject synthetic inputs at the resolver. ZMK’s own combo replays and generated keycodes cannot feed back into it.

On split disconnect the slot epoch changes. Cleanup releases delivered positions before processing new samples. Old queued events for that slot are skipped. Overflow drops the split backlog and releases both slots. Held keys may need releasing and pressing again. The EM06 retains its own epoch, purge and disconnect-on-overflow policy. An item already being processed can finish. Ordinary ZMK releases can complete a pending tap, including after a disconnect. Already accepted macros and detents can finish too. No guarantee of delivery after endpoint failure. The special cleanup for a pending zoom never clicks.

The [C maps](../config/keymap.c) select [callbacks and temporary overrides](../config/interactions.c). `M5` captures the ball and both scroll axes until release. Encoder holds use the same override lookup. See [programming](programming.md) for precedence and how to change a binding.

For another device, allocate distinct positions in [layout.json](../config/layout.json), regenerate the layout, map the device's reports to the same edges and frames, and provide disconnect cleanup. A replacement ball can use all eight positions. For another transformation, write a callback, bind it in the map and add a replay test. Preserve the source divisor when converting scroll units. A second simultaneous ball would need separate gesture and fractional state.

## Reproducing the tests

For [guided tests and automatic replay](hardware-tests.md), start with the hardware guide. The following checks run on a development machine without a dongle.

From a checkout of this branch with a C compiler and Python 3, run

```sh
python3 tests/unified_test.py
cc -O2 -std=c11 tests/input_bench.c -o /tmp/input-bench
/tmp/input-bench
```

Set `ZMK_APP` to the pinned fork's app directory to include the one-slot queue test. The [test workflow](../.github/workflows/em06-test.yml) also covers the descriptor, buttons, diagrams, modes, status cancellation, bonds and migration. The mock clock advances by event timestamp. The tests exercise the C resolver, both ingress workers, queue recovery, timing histograms and USB error counters. They don't emulate the complete ZMK listener chain or RF transport.

### Host timings

These historical figures predate programmable maps. Repeat the benchmark above to measure the current resolver.

One x86-64 Linux run with GCC 14.2, -O2. Nanoseconds per frame, percentiles of 2,000 batch means of 1,024 frames each. The baseline calls the original gesture calculation. The routed run adds physical decisions, including zoom edges on a quarter-duty-cycle workload. Each pair checks the same output checksum. Both exclude decode, timing probes, ZMK, Bluetooth and USB.

| Workload | Median | p95 | p99 | Maximum |
|---|---:|---:|---:|---:|
| Plain, original | 2.05 | 2.38 | 3.74 | 650.53 |
| Plain, routed | 1.88 | 2.04 | 25.71 | 291.13 |
| Zoom mix, original | 2.89 | 3.11 | 48.31 | 1234.75 |
| Zoom mix, routed | 2.50 | 2.81 | 37.19 | 255.33 |

The first routed implementation took 11.46 ns median on plain frames. Bypassing gesture processing when no relevant hold is active removed that difference here. Host scheduling and compiler inlining dominate these tiny numbers. They establish no latency bound on the microcontroller.

## Measuring the dongle

For interactive prompts, ordered button checks and timed bursts, see [guided hardware tests](hardware-tests.md).

1. Keep the [working firmware](https://github.com/smcateer/zmk-halcyon-config/actions/runs/52895135956). With the 68-position firmware already installed, compare only `kyria-dongle.uf2`. Double-tap reset on the dongle and copy the UF2 to its boot drive. Leave the halves, bonds, Studio settings and ProtoArc profile alone. For an earlier layout see [build and rollback](build.md).
2. On Linux identify the dongle's pointer interface with `sudo evtest`. In a terminal run the following for each build. Replace eventN. Keep the ball rolling continuously for 30 seconds, then repeat while typing, turning both encoders and changing modes. Keep deliberate pauses and zoom out of these gap tests.

```sh
sudo timeout 30s stdbuf -oL evtest /dev/input/eventN | ./scripts/input_gaps.py --stream
```

3. Compare frame rate and gap percentiles over several runs. This measures Linux delivery spacing. Stopping the ball, RF conditions and hand speed all affect it. For a cleaner comparison keep DPI, USB port and host fixed.
4. On the programmable-input build, tap <kbd>FUNC</kbd> then `LT1` in a blank editor after each run. Save the output. Reboot between workloads for fresh cumulative statistics. `Q` is the larger observed queue depth, `Drop` counts failed admissions, including refused encoder taps, and `USBerr` counts failed keyboard or mouse USB calls. One overflow can discard multiple events. `Free` is unused system work stack in bytes from Zephyr's fill pattern.
5. The timing rows show count, p50, p95, p99 and maximum in microseconds. `ballQ` and `splitQ` cover submission to service. `route` times the common decision only. `edge` includes synchronous ZMK listeners, `frame` includes pointing or zoom, and `usb` covers keyboard and mouse submission including ready waits. `usbWait` measures waiting for the previous transfer, `usbTX` measures submission to the USB ready callback and `inputUSB` spans queue arrival or replay injection to that callback for directly associated reports. These intervals overlap. They exclude deferred completion, host receipt and time before BLE delivery. Percentiles are histogram upper bounds capped at the observed maximum. The 32768 Hz clock resolves about 30.5 µs. A zero means the sample fit between ticks. Status typing itself adds USB samples to later readings.
6. Separately check drag across mode changes, wheel and pan reversals, `M1`+`M2`, `M7`, short and aborted `M5`, zoom while physically holding <kbd>Ctrl</kbd>, typing during zoom, <kbd>Alt</kbd> release, status interruption, a held button at power-off, reconnect, sleep and battery reporting. The `M0`+`M3` and `M5`+`M7` hardware conflicts still apply.
7. Roll back by copying the saved baseline dongle image in bootloader mode. No settings reset. Build any revision with [Build ZMK firmware](https://github.com/smcateer/zmk-halcyon-config/actions/workflows/build.yml) on its branch, or use the linked successful run for a specific commit.

## Verification record

The [January tests](hardware-tests.md#2027-01-01-test-results) used [build 7377f24](https://github.com/smcateer/zmk-halcyon-config/actions/runs/52927200805), which includes a separate replay image. The memory comparison below is for the earlier three-image build.

[Build 261](https://github.com/smcateer/zmk-halcyon-config/actions/runs/52897289446) at `3c4d230` produced the three firmware images. [Host regression tests](https://github.com/smcateer/zmk-halcyon-config/actions/runs/52897289016) passed. The subsequent EM06 queue and metrics test additions also passed locally with UBSan, along with the optional one-slot test against the pinned fork.

| Target | Baseline flash B | Experimental flash B | Baseline RAM B | Experimental RAM B |
|---|---:|---:|---:|---:|
| Left | 204788 | 204788 | 38432 | 38432 |
| Right | 204752 | 204752 | 38408 | 38408 |
| Dongle | 330184 | 332740 | 121126 | 123366 |

The [dongle log](https://github.com/smcateer/zmk-halcyon-config/actions/runs/52897289446/job/163763725105) confirms synchronous input, stack initialisation and a 3072 B system work stack. Net cost including diagnostics is 2556 B flash and 2240 B RAM. The original idle sleep timeout warning on the dongle, USB warning on the halves and upstream deprecation warnings remain. No power settings changed.

Typing and encoder use both sustained about 125 Hz in the second physical run. We have no controlled comparison of pointer smoothness against the original firmware. [Power consumption](https://github.com/smcateer/zmk-halcyon-config/issues/37) and [recovery under faults on real hardware](https://github.com/smcateer/zmk-halcyon-config/issues/35) haven't been characterised. A four-step zoom burst can submit twelve USB reports before the next worker runs; we haven't measured the resulting [queue delays](https://github.com/smcateer/zmk-halcyon-config/issues/38) on physical hardware.
