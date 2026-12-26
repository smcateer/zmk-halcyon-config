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

I tap M8 to put the Number layer’s digits under my left hand. They stay there until I tap M8 again, lock a different mode or hit LU1 to reset. Both thumb rows and both outside columns keep their Base bindings. The remaining right-hand letter positions and default dial actions are disabled on MNUM. I can make an excursion to NAV and come straight back to my numbers.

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

### Modes and excursions

My **mode** is where I come back to. Almost always, that’s **Base**.

Most of the time I only want something from another layer for a key or two. I call that an **excursion**. If I want to move the cursor one place to the left, I tap NAV and then RM4. If I want to move around for a bit, I hold NAV and use the arrow keys. Either way, once I’m done I can just carry on typing.

I think using Vim makes this feel particularly natural to me. The closest analogy is `Ctrl+O` in Insert mode. I can run one Normal mode command and Vim puts me straight back into Insert mode. That’s pretty much how I use a one-shot.

Occasionally I want to change where I come back to. If I’m entering a column of figures, I tap M8 to make MNUM my mode. Now I can type a number, tap NAV then Down, and type the next number. The excursion is exactly the same. This time I come back to MNUM.

**The last excursion wins.** If I tap SYM, change my mind and tap NUM, I get NUM. The order of the layers in the keymap makes no difference.

| Gesture | Result |
| --- | --- |
| Tap FUNC (LL1), NUM (LL2), NAV (LL4) or SYM (RL4) | One-shot excursion for the next keyboard action. Expires one second after release |
| Hold the same thumb key while working | Held excursion for as many actions as I like. Release to return to my mode |
| Start another excursion | Replace the previous one, even if I’m still holding its thumb key |
| Press LT0 on FUNC, NUM, NAV or SYM | Make that layer my mode. Press LT0 there again to return to Base |
| Tap M8 | Switch to MNUM or back to Base, ending any excursion |
| Press LU1 | Return to Base, end any excursion and cancel Caps Word |

There’s one [corner case in the experiment](https://github.com/smcateer/zmk-halcyon-config/issues/25#issuecomment-8083605148). If I hold NAV, tap NUM and press RM4 four times, I get `4nnn` in Base. The NUM excursion has replaced NAV. I’d expected the arrows to come back while my thumb was still down.

#### Trying it out

Try the same physical key, RT4, in both orders. Start on Base and keep each tap under the one-second timeout.

| Sequence | Result | Return to |
| --- | --- | --- |
| SYM → NUM → RT4 | 7 | Base |
| NUM → SYM → RT4 | `<` | Base |
| NAV → FUNC → RT4 | F7 | Base |
| FUNC → NAV → RT4 | Home | Base |
| NAV → LT0 → NUM → RT4 | 7 | NAV |
| M8 → NAV → RM3 → LT4 (from Base) | Down, then 7 | MNUM |

#### Implementation

Only one layer above Base is active at a time. During an excursion, transparent keys use their Base bindings even if my mode is MNUM. Key-up uses the binding selected at key-down. Repeated taps refresh a one-shot. Turning the NAV dial consumes the one-shot, but a held RT4 or RT5 keeps its dial action until released.

The [transition logic](src/kyria_modes.c) is independent of ZMK. The [behaviour](src/behavior_kyria_mode.c) handles the timer and layer activation. The tests cover all 96 combinations of a mode and two successive excursions, plus the [actual keymap bindings](tests/mode_keymap_test.py).

### Symbols and shortcuts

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
