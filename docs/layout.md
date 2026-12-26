# Layout

I brought [my APTMAK layout](https://github.com/smcateer/zmk-halcyon-config/commit/d1ffc2f9879c7b0fda2c8acfa3c82042ad1d39f6) over from the Voyager. I type E with my left thumb (LL3) and Space with my right (RL3). Q and Z are on LB5 and RB5. I’d rather stretch inwards for Q than for something I type all the time.

[How to read the addresses](../README.md#key-addresses) · [All layers](../README.md#keymap) · [Bindings](../config/halcyon_kyria.keymap)

My thumbs also give me [FUNC, NUM, NAV and SYM](modes.md). LL0 sends Ctrl+Enter. The four keys next to the [encoders](encoders.md) double as dial controls.

## Modifiers

| Hold | Left | Right |
| --- | --- | --- |
| GUI | LM1 R | RM1 O |
| Alt | LM2 S | RM2 I |
| Ctrl | LM3 T | RM3 A |
| Shift | LM4 H | RM4 N |

On Base I use a 280 ms tapping term and opposite-hand triggers. The important bit for me is the [500 ms pause](https://github.com/smcateer/zmk-halcyon-config/commit/37f9f28fb79f93eedd9d9b7dcee419c334071ab1). During a run of typing I want letters. I’ll generally have stopped typing for a bit before I reach for a shortcut. The modifier bindings on NUM and SYM don’t require that pause.

LB1 and RB1 are one-shot Shift. Tap either, release it, then type the letter. Hold it for several capitals, or use RT0 for Caps Word. Shift turns comma into `!` and full stop into `?`.

I used to let Ctrl and Shift take effect while the firmware was still deciding between a tap and a hold. If the typing rule forced a tap, the firmware could release a Shift it had never pressed. That cancelled the Shift I was holding with my little finger. [Removing that path](https://github.com/smcateer/zmk-halcyon-config/commit/ac3f264372be0016a25026eb60d0ee19c0151970) fixed the reported H/N lowercase regression. Mouse-aware hold resolution is not implemented, so quick mouse chords can still require waiting for the normal hold decision.

## Symbols and shortcuts

Symbols are roughly **mathsy on the left, typingish on the right**. The Number layer has digits on the right and arithmetic on the left. `/`, `*`, `-` and `+` are in the same places on both layers. I want to reach for `+` in the same place whether I’m typing code or entering a calculation.

I spend a fair bit of time with my left hand on the keyboard and my right on the trackball. Cut, copy, paste, undo and redo are all on the left side of NAV. I can select something with the trackball and do something with it without shifting either hand.

## Bell

Press LU0 and LU1 together, or RU0 and RU1 together, within 50 ms on any layer to ring the bell. The macro toggles Num Lock twice. The sound depends on the computer’s lock-key accessibility settings. Individually those positions still give Delete, reset, @ and colon respectively.

RB0 is GUI on Base, MNUM, Number, Function and NAV. Symbols retains Ctrl+Right.

The [original bell](https://github.com/smcateer/zmk-halcyon-config/commit/206a72bc5bcee6cdc964ecc845f18654e0282969) took a key on each of two layers. [Moving it to the upper thumbs](https://github.com/smcateer/zmk-halcyon-config/commit/e4b9172c12567c44553d1ebddad95560d1f5fbe4) means I can ring it with either hand from anywhere.

## Things I’ve tried

I experimented with “magic” and “repeat” keys. Both broke my typing rhythm. I abandoned the idea.

One thing I’d still like to test is whether a trackball click should settle a pending home-row modifier. I’d try quick Ctrl+clicks alongside ordinary typing and selection before deciding whether that helps.
