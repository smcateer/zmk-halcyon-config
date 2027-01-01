# Halcyon Kyria + ProtoArc EM06

[Kyria engine migration plan, status and next task](docs/kyria-engine.md)

[Experimental input architecture, timings and hardware checks](docs/unified.md)

My ZMK config (and general HID setup documentation). TLDR:
* [Halcyon Kyria from SplitKB](https://splitkb.com/collections/keyboard-kits/products/halcyon-kyria?variant=50385483497819) - wireless, column staggered, split, dual encoders
* [ProtoArc EM06 trackball](https://www.protoarc.com/products/em06-customizable-finger-trackball-mouse)
* The layout is based around [APTMAK by Apsu](https://github.com/Apsu/aptmak)
* keyboard and mouse connected to a [wireless central dongle](https://splitkb.com/products/halcyon-wireless-usb-c-dongle?_pos=1&_sid=e85badfc1&_ss=r) running ZMK

![Halcyon Kyria keyboard half next to the ProtoArc EM06 trackball](./docs/images/kyria-em06.webp)

## Design philosophy

* Ergonomics is the central consideration - I spend a fair chunk of my life staring at a screen for work and this is all about making that poor lifestyle choice as healthy as possible
* Don't look down - almost all keys adjacent to home keys, use layers over looking and reaching
* Layout optimization - obstinate, self-hating refusal to be subject to the QWERTY accident of history  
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

Halcyon module inputs are `LD0`–`LD4` and `RD0`–`RD4` (`D0` is the encoder push on each half). The other eight are free.

Mouse buttons are zero-counted from top left, clockwise. The side button is `M7`. [Configure the eight-button profile with arctopro-hub](docs/plumbing.md#button-assignments) before using the new dongle image.

The addresses, matrix positions and geometry are defined in [layout.json](config/layout.json). The [keymap](config/halcyon_kyria.keymap) uses these addresses without a prefix.

![Key addresses](./docs/images/key-addresses.svg)

## Feature docs

| Doc | What’s in it |
| --- | --- |
| [Hardware](docs/hardware.md) | The physical setup. The history/development of it. |
| [Layout](docs/layout.md) | The layout of the whole setup. APTMAK, modifiers, modes and excursions, encoders, trackball buttons and gestures, ... |
| [Plumbing](docs/plumbing.md) | Getting three Bluetooth devices to play nicely together, power, sleep and a map of the code |
| [Status](docs/status.md) | Getting the keyboard to report its status by typing out info. |
| [Hardware tests](docs/hardware-tests.md) | Guided routines, automatic replay and measured results |
| [Build](docs/build.md) | Building, flashing, pairing, testing and rolling back |

## Keymap

Edit the [personal C map](config/keymap.c) and [interactions](config/interactions.c). The [programming guide](docs/programming.md) explains how to regenerate the Studio bindings and test a change.

[ZMK keymap](./config/halcyon_kyria.keymap) · [Interactive view of the experiment](https://customkeymap.com/?load=https%3A%2F%2Fraw.githubusercontent.com%2Fsmcateer%2Fzmk-halcyon-config%2Fprogrammable-input%2Fconfig%2Fhalcyon_kyria.keymap&view=single&layer=0)

![Kyria and EM06 keymap: all layers, including M0–M7](./diagrams/halcyon_kyria.svg)
