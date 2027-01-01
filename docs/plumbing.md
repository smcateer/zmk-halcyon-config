# Plumbing

Here I will describe how the underlying plumbing of the setup works - I am not across all the details of this part of the config because I used a lot of vibe coding to get the features I want.

## The big picture

![Kyria halves and EM06 feed separate queues on the dongle, then share an input resolver and USB output.](images/plumbing.svg)

The dongle is the bit doing most of the thinking. The computer gets keyboard and mouse input over USB. As far as it's concerned there's nothing particularly interesting going on.

[ZMK](../config/west.yml) supplies the keyboard firmware, sitting on top of Zephyr (which amongst other things deals with the Bluetooth stack). There's a fair bit of [custom code](../src) running on the dongle to get the behaviour described in the [layout](layout.md).

I'm largely not across the details of how all this hangs together. I've got a rather better idea of what I want it to do and I've spent quite a bit of time testing whether it does it.

The two queues share a worker thread. Each takes one item at a time, so a keypress can get through while there’s still a backlog of ball movement. Each queue preserves its own arrival order. A slow USB write can still hold up both.

The [resolver](../src/kyria_input.h) knows which positions are physically down, even while ZMK is deciding whether a home row key is a tap or a hold. That’s how a key on one device can affect movement on another. The [personal map](../config/keymap.c) assigns `M5` a temporary override for the ball, wheel and pan. [Programming the map](programming.md) covers how to change these assignments.

