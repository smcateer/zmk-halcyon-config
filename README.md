# Halcyon Kyria + ProtoArc EM06

My ZMK config and general HID documentation for my setup. It consists of a [central dongle from splitkb](https://splitkb.com/), which connects to two [Kyria](https://splitkb.com/collections/keyboard-kits/products/halcyon-kyria?variant=50385483497819) halves and a ProtoArc EM06 trackball. The layout is based around [APTMAK by Apsu](https://github.com/Apsu/aptmak). The firmware is based on [splitkb’s default config](https://github.com/splitkb/zmk-halcyon-config) and is heavily vibe-coded from that starting-point.

![Halcyon Kyria keyboard half next to the ProtoArc EM06 trackball](./docs/images/kyria-em06.webp)

## Design philosophy

* Ergonomics is the central consideration - I spend a fair chunk of my life staring at a screen for work and this is all about making that poor lifestyle choice as healthy as possible.
* Pragmatism over idealism - at the end of the day, I need to use this thing to get my work done.
* As a VIM boi, I prefer sequences of keys (change mode, hit key) to chords (Twister for fingers).
* Treat the keyboard and trackball as a single input device both participating equally in the I/O logic.
* Designed for the way I work (either with both hands on the keyboard, or with my left on the keyboard and my right on the trackball).
* Keep the intelligence in the firmware so I can take it with me from one computer to another (changing shortcuts on the computers if necessary).
* Keep experimenting, keep breaking things ... butter-up and go again.
* Given the choice, I'll take a vibe-coded feature, over coding every line by hand and settling for less.

## Hardware

A wrist injury [set me on a path](docs/hardware.md#how-i-got-here) through a succession of off-the-shelf ergonomic keyboards to my current [insane setup](docs/hardware.md#other-stuff) (not just the HIDs, BTW).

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

![Key addresses](./docs/images/key-addresses.svg)

## Feature docs

| Doc | What’s in it |
| --- | --- |
| [Hardware](docs/hardware.md) | How I got here, the gear and where I put it all |
| [Layout](docs/layout.md) | How I use the whole thing. APTMAK, modifiers, modes and excursions, encoders, trackball buttons and gestures, &c. |
| [Plumbing](docs/plumbing.md) | Getting three Bluetooth devices to play nicely together, power, sleep and a map of the code |
| [Status](docs/status.md) | Getting the keyboard to tell me what’s going on when they don’t |
| [Build](docs/build.md) | Building, flashing, pairing, testing and rolling back |

## Building and installing

Read the [build and rollback guide](docs/build.md) before flashing. The dongle handles the keymap and the EM06. The halves have their own firmware and sleep settings. **This branch includes the experimental mode model.** Check which branch and commit you’re downloading.

## Keymap

[ZMK keymap](./config/halcyon_kyria.keymap) · [Interactive view of the experiment](https://customkeymap.com/?load=https%3A%2F%2Fraw.githubusercontent.com%2Fsmcateer%2Fzmk-halcyon-config%2Fexperimental-kyria-modes%2Fconfig%2Fhalcyon_kyria.keymap&view=single&layer=0)

![Kyria and EM06 keymap: all layers, including M1–M8](./diagrams/halcyon_kyria.svg)
