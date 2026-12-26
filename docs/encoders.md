# Encoders

I scroll a document with the right dial and change workspaces with the left. Holding a neighbouring key changes what the next click of that dial does. [Key addresses](../README.md#key-addresses) are physical, so LT5 stays LT5 even when it stops typing B.

Each dial responds to the keys next to it. A hold on the other side leaves the dial's action alone. The tables show clockwise / anticlockwise, with `--` meaning no adjacent key held. The layer is where the hold starts.

## Left encoder

Press the left dial on Base for GUI+Tab. Rotation has its own bindings.

| Layer / encoder | `--` | Hold `LT5` | Hold `LT4` |
| --- | --- | --- | --- |
| Base / left | Next / previous workspace | Alt+Tab / Alt+Shift+Tab | Ctrl+Tab / Ctrl+Shift+Tab |
| NAV / left | No action | No action | No action |

## Right encoder

| Layer / encoder | `--` | Hold `RT5` | Hold `RT4` |
| --- | --- | --- | --- |
| Base / right | Scroll down / up | Scroll right / left | Fast scroll down / up |
| NAV / right | Right / Left | Down / Up | Page Down / Page Up |

## Tap, turn or abandon\n\nOn Base the four keys tap P, B, J and L (LT4, LT5, RT5 and RT4 respectively). On NAV, RT4 taps Home and RT5 has no tap action.

* Release before 250 ms without a turn to send the tap.
* Release at or after 250 ms without a turn to cancel.
* Turn at any time while the key is down to use that dial’s mode and suppress the tap. LT5 presses Alt on the first left turn and releases it when I let go. A selected mode survives a one-shot NAV timeout.

Change `ENCODER_HOLD_TERM_MS` in the [keymap](../config/halcyon_kyria.keymap) to tune the cutoff. MNUM, Number, Function and Symbols have no default rotation actions.

## Why wait for the first click?

I [added navigation](https://github.com/smcateer/zmk-halcyon-config/commit/c908d766b4386d1de36db2679d0fd444eb68f61d) and then [made the dials independent](https://github.com/smcateer/zmk-halcyon-config/commit/72883fb5027a698359a930015a1ea3c2974305d9). The useful idea came from the middle button on the [trackball](trackball.md#zoom). I can put my finger down before I’ve decided to do anything.

Hold LT5 on Base and nothing happens yet. Turn once and the dongle presses Alt and taps Tab. Keep turning to cycle through applications, reverse to go back, then release LT5 to let go of Alt. If I change my mind and release after 250 ms without turning, I haven’t involved the application switcher at all.

The [250 ms cutoff](https://github.com/smcateer/zmk-halcyon-config/commit/e4b9172c12567c44553d1ebddad95560d1f5fbe4) only decides whether an unused hold was a tap. If I find myself dropping letters I’ll try increasing it. I’d test quick rolls through P and B, a delayed first turn, reversing direction and turning the other dial while LT5 is held.

[Gesture state](../src/kyria_encoder_state.h) · [Rotation actions](../src/behavior_kyria_encoder_action.c) · [Tests](../tests/encoder_test.c)