See [input ordering and recovery](unified.md#ordering-and-failure) and [how to test the setup](hardware-tests.md).

## Follow a keypress

* I press <kbd>V</kbd>. The left half tells the dongle I've pressed `LT1`. Assuming I'm on Base, the dongle looks this up in the keymap and sends the computer a <kbd>V</kbd>. On FUNC the very same press starts typing the [performance report](status.md#how-is-input-performing).
* I press <kbd>B</kbd>. Now it has to hang on a bit. If I turn the left encoder, the first click gets <kbd>Alt</kbd> down before sending <kbd>Tab</kbd>. Letting go of <kbd>B</kbd> releases <kbd>Alt</kbd>. A quick tap without turning gets me a <kbd>B</kbd>.
* I press `M1` and `M2` together. As far as the keymap is concerned I've hit positions 61 and 62 within the combo timeout. The result is <kbd>Print Screen</kbd>. The interesting bit is how it came to be aware of positions 61 and 62 in the first place.

## Button assignments

I've added eight dedicated positions for `M0`–`M7` after the 60 Halcyon positions. Count clockwise from the top left for `M0`–`M6`. `M7` is the side button. The eight unused Halcyon module inputs (`LD1`–`LD4` and `RD1`–`RD4`) are now free.

I use [arctopro-hub](https://github.com/smcateer/arctopro-hub) to set up the EM06. ProtoArc Hub offers five mouse buttons. The trackball can actually send eight, including three bits the Bluetooth descriptor calls padding. The dongle reads the full byte from the seven-byte mouse report. The trackball keeps its existing firmware, sensor DPI and Bluetooth bonds.

| ID | HID button | Mask | Position | Dongle action |
|---|---|---|---|---|
| M0 | B6 | `0x20` | 60 | Precision |
| M1 | B5 | `0x10` | 61 | Copy |
| M2 | B4 | `0x08` | 62 | Paste |
| M3 | B7 | `0x40` | 63 | Drag scroll |
| M4 | B2 | `0x02` | 64 | Right click |
| M5 | B3 | `0x04` | 65 | Middle click or zoom |
| M6 | B1 | `0x01` | 66 | Left click |
| M7 | B8 | `0x80` | 67 | Toggle mirrored numbers |

### Set up the EM06 on Linux

Close ProtoArc Hub. Keep a spare pointer handy and use the USB configuration connection that works with Hub (wired or receiver, where supported). From the parent directory of this checkout, clone the companion repository once. If you already have it, just change into its directory.

```sh
git clone https://github.com/smcateer/arctopro-hub.git
cd arctopro-hub
sudo python3 em06-config.py inspect
sudo python3 em06-config.py setup
```

Select the intended profile. I tested Hub profile **3** (device ID **2**). Check the proposed assignments against the table before confirming. The tool saves the previous assignments in its own `logs/` directory and verifies each write by readback. Keep the backup path for rollback. If you've been testing alternative assignments, run plain `setup` again without `--standard-buttons` or `--swap-m3-m7`.

Switch the EM06 to a Bluetooth channel paired directly with the Linux computer. Leave the dongle pairing on its own channel. Run the following from `arctopro-hub` and follow the prompts.

```sh
sudo python3 em06-config.py verify
sudo python3 em06-config.py verify-chords
```

Expect all eight individual presses and releases. The optional chord check found 26 of the 28 pairs working in the initial test. Avoid holding M0 with M3 or M5 with M7. Both pairs also failed in both orders with standard button assignments over USB and Bluetooth. The dongle cannot recover a withheld press.

Return the EM06 to the dongle's Bluetooth channel and flash this branch's `kyria-dongle.uf2`. If already bonded, leave the pairing alone. Test M0 and M3 as described in [the layout](layout.md#trackball-integration). For rollback, reconnect the USB configuration interface, run `sudo python3 em06-config.py restore PATH_TO_BACKUP` with the saved backup from the desired profile and restore the matching dongle image.

[Pairing instructions](build.md#pairing-the-trackball) · [What the buttons do](layout.md#trackball-integration)

### Experiments with button assignments

I'd hoped to get eight independent button signals out of the EM06 and deal with their behaviour in ZMK. I set up temporary profiles in ProtoArc Hub and connected the trackball directly to a Linux computer, first using its USB receiver and then over BLE. I used `evtest --grab` on all the EM06 input devices, logging the timestamped key and relative motion events with `tee`. I tried pressing and releasing individual buttons, overlapping presses in both orders, rolling the ball and scrolling with buttons held. This was testing what the trackball sends, without any ZMK processing in the way.

* The five native mouse button assignments work in combination. The descriptor advertises five button bits.
* Mapping additional buttons to keyboard keys didn't get me independent presses. I tried modifiers, letters and function keys. A second keyboard assignment could be suppressed while the first was held. Sometimes the second press arrived as the first was released; a complete press and release could disappear altogether. Different macro configurations in ProtoArc Hub didn't get around this.
* A single keyboard assignment works in combination with the native mouse buttons, with one rather odd exception. With the earlier Ctrl assignment, `M5` and `M7` interfere with one another. In one BLE test the middle-button release arrived almost simultaneously with the <kbd>Ctrl</kbd> press, despite the physical middle button still being held. Holding the two together also blocked ball movement. Changing the side button to <kbd>F9</kbd> made no difference.
* Other combinations worked, including holding <kbd>Ctrl</kbd>, Left and Forward while rolling the ball, and holding all three of Left, Right and Middle while rolling the ball.

The [middle and side-button interaction](https://github.com/smcateer/zmk-halcyon-config/issues/42) persisted after switching to eight mouse bits. This profile removes the need to encode any button as a keyboard modifier.

## Input positions

The [layout definition](../config/layout.json) is the authoritative description of the 68 positions, their addresses, matrix coordinates and geometry. The first 60 are the original Halcyon transform at the pinned SplitKB revision. The eight EM06 positions use a synthetic sixth matrix row; no hardware scanner scans that row. The [EM06 adapter](../src/em06_adapter.h) maps HID signals to those positions before [resolution](unified.md).

The [generator](../scripts/generate_layout.py) produces the address constants, the shared devicetree overlay, the geometry for Keymap Editor, the address SVG and the comment diagram in the keymap. After editing the physical layout run `python3 scripts/generate_layout.py`, `python3 scripts/generate_keymap.py` and `python3 scripts/render_kyria.py` in order. The ZMK keymap is generated from the C bindings.

The full combined layout is chosen on all three builds. The original 50-key alternative remains available in Studio, with an explicit map that preserves hidden EM06 positions rather than remapping them to keyboard positions. The module inputs are not scanned in that alternative layout; use **Kyria + EM06** for the full setup.

## The Bluetooth rabbit hole

This is the most vibe-coded bit of the project. I’m not across the details of the Bluetooth stack. I’m relying heavily on testing with my particular trackball, dongle and computers. If you’re trying this with a different device, the following details matter.

The [first go](https://github.com/smcateer/zmk-halcyon-config/commit/2718300527f6309e11394355c7f21212d5fca7e8) at this was encouraging. We could connect to the EM06. We couldn't get past the security negotiation, but we could connect to it.

### Getting paired without forgetting the keyboard

The pinned [ZMK fork](https://github.com/smcateer/zmk/tree/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d) permits a legacy encrypted pairing path for this EM06. L2 encryption with a 16-byte key is required. Legacy Just Works is less resistant to passive interception during pairing than LE Secure Connections. Pair only in a trusted environment. The ordinary callback rejects fresh pairing without the Secure Connections AuthReq bit on other links. This is not proof that all other connections actually negotiate Secure Connections.

[Allowing legacy pairing](https://github.com/smcateer/zmk-halcyon-config/commit/3d30236c525323f66dbe79853671c766b099a887) had a fairly spectacular side effect. Changing what Zephyr had to store for a Bluetooth key changed the size of the record. The existing keyboard bonds were now the wrong size and an early build deleted them. So in the process of trying to connect my mouse I'd managed to disconnect my keyboard.

The [Zephyr patch](https://github.com/smcateer/zmk-halcyon-config/commit/e923780be74cdfb175ceff3aa6aef97e0babe8f9) preserves the original SC records in `bt/keys` and isolates legacy records in `bt/lkeys`. This is specific to the pinned build configuration. It does not recover previously deleted bonds. Settings reset erases both.

I tested going back to the old firmware and forward again with the existing half bonds intact. See [rollback](build.md#rollback).

### What sort of mouse are you?

The next problem was getting the HID report map (the description of what all the bits in the incoming reports mean). The EM06 was quite happy to tell Linux. When we asked we got ATT 0x05, insufficient authentication.

I tried delaying discovery and [following the order of operations in a Linux capture](https://github.com/smcateer/zmk-halcyon-config/commit/43bab53e9196d0f1dd716fb76c8e9c1e40870204). At one point I had 305 mouse reports, three confirmed subscriptions and precisely zero bytes of report map. That’s why there’s a [captured map fallback](https://github.com/smcateer/zmk-halcyon-config/commit/d07be900191b558be78180e87955432ce6b0c0e1). I’ve since seen a complete live map too. Both [status outputs](status.md#reading-the-diagnostics) are worth recognising.

<details>
<summary>Exactly what has to match before the dongle accepts input?</summary>

Only the captured EM06 report profile is supported. Report-protocol payload lengths distinguish mouse (7 bytes), keyboard (8 bytes) and consumer (2 bytes), without report ID prefixes. Boot reports and consumer controls are ignored. Keyboard reports no longer generate button edges. This is not a generic HID decoder.

HID initialization waits for encryption and bonding, requests MTU 247, validates PnP ID, HID information, report references and lengths, confirms three CCC subscriptions and attempts to read the live report map. The live map has to match the embedded 166 bytes exactly. The captured-profile fallback is allowed only after four ATT 0x05 failures with zero bytes, the exact PnP/HID information match and successful preflight, subscriptions and bonded encryption. Partial or different descriptors are rejected. PnP/report checks are compatibility checks, not cryptographic authentication.

For the raw identifiers, capture details and the individual experiments, see the [original engineering notes](https://github.com/smcateer/zmk-halcyon-config/blob/9355fd3040c4e0f4bd815388ce0bbff54c376c07/docs/em06.md#development-history).

</details>

## Half a click

I wanted drag-scroll at half speed. Easy enough, divide by two. Except that if you're getting a succession of ones and doing integer arithmetic you've just turned scrolling off.

If the computer only understands whole clicks I hang on to the remainder. If the computer is happy to accept sixteenths of a click I can send eight of them straight away. Whether the application does anything particularly useful with the additional information is another matter.

<details>
<summary>Resolution multipliers and the ZMK patch</summary>

Both wheel axes retain half the original scroll sensitivity. The dongle enables `CONFIG_ZMK_POINTING_SMOOTH_SCROLLING` and exposes the standard HID Resolution Multiplier feature. Feature values 0–15 represent multipliers 1–16. Raw EM06 wheel/pan counts are converted in the pointing listener into half-detents at the selected host's negotiated resolution. M3 contributes one quarter-detent per 24 ball counts. At multiplier 16, a wheel count becomes eight HID counts and an M3 step becomes four. At multiplier 1, signed accumulation produces a conventional tick every two wheel counts or four M3 steps. Separate accumulators handle direction reversals and reset on multiplier, endpoint or EM06 report-epoch changes. Encoder scrolling retains whole-detent speed. Zoom is independent of this conversion.

The guarded [ZMK scroll patch](../patches/zmk/apply_scroll_resolution.py) corrects the pinned listener's scaling, starts feature values at zero until negotiated, sets the USB feature report ID and resets USB feature state on reset/disconnect. Separate hooks in the pinned fork instrument USB waits and completions for the [timing report](unified.md#measuring-the-dongle). The outbound descriptor changes. The inbound EM06 descriptor does not. Hosts may cache descriptors. Unplug/replug USB, or re-pair the computer-side BLE profile if necessary. Actual visual smoothness depends on OS and application support.

</details>

Zoom has to produce a whole wheel step at whatever resolution we've negotiated. While `M5` is down I accumulate vertical displacement, allowing for changes of direction. Every 96 counts I send a wheel step, up to four per report. The first step takes a reference to <kbd>Ctrl</kbd>. Releasing M5, disconnecting, pressing or releasing another key or button, or turning an encoder gives it back. The next step takes it again. [NUM](../src/behavior_kyria_zoom.c) still sends a separate chord per step. This preserves a physically held <kbd>Ctrl</kbd>.

## Power and sleep

One of the attractions of a dongle is that the device maintaining all these connections and talking to the computer is the one plugged into a USB port. Neither of the two coin cells has to power the central. The EM06 has its own battery.

| Setting in the [Kyria configuration](../config/halcyon_kyria.conf) | Value |
| --- | --- |
| `CONFIG_ZMK_IDLE_TIMEOUT` | 30 seconds |
| `CONFIG_ZMK_IDLE_SLEEP_TIMEOUT` | 2 hours |

I [extended the sleep timeout](https://github.com/smcateer/zmk-halcyon-config/commit/0fd8102f7888334ad9ad33d92490eab31e84f828) because I was losing several seconds waiting for the keyboard to wake. Idle and deep sleep are different. The two hours is the configured timeout for builds with sleep enabled. A timeout in a config file doesn’t tell me what a particular half is actually running.

I spent some time wondering why changing it made so little difference. I’d been flashing the dongle. [Flash the halves](build.md) to change their sleep behaviour. If a half is asleep I press a physical key on it. Turning an encoder hasn’t reliably woken mine. The halves appear to wake independently, but I haven't [verified this under controlled conditions](https://github.com/smcateer/zmk-halcyon-config/issues/37).

The dongle waits for both halves to be connected before trying to reconnect to a bonded EM06. Otherwise the trackball and the keyboard halves can be competing for a connection. If the mouse suddenly loses power it can take a little while for the dongle to notice. When it does, it releases outstanding buttons and discards reports from the old connection.

## Battery monitoring

ZMK already keeps track of the battery levels reported by the two halves. The battery key `LT4` is on the left, so the firmware uses the source of that keypress to identify which of the two readings belongs to the left half. A zero from this interface means there's no reading available. I wouldn't extrapolate from a couple of percentages to a date for changing the coin cells. The discharge curve isn't that obliging.

The EM06 is a different proposition. For a while I was getting the occasional 0% from a trackball which, a few moments later, was quite confident it was 90% charged.

The Battery Service (0x180f) and Battery Level characteristic (0x2a19) are optional. The host attempts discovery and a handle read, then Read By UUID if necessary. It subscribes when the characteristic is discovered and supports notifications. The test device returned 30% via UUID read without a discovered handle. The dongle rereads the battery 15 minutes after a confirmed sample, using the handle when available and falling back to a UUID read. A fresh notification also updates the cache. Disconnecting cancels scheduled reads and clears the cache.

After a zero or failed read, the dongle retries after 5 seconds and again 30 seconds later. During confirmation `LT4` keeps the previous value, or shows `--%` if none exists. Three zero samples confirm an empty battery. Repeated notifications alone cannot confirm zero. If the attempts end without a confirmed sample, the reading becomes unavailable until the next refresh. `LT2` shows the source and age in seconds of the last confirmed sample, or `none` and `--` when unavailable. Battery errors do not prevent HID readiness or delete bonds.

[How to read the battery diagnostics](status.md#flat-or-missing-battery-readings)

## Finding my way around the code

| Example | Where to look |
| --- | --- |
| Tap <kbd>NAV</kbd> and then <kbd>NUM</kbd> | [Mode transitions](../src/kyria_modes.c) decide which excursion survives. The [ZMK behaviour](../src/behavior_kyria_mode.c) applies the result and runs the timer. |
| Hold `LT5` and turn the dial | [Press and release](../src/behavior_kyria_encoder_mode.c) and [rotation](../src/behavior_kyria_encoder_action.c) use [held maps](../config/interactions.c) through the [resolver](../src/kyria_input.c). |
| Press `M1` and `M2` together | The EM06 input code supplies two positions. The keymap’s combo turns them into <kbd>Print Screen</kbd>. |
| Hold `M5` and roll the ball | Movement becomes discrete [zoom steps](../src/behavior_kyria_zoom.c). NUM uses the same code. |
| Tap <kbd>FUNC</kbd> then `LT2` | [Status keys](../src/behavior_kyria_status.c) select a [report](../src/kyria_status.c). The [typing engine](../src/kyria_text.c) handles timing and cancellation. |

The [transition logic](../src/kyria_modes.c) is independent of ZMK. The [behaviour](../src/behavior_kyria_mode.c) handles the timer and layer activation. The tests cover all 96 combinations of a mode and two successive excursions, plus the [actual keymap bindings](../tests/mode_keymap_test.py).

The EM06 code is split up roughly as follows.

* [em06_host.c](../src/em06_host.c) manages connections, pairing, HID discovery, validation and diagnostics.
* [em06_input.c](../src/em06_input.c) queues validated reports and passes them to the adapter. An epoch change discards stale reports and releases outstanding buttons.
* [em06_battery.c](../src/em06_battery.c) owns the optional battery service client and checks link readiness through the host.

The [input refactor](https://github.com/smcateer/zmk-halcyon-config/commit/e4b9172c12567c44553d1ebddad95560d1f5fbe4) pulled report handling and battery work out of the host. The [status refactor](https://github.com/smcateer/zmk-halcyon-config/commit/151bc1b3e564e316117bfe39fe7b844b10088097) then made the reports consume snapshots. That matters when I’m debugging a battery problem. Printing a report doesn’t kick off another read and change what I’m trying to observe.

The [scroll patch](../patches/zmk/apply_scroll_resolution.py) changes how ZMK presents wheel resolution to the computer. The [bond storage changes](#the-bluetooth-rabbit-hole) affect what survives a firmware change. Both deserve another look before changing the pinned dependencies in [west.yml](../config/west.yml).

## Tests and drawings

The [test workflow](../.github/workflows/em06-test.yml) contains the commands to run locally. It covers report decoding and gestures, bond compatibility, mirrored digits, mode transitions and keymap bindings, encoders and status output. For example, [the mirror test](../tests/mirror_digits_test.py) checks the digits. I still try a NAV excursion in the middle of entering a column of figures on the actual keyboard.

The [render script](../scripts/render_kyria.py) turns the ZMK keymap into input for keymap-drawer. It includes the encoder push buttons and the trackball alongside both keyboard halves on every layer. The trackball's programmable buttons are drawn from the same keymap bindings as the keyboard. The renderer labels the two compiled ball overrides and shows the ball for context. The SVG is checked in alongside the keymap so the diagram can show what’s on the branch you’re looking at.

[Drawing workflow](../.github/workflows/draw-kyria.yml) · [Rendered keymap](../diagrams/halcyon_kyria.svg)

## What I'd tackle next

I’d start by recording the sequence of events for a clean reconnect, a refused map read and a disconnect halfway through discovery. Then I’d try moving the decisions about retries and fallback into functions I could test with those sequences, leaving the Bluetooth calls in the host. I’d still test all three paths with the actual EM06.

I'd also like to time reconnects with the halves waking in different orders. It's one of those things that's quite hard to investigate by continually reflashing the dongle and then sitting there watching it.
