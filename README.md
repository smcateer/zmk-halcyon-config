# Halcyon Kyria + ProtoArc EM06

My ZMK config for a wireless [Halcyon Kyria from splitkb](https://splitkb.com/) with two encoders and a central dongle, which now also acts as a Bluetooth HID host for a ProtoArc EM06 trackball. The layout started as a copy of [my Voyager layout](https://configure.zsa.io/voyager/layouts/OwgPr/latest/0), with APTMAK on base. The firmware is based on [splitkb’s Halcyon config](https://github.com/splitkb/zmk-halcyon-config).

![Halcyon Kyria keyboard half next to the ProtoArc EM06 trackball](./docs/images/kyria-em06.webp)

## Design philosophy

* Minimise finger travel, particularly sideways stretches to the inner columns.
* Prefer sequences to chords. I’d much rather tap a key twice than hold three down at once.
* Treat the keyboard and trackball as a single input device.
* Let me do as much as possible with my left hand while my right stays on the ball.
* Replace standard layer model with a mode based one inspired by VIM.
* Keep the intelligence in the firmware so I can take it with me from one computer to another.
* Change OS shortcuts for a smooth transition between platforms (that usually means changing the Ubuntu shortcut to match Windows).
* Keep experimenting. Occasionally this means putting things back exactly where they were.

## Hardware

A wrist injury led me through a succession of off-the-shelf ergonomic keyboards to [this insanity](docs/evolution.md).

| Part | What I use |
| --- | --- |
| Keyboard | Two coin-cell halves, two rotary encoders and a USB dongle |
| Plates | Custom black anodised aluminium tops and powder-coated steel bottoms |
| Switches and caps | Choc Pro Reds, blank LDSAs and raised convex upper thumbs |
| Trackball | ProtoArc EM06 paired to the dongle |

I’m also experimenting with [custom switch stems](docs/hardware.md#switch-stems). I’ll link the designs when they have a repo.

## Key addresses

I name keys by half, row and position. The first letter is the half (`L` or `R`). The second is the row (`T` for top, `M` for middle, `B` for bottom, `U` for upper thumb and `L` for lower thumb). Count inwards from the outside edge of each half, starting at `0`.

So `RT0` is the outermost key on the right top row and `RT5` is the innermost. `LL3` is the fourth key in from the outside on the left lower thumb row. These are physical positions and don’t change with the layer.

I number the trackball buttons `M1`–`M7` clockwise from the top-left button, with `M8` the side button.

## Feature guides

| Guide | What’s in it |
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
