# ProtoArc EM06

I spend a fair bit of time with my left hand on the keyboard and my right on the trackball. Cut, copy, paste, undo and redo are all on the left side of NAV. I can select something with the trackball and do something with it without shifting either hand.

The dongle connects to both keyboard halves and the unmodified EM06 over BLE. Six observable mouse buttons are injected as local ZMK position events. Relative X/Y, wheel and pan enter the ZMK pointing pipeline. The dongle presents keyboard and mouse HID reports to the computer. No OS-side remapper is needed.

## Button assignments

I use eight vacant Halcyon module positions for M1–M8. Count clockwise from the top left for M1–M7. M8 is the side button. This mapping requires those module positions to be free.

Configure these required button assignments in **ProtoArc Hub** before pairing the trackball with the dongle. The ZMK decoder depends on these HID signals.

| Physical | EM06 Hub assignment | Position | Current Base action |
|---|---|---|---|
| M1 top left outer | DPI cycle | 51 | Onboard DPI |
| M2 top left inner | Forward | 52 | `&em06_copy` (Ctrl+C) |
| M3 top right inner | Backward | 53 | `&em06_paste` (Ctrl+V) |
| M4 top right outer | Drag scroll | 54 | Onboard drag-scroll mode |
| M5 bottom right | Right click | 55 | Right click |
| M6 bottom centre | Wheel click | 56 | Middle tap / host-side zoom gesture |
| M7 bottom left | Left click | 57 | Left click |
| M8 side | Ctrl | 58 | Toggle mirrored numbers |

The Hub assignments are the input signals expected by the decoder, not the actions ultimately sent to the computer. DPI and the drag-scroll mode switch are not observable as independent button events. All six observable bindings are transparent on the other layers. See the [keymap](../config/halcyon_kyria.keymap) and [combined layer diagram](../diagrams/halcyon_kyria.svg).

[Pairing and rollback](build.md) · [Diagnostics](status.md)

## Mirrored numbers

M8 switches the [mode](modes.md) between Base and MNUM (layer 1). Its left-hand digits mirror NUM. Both thumb rows and outside columns pass through to Base. A one-shot or held excursion returns to MNUM when it ends. For example, tap NAV and then Down to move to the next row and carry on entering numbers. M8 or LU1 returns to Base. Locking another mode replaces MNUM. The dials have no default action in MNUM, but a held NAV dial gesture can finish there.

## Clipboard and screenshot

M2 copies and M3 pastes, each with a 30 ms key tap. Press them together within 100 ms for Print Screen. This is a regular ZMK combo because the dongle treats the two buttons as key positions.

## Zoom

Tap M6 for middle click. Hold it and roll the ball vertically to zoom. NUM LT3 zooms out and LT4 zooms in. All three use [Ctrl plus a wheel step](../src/behavior_kyria_zoom.c).

M6 pressed for less than 280 ms with less than 12 counts of accumulated movement emits a middle click on release. Holding M6 suppresses pointer and ordinary scroll motion. Signed vertical displacement produces Ctrl+wheel detents every 96 counts, capped at four steps per report. There is no persistent Ctrl state from zoom. Keyboard reports share modifier state, so a simultaneous key event can still overlap a transient zoom chord. One detent uses the negotiated vertical resolution multiplier.

