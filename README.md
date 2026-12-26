# Halcyon Kyria + ProtoArc EM06

My ZMK config and general HID documentation for my setup. It consists of a [Halcyon central dongle from splitkb](https://splitkb.com/), which connects to two Kyria halves and a ProtoArc EM06 trackball. The layout is based around [APTMAK by Apsu](https://github.com/Apsu/aptmak). The firmware is based on [splitkb’s Halcyon config](https://github.com/splitkb/zmk-halcyon-config) and is heavily vibe-coded from that starting-point.

![Halcyon Kyria keyboard half next to the ProtoArc EM06 trackball](./docs/images/kyria-em06.webp)

## Design philosophy

* Ergonomics is the central consideration - I spend a fair bit of time staring at a screen for work and this is all about making that lifestyle as healthy as possible.
* Pragmatism over idealism - at the end of the day, I need to use this thing to get my work done.
* As a VIM boi, I prefer sequences of keys to chords. I’d much rather tap a key twice than hold three down at once.
* Treat the keyboard and trackball as a single input device each controlling I/O logic.
* Designed for the way I work (often with both hands on the keyboard, sometimes with left on the keyboard and the right on the trackball).
* Keep the intelligence in the firmware so I can take it with me from one computer to another (changing shortcuts on the computers if necessary).
* Keep experimenting, keep breaking things ... butter-up and go again.
* Given the choice, I'll take a vibe-coded feature, over coding every line by hand and settling for less.

## Hardware

A wrist injury [set me on a path](docs/evolution.md) through a succession of off-the-shelf ergonomic keyboards to the current insanity (not just the HIDs, BTW).

| Part | What I use |
| --- | --- |
| Dongle | [Split KB Halcyon Dongle](https://splitkb.com/products/halcyon-wireless-usb-c-dongle) |
| Keyboard | [Split KB Halcyon Kyria](https://splitkb.com/collections/keyboard-kits/products/halcyon-kyria?variant=50385483497819) |
| Trackball | [ProtoArc EM06](https://www.protoarc.com/products/em06-customizable-finger-trackball-mouse) |

I’m also experimenting with [custom switch stems](docs/hardware.md#switch-stems). I’ll link the designs when they have a repo.

## Key addresses

I name keys by half, row and position. The first letter is the half (`L` or `R`). The second is the row (`T` for top, `M` for middle, `B` for bottom, `U` for upper thumb and `L` for lower thumb). Count inwards from the outside edge of each half, starting at `0`.

So `RT0` is the outermost key on the right top row and `RT5` is the innermost. `LL3` is the fourth key in from the outside on the left lower thumb row. These are physical positions and don’t change with the layer.

I number the trackball buttons `M1`–`M7` clockwise from the top-left button, with `M8` the side button.

## Feature docs

| Doc | What’s in it |
| --- | --- |
| [Hardware](docs/hardware.md) and [evolution](docs/evolution.md) | The build and how I got here |
| [Layout](docs/layout.md) | APTMAK, thumb keys, home-row modifiers, one-shot Shift, Caps Word, punctuation, shortcuts and the bell |
| [Modes and excursions](docs/modes.md) | Base, one-shots, holds, locking a mode and getting back out |
| [Encoders](docs/encoders.md) | Workspaces, apps, tabs, scrolling and navigation |
| [Trackball](docs/trackball.md) | ProtoArc Hub assignments, clipboard, screenshot, mirrored numbers, drag-scroll, high-resolution scrolling and zoom |
| [Bluetooth HID host](docs/trackball.md#bluetooth-hid-host) | Pairing, report validation, compatibility and reconnects |
| [Status](docs/status.md) | Live firmware, battery and Bluetooth diagnostics for testing and troubleshooting |
| [Power](docs/power.md) | Idle, sleep, wake and battery readings |
| [Architecture](docs/architecture.md) | How the pieces fit together, local patches, tests and drawing the keymap |

## Building and installing

Read the [build and rollback guide](docs/build.md) before flashing. The dongle handles the keymap and the EM06. The halves have their own firmware and sleep settings. **This branch includes the experimental mode model.** Check which branch and commit you’re downloading.

## Keymap

[ZMK keymap](./config/halcyon_kyria.keymap) · [Interactive view of the experiment](https://customkeymap.com/?load=https%3A%2F%2Fraw.githubusercontent.com%2Fsmcateer%2Fzmk-halcyon-config%2Fexperimental-kyria-modes%2Fconfig%2Fhalcyon_kyria.keymap&view=single&layer=0)

![Kyria and EM06 keymap: all layers, including M1–M8](./diagrams/halcyon_kyria.svg)
