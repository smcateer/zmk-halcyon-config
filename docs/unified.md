# Unified input experiment

Baseline [85fe6b5](https://github.com/smcateer/zmk-halcyon-config/tree/85fe6b5). The job numbers below refer to the dongle. [Pinned ZMK](https://github.com/smcateer/zmk/tree/7a494107eb2da56e42c7514d4d7acb039b980715/app/src) imports [Zephyr](https://github.com/zmkfirmware/zephyr/tree/v4.1.0%2Bzmk-fixes).

## Before

| Input | Path on the dongle |
| --- | --- |
| Ordinary down and up | split/bluetooth/central.c differences a bitmap, queues edges, drains on system work. split/central.c stamps uptime. event_manager.c calls listeners inline. keymap.c saves the active layer mask on press and uses it for release. Behaviour raises a keycode, hid_listener.c updates HID and sends. |
| Home row, combo | behavior_hold_tap.c and combo.c can capture positions, defer a decision to delayable work and replay. Combo expiry uses the first press time. No sleep waiting for the next key. |
| Mode | behavior_kyria_mode.c serialises selection, release and keycode consumption under a mutex. Expiry work checks the current deadline again. |
| Encoder | Same split queue, sensor event, layer bindings, sensor rotate accumulator. At detent time encoder_turn selects an adjacent held key. First task switch takes Alt, release gives it back. Other taps use behavior_queue.c, which may run the first item inline and schedule the rest. |
| Native buttons, side | GATT notification, epoch and arrival time, 64-entry queue, system work. Bit differences become local positions. Keyboard bit zero becomes M7. M1 and M2 can be captured by screenshot. |
| Ball, wheel and pan | Same worker emits separate relative axes with sync on the last. Zephyr input thread calls the pointing listener, patched for signed half ticks and negotiated resolution. An unchecked failed enqueue can separate an axis from sync. |
| Middle | Decoder withholds M5, accumulates travel and signed vertical counts. It emits a tap on release or calls the synchronous zoom behaviour shared with NUM. This can overtake earlier queued motion. |
| Disconnect | Split synthesises releases from its bitmap. EM06 invalidates the epoch, purges, schedules releases and clears pending middle. Its host already disconnects on overflow. Split queue puts ignore failure. |

## Choice

Keep ZMK for timed keys, bindings, layer snapshots, Studio, sensors and HID. Put a small, synchronous physical decision function before ordinary bindings and at detent resolution. It can see held addresses without turning every axis into a key or waiting for a home-row decision.

* Additional ZMK event types would preserve listener conventions but scan subscriptions for every sample and still need shared state and replay boundaries.
* [Input processors](https://zmk.dev/docs/keymaps/input-processors/usage) suit layer-dependent scaling. Zephyr's individual axes don't carry a complete frame, split source and press time together.
* A private scheduler and full replacement for ZMK would own all timeouts but duplicate combo, sticky, hold-tap, storage and release semantics. A single extra FIFO would also put typing behind every ball sample.

## Budget

[Baseline job 163756449892](https://github.com/smcateer/zmk-halcyon-config/actions/runs/52895135956/job/163756449892) reports 330184 B flash and 121126 B RAM. Its .config shows system work priority -1, stack 2048 B, input priority 0 with 16 messages, low priority work 10, split central queue 5, behaviour queue 768. Split requests 6 units (7.5 ms), EM06 9–12 (11.25–15 ms), about 133 and 67–89 connection opportunities/s. Several notifications can arrive together. Actual report rates and negotiated intervals need hardware. USB poll interval 1 ms. usb_hid.c can wait 30 ms on the ready semaphore per write. Even a zero-cost decision can't guarantee sub-ms completion of three writes.

Target p99 below 1 ms before transport for ordinary decisions, no lost edges or samples in normal use. Preserve sample boundaries, acceleration, direction reversals and fractional counts. Measure congestion separately.
