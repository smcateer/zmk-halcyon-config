# Modes and excursions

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

## Trying it out

Try the same physical key, RT4, in both orders. Start on Base and keep each tap under the one-second timeout.

| Sequence | Result | Return to |
| --- | --- | --- |
| SYM → NUM → RT4 | 7 | Base |
| NUM → SYM → RT4 | `<` | Base |
| NAV → FUNC → RT4 | F7 | Base |
| FUNC → NAV → RT4 | Home | Base |
| NAV → LT0 → NUM → RT4 | 7 | NAV |
| M8 → NAV → RM3 → LT4 (from Base) | Down, then 7 | MNUM |

## Implementation

Only one layer above Base is active at a time. During an excursion, transparent keys use their Base bindings even if my mode is MNUM. Key-up uses the binding selected at key-down. Repeated taps refresh a one-shot. Turning the NAV dial consumes the one-shot, but a held RT4 or RT5 keeps its dial action until released.

The [transition logic](../src/kyria_modes.c) is independent of ZMK. The [behaviour](../src/behavior_kyria_mode.c) handles the timer and layer activation. The tests cover all 96 combinations of a mode and two successive excursions, plus the [actual keymap bindings](../tests/mode_keymap_test.py).

## How I ended up here

When I [made MNUM persistent](https://github.com/smcateer/zmk-halcyon-config/commit/e4b9172c12567c44553d1ebddad95560d1f5fbe4), where it sat in the layer list mattered. With several layers active, their numerical order could decide which key I got. I hadn’t even realised some of that was happening.

The [mode experiment](https://github.com/smcateer/zmk-halcyon-config/commit/c96e61f) makes the order I press keys in decisive. I tried the sequences above on the keyboard and got the results in the table, including the return to MNUM. I also tried locking SYM and taking a NAV excursion for Down. I was back on SYM afterwards.

The question left by `4nnn` is whether the firmware should remember a still-held thumb underneath a one-shot. That would give me `4` followed by three Left arrows. It would also mean having to remember what I was holding before I changed my mind. I’m inclined to live with the corner case for a while.

[Layout](layout.md) · [Trackball number entry](trackball.md#mirrored-numbers) · [Keymap](../README.md#keymap)
