# Halcyon Kyria + ProtoArc EM06

My ZMK config (and general HID setup documentation). TLDR:
* [Kyria wireless split ergo colstaggered](https://splitkb.com/collections/keyboard-kits/products/halcyon-kyria?variant=50385483497819)
* [ProtoArc EM06 trackball](https://www.protoarc.com/products/em06-customizable-finger-trackball-mouse). The layout is based around [APTMAK by Apsu](https://github.com/Apsu/aptmak)
* keyboard and mouse connected to a [wireless central dongle](https://splitkb.com/products/halcyon-wireless-usb-c-dongle?_pos=1&_sid=e85badfc1&_ss=r) running ZMK

![Halcyon Kyria keyboard half next to the ProtoArc EM06 trackball](./docs/images/kyria-em06.webp)

## Design philosophy

* Ergonomics is the central consideration - I spend a fair chunk of my life staring at a screen for work and this is all about making that poor lifestyle choice as healthy as possible
* Don't look down - almost all keys adjacent to home keys, use layers (or modes) over reaching
* Layout optimization - obstinate refusal to be subject to the QUERTY accident of history  
* Keep experimenting, keep breaking things ... butter-up and go again
* Given the choice, I'll take a vibe-coded feature, over coding puritanism and settling for less

## Key addresses

Putting this here because I do use this a lot throughout.

Halves:
* `L` = left
* `R` = right

Rows:
* `T` = top
* `M` = middle
* `B` = bottom
* `U` = upper thumb keys
* `L` = lower thumb keys

Columns are zero-counted from the outside in.

Mouse buttons are one-counted from top-right, clockwise. The side button is `M8`. (TODO: change this to zero-counting.)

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
