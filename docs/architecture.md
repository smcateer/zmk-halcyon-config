# Architecture

I’m largely not across the implementation details here either. This is my map of where to look when something goes wrong and what I need to test after changing it. I’m particularly reliant on hardware tests for the [Bluetooth host](trackball.md#bluetooth-hid-host).

## Follow a press

Start with [the keymap](../config/halcyon_kyria.keymap). The halves report physical positions to the dongle. The dongle resolves the binding, runs the behaviour and sends HID reports to the computer. There are a few useful places to stop along the way.

| Example | Where to look |
| --- | --- |
| Tap NAV and then NUM | [Mode transitions](../src/kyria_modes.c) decide which excursion survives. The [ZMK behaviour](../src/behavior_kyria_mode.c) applies the result and runs the timer. |
| Hold LT5 and turn the dial | [Press and release](../src/behavior_kyria_encoder_mode.c) and [rotation](../src/behavior_kyria_encoder_action.c) share [gesture state](../src/kyria_encoder_state.h). |
| Press M2 and M3 together | The EM06 input code supplies two positions. The keymap’s combo turns them into Print Screen. |
| Hold M6 and roll the ball | Movement becomes discrete [zoom steps](../src/behavior_kyria_zoom.c). NUM uses the same code. |
| Tap FUNC then LT2 | [Status keys](../src/behavior_kyria_status.c) select a [report](../src/kyria_status.c). The [typing engine](../src/kyria_text.c) handles timing and cancellation. |

## Trackball boundaries

* [em06_host.c](../src/em06_host.c) manages connections, pairing, HID discovery, validation and diagnostics.
* [em06_input.c](../src/em06_input.c) queues validated reports and injects button, pointer and gesture events. An epoch change discards stale reports and releases outstanding buttons.
* [em06_battery.c](../src/em06_battery.c) owns the optional battery service client and checks link readiness through the host.

The [input refactor](https://github.com/smcateer/zmk-halcyon-config/commit/e4b9172c12567c44553d1ebddad95560d1f5fbe4) pulled report handling and battery work out of the host. The [status refactor](https://github.com/smcateer/zmk-halcyon-config/commit/151bc1b3e564e316117bfe39fe7b844b10088097) then made the reports consume snapshots. That matters when I’m debugging a battery problem. Printing a report doesn’t kick off another read and change what I’m trying to observe.

The [scroll patch](../patches/zmk/apply_scroll_resolution.py) changes how ZMK presents wheel resolution to the computer. The [bond storage changes](trackball.md#bluetooth-hid-host) affect what survives a firmware change. Both deserve another look before changing the pinned dependencies in [west.yml](../config/west.yml).

## Tests and drawings

The [test workflow](../.github/workflows/em06-test.yml) contains the commands to run locally. It covers report decoding and gestures, bond compatibility, mirrored digits, mode transitions and keymap bindings, encoders and status output. For example, [the mirror test](../tests/mirror_digits_test.py) checks the digits. I still try a NAV excursion in the middle of entering a column of figures on the actual keyboard.

The [render script](../scripts/render_kyria.py) turns the ZMK keymap into input for keymap-drawer. It includes the encoder push buttons and the trackball alongside both keyboard halves on every layer. The trackball's programmable buttons are drawn from the same keymap bindings as the keyboard. The two onboard controls and the ball itself are shown for context. The SVG is checked in alongside the keymap so the diagram can show what’s on the branch you’re looking at.

[Drawing workflow](../.github/workflows/draw-kyria.yml) · [Rendered keymap](../diagrams/halcyon_kyria.svg)

## What I’d separate next

I’d start by recording the sequence of events for a clean reconnect, a refused map read and a disconnect halfway through discovery. Then I’d try moving the decisions about retries and fallback into functions I could test with those sequences, leaving the Bluetooth calls in the host. I’d still test all three paths with the actual EM06.
