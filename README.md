# Halcyon Kyria + Protoarc EM06

My ZMK config for a wireless [Halcyon Kyria from splitkb](https://splitkb.com/) with two encoders and a central dongle, which now also acts as a Bluetooth HID host for a ProtoArc EM06 trackball. The layout started as a copy of [my Voyager layout](https://configure.zsa.io/voyager/layouts/OwgPr/latest/0), with APTMAK on base. The firmware is based on [splitkb’s Halcyon config](https://github.com/splitkb/zmk-halcyon-config).

The Kyria build has custom powder-coated steel bottom plates and anodized aluminium top plates (both from JLC). The switches are Pro Reds. The caps are LDSAs (with raisers on the upper thumb keys).

![Halcyon Kyria keyboard half next to the ProtoArc EM06 trackball](./docs/images/kyria-em06.webp)

## Key addresses
 
I name keys by half, row and position. The first letter is the half (`L` or `R`). The second is the row (`T` for top, `M` for middle, `B` for bottom, `U` for upper thumb and `L` for lower thumb). Count inwards from the outside edge of each half, starting at `0`.

So `RT0` is the outermost key on the right top row and `RT5` is the innermost. `LL3` is the fourth key in from the outside on the left lower thumb row. These are physical positions and don’t change with the layer.

I number the trackball buttons `M1`–`M7` clockwise from the top-left button, with `M8` the side button.

## Trackball integration

The ProtoArc EM06 connects to the dongle over Bluetooth, alongside the two keyboard halves. The trackball itself is unmodified. Its button reports are translated into ZMK position events so I can assign behaviours to them in the same keymap as the keyboard. The ball and scroll reports go through ZMK's pointing pipeline. The computer receives both keyboard and pointing reports from the dongle, without a separate connection to the trackball or host-side remapping software.

The six observable buttons participate in the same ZMK layers, combos and macros as the keyboard. I've reused the eight vacant module positions (51–58) for M1–M8; DPI and the drag-scroll mode switch remain onboard functions of the EM06. Configure the trackball in **ProtoArc Hub** with the following assignments before pairing it with the dongle. These are the input reports the ZMK decoder expects; the Base actions are assigned separately in the ZMK keymap.

| Button | ProtoArc Hub assignment (required) | ZMK Base action |
| --- | --- | --- |
| M1 | DPI cycle | DPI (onboard) |
| M2 | Forward | Copy |
| M3 | Backward | Paste |
| M4 | Drag scroll | Drag-scroll (onboard) |
| M5 | Right click | Right click |
| M6 | Wheel click | Middle click; hold and roll vertically to zoom |
| M7 | Left click | Left click |
| M8 | Ctrl | Toggle Mirror Number (MNUM) |

Press M2 and M3 together for a screenshot. Keep Forward, Backward and Ctrl assigned in Hub even though their ZMK actions are different.

I tap M8 to put the Number layer’s digits under my left hand. They stay there until I tap M8 again, lock a different mode or hit LU1 to reset. Both thumb rows and both outside columns keep their Base bindings. The remaining right-hand letter positions and default dial actions are disabled on MNUM. I can still use another mode temporarily and come back to my numbers.

Drag-scroll runs at half sensitivity, with fractional ticks on compatible hosts. M6 and the Number layer share Ctrl+wheel zoom. Roll up or tap NUM LT4 to zoom in, roll down or tap NUM LT3 to zoom out. Each step releases its own Ctrl immediately.

### Function-layer controls

| Key | Action |
| --- | --- |
| LT1 | Firmware and battery status |
| LT2 | EM06 diagnostics |
| LB1 | Unpair EM06 |
| LB2 | Pair EM06 |

A known bonded trackball normally reconnects automatically. LB2 initiates fresh pairing, rather than simply reconnecting. Both status actions type into the active application. Press a key or a programmable mouse button to stop the printout. The interrupting press still works normally. Moving the ball, scrolling or turning a dial leaves the printout running.

The [two templates](./src/kyria_status.c) share a [typing engine](./src/kyria_text.c) set to 5 ms down and 5 ms up. LT2 shows the source and age of the last confirmed EM06 battery sample. Neither status key requests a fresh Bluetooth reading.

The integration is in daily use on my setup and is now on `main`. It remains experimental and specific to this hardware: the EM06 requires legacy encrypted pairing and a device-specific HID report profile fallback. The firmware uses a pinned ZMK fork and compatibility patches. Independent half sleep still needs testing; mouse-aware home-row modifier resolution is a future experiment. See the setup and technical notes before trying it. The [pre-EM06 release](https://github.com/smcateer/zmk-halcyon-config/releases/tag/pre-em06) preserves the original firmware for rollback.

[Full EM06 setup and technical notes](./docs/em06.md)

## Layout

[ZMK keymap](./config/halcyon_kyria.keymap) · [Interactive view of the experiment](https://customkeymap.com/?load=https%3A%2F%2Fraw.githubusercontent.com%2Fsmcateer%2Fzmk-halcyon-config%2Fexperimental-kyria-modes%2Fconfig%2Fhalcyon_kyria.keymap&view=single&layer=0)

I spend a fair bit of time with my left hand on the keyboard and my right on the trackball. Cut, copy, paste, undo and redo are all on the left side of NAV. I can select something with the trackball and do something with it without shifting either hand.

### Experimental modes ([#25](https://github.com/smcateer/zmk-halcyon-config/issues/25))

I can change my mind. If I tap SYM and then NUM, the next key comes from NUM. If I reverse the taps it comes from SYM. The last thumb key wins, whatever the order in the keymap.

I have one persistent mode, initially Base, and at most one temporary selection. Only the effective mode and Base participate in key lookup. Transparent bindings always use Base. I still use the same gestures.

| Gesture | Result |
| --- | --- |
| Tap FUNC (LL1), NUM (LL2), NAV (LL4) or SYM (RL4) | Select it for the next keyboard action or one second, whichever comes first |
| Hold a selector while working | Use the mode for multiple actions, then return to the persistent mode on release |
| Select another mode while one is pending or held | Replace the earlier selection. Releasing the older thumb has no further effect |
| LT0 on FUNC, NUM, NAV or SYM | Lock the displayed mode, replacing any previous lock. LT0 again unlocks to Base |
| M8 | Toggle persistent MNUM and discard a temporary selection |
| LU1 | Reset to Base and cancel Caps Word |

A tap without an intervening action arms the one-shot on release. Repeated taps refresh it. There's no double-tap lock. Turning the NAV dial consumes a one-shot, but a held RT4 or RT5 keeps its dial action until released. Key-up still goes to the binding chosen at key-down.

Try the same physical key, RT4, in both orders. Start on Base and keep each tap under the one-second timeout.

| Sequence | Result | Return to |
| --- | --- | --- |
| SYM → NUM → RT4 | 7 | Base |
| NUM → SYM → RT4 | `<` | Base |
| NAV → FUNC → RT4 | F7 | Base |
| FUNC → NAV → RT4 | Home | Base |
| NAV → LT0 → NUM → RT4 | 7 | NAV |
| M8 → NAV → RM3 → LT4 (from Base) | Down, then 7 | MNUM |

The [transition logic](src/kyria_modes.c) is independent of ZMK. The [behaviour](src/behavior_kyria_mode.c) handles the timer and layer activation. The tests cover all 96 combinations of persistent mode and two successive selectors, plus the [actual keymap bindings](tests/mode_keymap_test.py).

Symbols are roughly **mathsy on the left, typingish on the right**. The Number layer has digits on the right and arithmetic on the left. `/`, `*`, `-` and `+` are in the same places on both layers. I want to reach for `+` in the same place whether I’m typing code or entering a calculation.

Press LU0 and LU1 together, or RU0 and RU1 together, within 50 ms on any layer to ring the bell. The macro toggles Num Lock twice. The sound depends on the computer’s lock-key accessibility settings. Individually those positions still give Delete, reset, @ and colon respectively. RB0 is GUI on Base, MNUM, Number, Function and NAV. Symbols retains Ctrl+Right.

## Encoders

Each dial responds to the keys next to it. A hold on the other side leaves the dial's action alone. The tables show clockwise / anticlockwise, with `--` meaning no adjacent key held. The layer is where the hold starts.

### Left encoder

| Layer / encoder | `--` | Hold `LT5` | Hold `LT4` |
| --- | --- | --- | --- |
| Base / left | Next / previous workspace | Alt+Tab / Alt+Shift+Tab | Ctrl+Tab / Ctrl+Shift+Tab |
| NAV / left | No action | No action | No action |

### Right encoder

| Layer / encoder | `--` | Hold `RT5` | Hold `RT4` |
| --- | --- | --- | --- |
| Base / right | Scroll down / up | Scroll right / left | Fast scroll down / up |
| NAV / right | Right / Left | Down / Up | Page Down / Page Up |

On Base the four keys tap P, B, J and L (LT4, LT5, RT5 and RT4 respectively). On NAV, RT4 taps Home and RT5 has no tap action.

* Release before 250 ms without a turn to send the tap.
* Release at or after 250 ms without a turn to cancel.
* Turn at any time while the key is down to use that dial’s mode and suppress the tap. LT5 presses Alt on the first left turn and releases it when I let go. A selected mode survives a one-shot NAV timeout.

Change `ENCODER_HOLD_TERM_MS` in the [keymap](./config/halcyon_kyria.keymap) to tune the cutoff. Number, Function and Symbols have no default rotation actions.

## The build

Both halves run on coin cells, with the holders inside the plate stack. I used encoder modules in place of the displays. I had custom plates made by JLCPCB: black anodised aluminium top plates without the puck holes, and stainless-steel bottom plates. The switches are low-profile Kailh Choc v1, with blank black LDSA caps. The upper thumb keys have convex caps on risers so I can distinguish the thumb rows by feel.

To check the dongle firmware build and the batteries, I hit `LT1` on Function and the dongle types this into whatever text field I’m in:

```text
KYRIA
Branch: em06-zoom-battery
Commit: bf5057c
Built: 2026-12-19 15:04
Battery:
LEFT   [##########--]  87%
RIGHT  [#########---]  79%
EM06   [####--------]  30%
```

The branch and seven-character commit identify the config repository checkout used to build the dongle. The build timestamp is Melbourne local time (CMake configuration time), automatically accounting for AEST and AEDT. The battery readings come from the two wireless halves and the connected EM06. The trackball reading is cached and refreshed every 15 minutes while connected. A zero needs two more readings to confirm it. The halves’ firmware versions are not reported.

## Drawing the layout

The [render script](./scripts/render_kyria.py) turns the ZMK keymap into input for keymap-drawer. It includes the encoder push buttons and the trackball alongside both keyboard halves on every layer. The trackball's programmable buttons are drawn from the same keymap bindings as the keyboard; the two onboard controls and the ball itself are shown for context. The SVG is checked in alongside the keymap so the diagram can show what’s on the branch you’re looking at.

![Kyria and EM06 keymap: all layers, including M1–M8](./diagrams/halcyon_kyria.svg)