The [first version](https://github.com/smcateer/zmk-halcyon-config/commit/fa62b03878a77aff03640aa0b2053ef69f1ff8ee) held Ctrl for the gesture. Switching off the mouse and typing T could open a new tab while the dongle waited to notice the disconnect. I tried [discrete plus and minus shortcuts](https://github.com/smcateer/zmk-halcyon-config/commit/e855b2e8ac227a9b51f499d61a98072f8a6a9084), then [went back to wheel events](https://github.com/smcateer/zmk-halcyon-config/commit/e4b9172c12567c44553d1ebddad95560d1f5fbe4), this time releasing Ctrl after each step.

## Scrolling

M4 puts the EM06 itself into drag-scroll. The dongle sees wheel and pan events.

Both wheel axes retain half the original scroll sensitivity. The dongle enables `CONFIG_ZMK_POINTING_SMOOTH_SCROLLING` and exposes the standard HID Resolution Multiplier feature. Feature values 0–15 represent multipliers 1–16. Raw EM06 wheel/pan counts are converted in the pointing listener into half-detents at the selected host's negotiated resolution. At multiplier 16, each incoming count becomes eight HID counts. At multiplier 1, signed remainder accumulation produces a conventional tick every two counts. Separate accumulators handle direction reversals and reset on multiplier, endpoint or EM06 report-epoch changes. Encoder scrolling retains whole-detent speed. Zoom is independent of this conversion.

The guarded [ZMK scroll patch](../patches/zmk/apply_scroll_resolution.py) corrects the pinned listener's scaling, starts feature values at zero until negotiated, sets the USB feature report ID and resets USB feature state on reset/disconnect. The outbound descriptor changes. The inbound EM06 descriptor does not. Hosts may cache descriptors. Unplug/replug USB, or re-pair the computer-side BLE profile if necessary. Actual visual smoothness depends on OS and application support.

## Bluetooth HID host

This is the most vibe-coded bit of the project. I’m not across the details of the Bluetooth stack. I’m relying heavily on testing with my particular trackball, dongle and computers. If you’re trying this with a different device, the following details matter.

Only the captured EM06 report profile is supported. Report-protocol payload lengths distinguish mouse (7 bytes), keyboard (8 bytes) and consumer (2 bytes), without report ID prefixes. Boot reports and consumer controls are ignored. The keyboard report supplies the side-button Ctrl signal. This is not a generic HID decoder.

The pinned [ZMK fork](https://github.com/smcateer/zmk/tree/7a494107eb2da56e42c7514d4d7acb039b980715) permits a legacy encrypted pairing path for this EM06. L2 encryption with a 16-byte key is required. Legacy Just Works is less resistant to passive interception during pairing than LE Secure Connections. Pair only in a trusted environment. The ordinary callback rejects fresh pairing without the Secure Connections AuthReq bit on other links. This is not proof that all other connections actually negotiate Secure Connections.

A guarded Zephyr bond-storage patch preserves the original SC records in `bt/keys` and isolates legacy records in `bt/lkeys`. This is specific to the pinned build configuration. It does not recover previously deleted bonds. Settings reset erases both.

HID initialization waits for encryption and bonding, requests MTU 247, validates PnP ID, HID information, report references and lengths, confirms three CCC subscriptions and attempts to read the live report map. If that map matches the embedded 166-byte map, use it. The captured-profile fallback is allowed only after four ATT 0x05 failures with zero bytes, the exact PnP/HID information match and successful preflight, subscriptions and bonded encryption. Partial or different descriptors are rejected. PnP/report checks are compatibility checks, not cryptographic authentication.

### How we got a working connection

The [first attempt](https://github.com/smcateer/zmk-halcyon-config/commit/2718300527f6309e11394355c7f21212d5fca7e8) connected but failed security negotiation. [Allowing legacy pairing](https://github.com/smcateer/zmk-halcyon-config/commit/3d30236c525323f66dbe79853671c766b099a887) got further, but changing the Zephyr key record size also put the existing keyboard bonds at risk. An early build actually deleted bonds. The [storage fix](https://github.com/smcateer/zmk-halcyon-config/commit/e923780be74cdfb175ceff3aa6aef97e0babe8f9) keeps the original record format for the halves. I tested rolling back and restoring the firmware with the half bonds intact.

The EM06 then refused the report map read even after bonding. I tried delaying discovery and [following the order of operations in a Linux capture](https://github.com/smcateer/zmk-halcyon-config/commit/43bab53e9196d0f1dd716fb76c8e9c1e40870204). At one point I had 305 mouse reports, three confirmed subscriptions and precisely zero bytes of report map. That’s why there’s a [captured map fallback](https://github.com/smcateer/zmk-halcyon-config/commit/d07be900191b558be78180e87955432ce6b0c0e1). I’ve since seen a complete live map too. Both [status outputs](status.md#reading-the-diagnostics) are worth recognising.

For the raw identifiers, capture details and the individual experiments, see the [original engineering notes](https://github.com/smcateer/zmk-halcyon-config/blob/9355fd3040c4e0f4bd815388ce0bbff54c376c07/docs/em06.md#development-history).

## What I’d test next

* Time reconnects with the halves waking in different orders. A bonded trackball waits for both halves. Buttons can remain down until link loss is detected.
* Test typing while zooming, including unplugging or powering off mid-gesture.
* Compare [high-resolution scrolling](https://github.com/smcateer/zmk-halcyon-config/commit/bf5057c4a7eeb87577cbb61d210c8bf58b754828) in different applications. Negotiating 16/16 says what the host requested. It doesn’t say how smooth a particular application will feel.
* Try a NAV-held flick gesture and count unintended activations before giving it a permanent job.

[Implementation and tests](architecture.md) · [Battery refresh](status.md#battery-readings)
