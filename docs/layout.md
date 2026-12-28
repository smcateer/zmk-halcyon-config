# Layout

This has been a fun part of the whole journey, and a great opportunity to torture myself and destroy a hard-won skill.

For the vast majority of the time I'm working, they're in one of two positions

* both hands on the keyboard halves, or
* left hand on the left keyboard half and right hand on the trackball

All the decisions below are centred on enabling my workflow in those two modes - e.g. if there's anything I might want to do on the keyboard while using the mouse, it had better be accessible on the left hand.

This is the setup with the key naming conventions spelt-out:

![Physical key addresses](images/key-addresses.svg)

## Typing

Having spent years getting reasonably proficient at typing QWERTY, I decided destory that hard-won skill by switching to [APTMAK](https://github.com/Apsu/aptmak). 🤣😬 In seriousness though, I was never comfortable with the accident of history that is QWERTY and always wanted to try something a bit closer to optimal. After a bit of playing around, I landed on APTMAK because it has good scores across a range of metrics (a rank-sum score across the metrics on [Cyanophage](https://cyanophage.github.io/#aptmak) may have been involved).

The only thing still I find frustrating about APTMAK is that there are quite a few SFBs (`AU`, `SC`, `SW`, ...), but that's a price you pay for having low stretches via low frequency keys on the inner cols (column 5 keys). To address this I did experiment with a `DUBS` layer that had all the common double-letter keys and SFBs like those above.

## Home row modifiers

Take away the bottom row of a conventional keyboard and you've got to find somewhere to put <kbd>Ctrl</kbd>, <kbd>Shift</kbd>, <kbd>Alt</kbd>, &c. I have them on the home row, in the same order on both hands counting in from the outside.

| Hold | Left | Right |
| --- | --- | --- |
| <kbd>GUI</kbd> | `LM1` <kbd>R</kbd> | `RM1` <kbd>O</kbd> |
| <kbd>Alt</kbd> | `LM2` <kbd>S</kbd> | `RM2` <kbd>I</kbd> |
| <kbd>Ctrl</kbd> | `LM3` <kbd>T</kbd> | `RM3` <kbd>A</kbd> |
| <kbd>Shift</kbd> | `LM4` <kbd>H</kbd> | `RM4` <kbd>N</kbd> |

Tap for the letter, hold for the modifier. What could possibly go wrong?

Well, for a start, typing `oy` and getting <kbd>Win</kbd>+<kbd>Y</kbd> is quite irritating. I tend to roll one key into the next when I'm typing. On the other hand, if I'm about to use a shortcut I've generally stopped typing for a bit. So [after a bit of mucking around](https://github.com/smcateer/zmk-halcyon-config/commit/37f9f28fb79f93eedd9d9b7dcee419c334071ab1) I settled on requiring a **500 ms gap before** a home-row modifier on Base. I don't have to hold the key for half a second. The tapping term is 280 ms and the hold triggers are on the opposite hand. The equivalent bindings on SYM, NUM and MNUM don't have the prior-idle requirement.

`LB1` and `RB1` are one-shot <kbd>Shift</kbd>. Tap either, release it, then type the letter. Hold it for several capitals, or use `RT0` for Caps Word.

At one stage I could hold <kbd>Shift</kbd> and type a series of capitals right up until I hit <kbd>H</kbd> or <kbd>N</kbd>. Then I'd get lower case. As it happens, <kbd>H</kbd> and <kbd>N</kbd> are also my two home-row <kbd>Shift</kbd> keys. We'd tried getting the modifiers down early while the firmware was still deciding what to do. In some circumstances it would release a <kbd>Shift</kbd> it hadn't pressed, helpfully releasing the one I *had* pressed. [We pulled that out](https://github.com/smcateer/zmk-halcyon-config/commit/ac3f264372be0016a25026eb60d0ee19c0151970).

`RB0` is <kbd>GUI</kbd> on Base, MNUM, Number, Function and NAV. Symbols retains <kbd>Ctrl</kbd>+<kbd>Right</kbd>.

## Modes and excursions

One of the reasons I wanted [all those thumb keys](hardware.md#all-thumbs) was to avoid having to hold down a typing key to get at another layer. I can type <kbd>E</kbd> and then immediately go looking for a symbol without anybody having to make a judgement about how long I meant to hold the <kbd>E</kbd>.

My **mode** is where I come back to. Almost always, that’s **Base**.

Most of the time I only want something from another layer for a key or two. I call that an **excursion**. If I want to move the cursor one place to the left, I tap <kbd>NAV</kbd> and then `RM4`. If I want to move around for a bit, I hold <kbd>NAV</kbd> and use the arrow keys. Either way, once I’m done I can just carry on typing.

As a VIM boi I find this fairly natural. Think of <kbd>Ctrl</kbd>+<kbd>O</kbd> in Insert mode. I can duck out, issue one Normal mode command and go straight back to typing.

Occasionally I want to change where I come back to. If I’m entering a column of figures, I tap `M7` to make MNUM my mode. Now I can type a number, tap <kbd>NAV</kbd> then <kbd>Down</kbd>, and type the next number. The excursion is exactly the same. This time I come back to MNUM.

I think of this as two registers: the **mode register** remembers where I'm coming back to and the **excursion register** holds the temporary layer and whether I've tapped or am holding its key.

Here are some example states and the events that move me between them. The boxes show the two register values after each event; `M` is the mode and `E` is the excursion.

```mermaid
flowchart TD
    B["M: BASE<br/>E: NONE"]
    BNH["M: BASE<br/>E: NUM (HOLD)"]
    BNT["M: BASE<br/>E: NUM (TAP)"]
    N["M: NUM<br/>E: NONE"]
    NVH["M: NUM<br/>E: NAV (HOLD)"]
    NVT["M: NUM<br/>E: NAV (TAP)"]
    V["M: NAV<br/>E: NONE"]
    BVH["M: BASE<br/>E: NAV (HOLD)"]
    MN["M: MNUM<br/>E: NONE"]

    B -->|Press NUM| BNH
    BNH -->|Release unused - tap| BNT
    BNH -->|Key action| BNH
    BNH -->|Release after use| B
    BNT -->|Action or 1 s timeout| B
    BNH -->|Lock LT0| N
    BNT -->|Lock LT0| N

    N -->|Press NAV| NVH
    NVH -->|Release unused - tap| NVT
    NVH -->|Release after use| N
    NVT -->|Action or 1 s timeout| N
    NVH -->|Lock LT0| V
    NVT -->|Lock LT0| V

    BNT -->|Press NAV| BVH
    BVH -->|Escape LU1| B
    N -->|Unlock LT0 or escape LU1| B
    V -->|Unlock LT0 or escape LU1| B
    NVT -->|Escape LU1| B
    B -->|Tap M7| MN
    MN -->|Tap M7 or escape LU1| B
```

This shows representative transitions rather than every possible combination of layers. In particular, escape works from every state.

An excursion takes precedence over the mode, and clearing it reveals the mode again. There is no stack of layers to unwind.

The transitions, with `L` being the layer selected by its thumb key (<kbd>FUNC</kbd> at `LL1`, <kbd>NUM</kbd> at `LL2`, <kbd>NAV</kbd> at `LL4` or <kbd>SYM</kbd> at `RL4`), are:

| Event | Mode register | Excursion register |
| --- | --- | --- |
| Press layer key | — | `(L, hold)` (replace any previous excursion) |
| Release without using it (tap) | — | `(L, tap)`, start 1 s timeout |
| Key action while holding | — | Remain held |
| Release after use | — | Empty |
| Key action or timeout after a tap | — | Empty |
| Lock (`LT0`) on FUNC, NUM, NAV or SYM | Effective layer, or Base if already my mode | Empty |
| Tap `M7` | MNUM, or Base if already in MNUM mode | Empty |
| Escape (`LU1`) | Base | Empty |

A dash indicates no change. The held excursion also remembers whether it's been used; only the unused release leaves a tapped one-shot behind. Releases from an excursion that's already been replaced are ignored. Escape also cancels Caps Word.

### What if I change my mind?

When I [made MNUM persistent](https://github.com/smcateer/zmk-halcyon-config/commit/e4b9172c12567c44553d1ebddad95560d1f5fbe4), where it sat in the layer list mattered. With several layers active, their numerical order could decide which key I got. I hadn’t even realised some of that was happening.

**The last excursion wins.** If I tap <kbd>SYM</kbd>, change my mind and tap <kbd>NUM</kbd>, I get NUM. The order of the layers in the keymap makes no difference.

Try the same physical key, `RT4`, in both orders. Start on Base and keep each tap under the one-second timeout.

| Sequence | Result | Return to |
| --- | --- | --- |
| <kbd>SYM</kbd> → <kbd>NUM</kbd> → `RT4` | <kbd>7</kbd> | Base |
| <kbd>NUM</kbd> → <kbd>SYM</kbd> → `RT4` | <kbd>&lt;</kbd> | Base |
| <kbd>NAV</kbd> → <kbd>FUNC</kbd> → `RT4` | <kbd>F7</kbd> | Base |
| <kbd>FUNC</kbd> → <kbd>NAV</kbd> → `RT4` | <kbd>Home</kbd> | Base |
| <kbd>NAV</kbd> → `LT0` → <kbd>NUM</kbd> → `RT4` | <kbd>7</kbd> | NAV |
| `M7` → <kbd>NAV</kbd> → `RM3` → `LT4` (from Base) | <kbd>Down</kbd>, then <kbd>7</kbd> | MNUM |

There’s one [corner case in the experiment](https://github.com/smcateer/zmk-halcyon-config/issues/25#issuecomment-8083605148). If I hold <kbd>NAV</kbd>, tap <kbd>NUM</kbd> and press `RM4` four times, I get `4nnn` in Base. The NUM excursion has replaced NAV. I’d expected the arrows to come back while my thumb was still down. I'm not overly bothered by it, but it does make for a slightly odd experience sitting there holding <kbd>NAV</kbd> and typing `nnn`.

Only one layer above Base is active at a time. During an excursion, transparent keys use their Base bindings even if my mode is MNUM. Key-up uses the binding selected at key-down. Repeated taps refresh a one-shot. Turning the NAV dial consumes the one-shot, but a held `RT4` or `RT5` keeps its dial action until released.

## Symbols and numbers

Symbols are roughly **mathsy on the left, typingish on the right**. The Number layer has digits on the right and arithmetic on the left. <kbd>/</kbd>, <kbd>*</kbd>, <kbd>-</kbd> and <kbd>+</kbd> are in the same places on both layers. I want to reach for <kbd>+</kbd> in the same place whether I’m typing code or entering a calculation.

My right-hand number pad has <kbd>7</kbd>, <kbd>8</kbd>, <kbd>9</kbd> across the top, <kbd>4</kbd>, <kbd>5</kbd>, <kbd>6</kbd> in the middle and <kbd>1</kbd>, <kbd>2</kbd>, <kbd>3</kbd> down the bottom. <kbd>0</kbd> is under the little finger on the home row. Tap `RT5` for the calculator, hold it for <kbd>Alt</kbd>+<kbd>F4</kbd>.

### Now put your right hand on the trackball

I've just put all the digits under the hand I'm using to select a cell in a spreadsheet.

Hence MNUM (Mirror Number). Tap the side button on the trackball (`M7`) and the digits are reflected onto the left hand. Same fingers, other hand. I've kept the thumb keys and outside columns, so I still have <kbd>Tab</kbd>, <kbd>Enter</kbd>, <kbd>Esc</kbd>, <kbd>Delete</kbd>, &c. It's quite deliberately a mixture of Base and NUM.

I started with a one-shot. It turns out quite a lot of the numbers I type have more than one digit. I now use `M7` to change **mode**.

1. Click in a cell and tap `M7`.
2. Type a number with the left hand.
3. Tap <kbd>NAV</kbd> then <kbd>Down</kbd> (`RM3`) to move down a row, or just click in another cell.
4. Carry on entering numbers. I'm still in MNUM.
5. Tap `M7` again or hit `LU1` when I'm done.

This was a particularly good test of the [new mode model](https://github.com/smcateer/zmk-halcyon-config/commit/c96e61f). I want exactly the same NAV excursion I make from Base, including the bit where I end up back where I started.

## Navigation and editing

On NAV I have <kbd>Left</kbd>, <kbd>Down</kbd>, <kbd>Up</kbd>, <kbd>Right</kbd> across the right home row (surprise, surprise). <kbd>Home</kbd>, <kbd>Page Down</kbd>, <kbd>Page Up</kbd> and <kbd>End</kbd> are immediately above them. If I'm moving a fair way through a document I can use the right encoder as well.

On the left I've got <kbd>Select All</kbd>, <kbd>Undo</kbd>, <kbd>Redo</kbd>, <kbd>Cut</kbd>, <kbd>Copy</kbd>, <kbd>Paste</kbd>, <kbd>clipboard history</kbd> and <kbd>Print Screen</kbd>. Hold <kbd>Copy</kbd> or <kbd>Paste</kbd> to add <kbd>Shift</kbd> to the shortcut (handy in a terminal).

With the right hand on the trackball I can select some text, copy it with `M1`, select something else and paste over it with `M2`. Press `M1` and `M2` together (within 100 ms) for a screenshot. If I'm already holding a mouse button down with the right hand I can do the editing with the left instead.

## Turning things

I have five virtual desktops. If I want to go two desktops to the right I give the left encoder a flick. If I've gone three, I wind it back one. I hadn't given the encoders a great deal of thought when I ordered the Kyria and I'd now be very reluctant to give them up.

Each dial responds to the keys next to it. A hold on the other side leaves the dial's action alone. The tables show clockwise / anticlockwise, with `--` meaning no adjacent key held. The layer is where the hold starts.

### Left encoder

Press the left dial on Base for <kbd>GUI</kbd>+<kbd>Tab</kbd>. Rotation has its own bindings.

| Layer / encoder | `--` | Hold `LT5` | Hold `LT4` |
| --- | --- | --- | --- |
| Base / left | Next / previous workspace | <kbd>Alt</kbd>+<kbd>Tab</kbd> / <kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>Tab</kbd> | <kbd>Ctrl</kbd>+<kbd>Tab</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Tab</kbd> |
| NAV / left | No action | No action | No action |

### Right encoder

| Layer / encoder | `--` | Hold `RT5` | Hold `RT4` |
| --- | --- | --- | --- |
| Base / right | Scroll down / up | Scroll right / left | Fast scroll down / up |
| NAV / right | <kbd>Right</kbd> / <kbd>Left</kbd> | <kbd>Down</kbd> / <kbd>Up</kbd> | <kbd>Page Down</kbd> / <kbd>Page Up</kbd> |

### Tap, turn or abandon

The four top-row keys closest to the split are <kbd>P</kbd>, <kbd>B</kbd>, <kbd>J</kbd> and <kbd>L</kbd>. On NAV, `RT4` taps <kbd>Home</kbd> and `RT5` has no tap action.

Say I put my finger on <kbd>B</kbd> (`LT5`). At this point I might want to type a <kbd>B</kbd>. I might want to <kbd>Alt</kbd>+<kbd>Tab</kbd>. I might be sitting here thinking about what I want for lunch.

* Let go before 250 ms without turning the dial and I get a <kbd>B</kbd>.
* Turn the left dial and down goes <kbd>Alt</kbd> on the first click. Each click tabs through the applications. I can reverse direction as often as I like. Let go of <kbd>B</kbd> and up comes <kbd>Alt</kbd>.
* Let go at or after 250 ms without having turned the dial and absolutely nothing happens.

I can sit there for as long as I like before turning the dial. The [250 ms](../config/halcyon_kyria.keymap) only determines whether I get a letter if I *don't* turn it. There's no default rotation on NUM, MNUM, SYM or FUNC.

The idea for this came from trying to work out what to do with the middle button on the trackball.

## Rolling things

| Button | What I get |
| --- | --- |
| `M0` | Cycle DPI |
| `M1` / `M2` | Copy / paste, together for a screenshot |
| `M3` | Drag-scroll |
| `M4` | Right click |
| `M5` | Middle click or zoom |
| `M6` | Left click |
| `M7` | Toggle MNUM |

If you're setting one up, see the [rather different assignments in ProtoArc Hub](plumbing.md#button-assignments).

I use `M3` to turn the ball into a two-dimensional scroll wheel. I've halved the scroll sensitivity. This led to the mildly interesting question of how to send the computer half a click of a scroll wheel ([plumbing](plumbing.md#half-a-click)).

### Zoom

I quite like middle-clicking a tab to close it. I also quite like holding the middle button and rolling the ball to zoom. What I *don't* particularly want to do at the end of zooming a web page is close it.

So the click happens on release, provided I've held `M5` for less than 280 ms and moved the ball less than 12 counts in total. While I'm holding it the pointer stays put. Roll vertically and I get <kbd>Ctrl</kbd>+wheel. NUM `LT3` and `LT4` give me the same zoom out and in respectively.

The [first version](https://github.com/smcateer/zmk-halcyon-config/commit/fa62b03878a77aff03640aa0b2053ef69f1ff8ee) held <kbd>Ctrl</kbd> for the gesture. Switching off the mouse and typing <kbd>T</kbd> could open a new tab while the dongle waited to notice the disconnect. I tried [discrete plus and minus shortcuts](https://github.com/smcateer/zmk-halcyon-config/commit/e855b2e8ac227a9b51f499d61a98072f8a6a9084), then [went back to wheel events](https://github.com/smcateer/zmk-halcyon-config/commit/e4b9172c12567c44553d1ebddad95560d1f5fbe4), this time releasing <kbd>Ctrl</kbd> after each step.

## Odds and ends

FUNC has <kbd>F1</kbd>–<kbd>F12</kbd> on the right, with <kbd>F1</kbd>–<kbd>F9</kbd> laid out like the numbers on NUM. On the left are the [status printouts](status.md) (`LT1` and `LT2`) and [EM06 unpair and pair](build.md#pairing-the-trackball) (`LB1` and `LB2`). `LL0` gives me <kbd>Ctrl</kbd>+<kbd>Enter</kbd> on Base and the thumb binding carries through.

Where practical I change OS shortcuts so I can use the same layout on both machines. This usually means changing Ubuntu to match Windows. I have rather more say in how my home computer is configured than my work one.

### The bell

Press `LU0` and `LU1` together, or `RU0` and `RU1` together, within 50 ms on any layer to ring the bell. The macro toggles <kbd>Num Lock</kbd> twice. The sound depends on the computer’s lock-key accessibility settings. Individually those positions still give <kbd>Delete</kbd>, reset, <kbd>@</kbd> and <kbd>:</kbd> respectively.

The [original bell](https://github.com/smcateer/zmk-halcyon-config/commit/206a72bc5bcee6cdc964ecc845f18654e0282969) took a key on each of two layers. [Moving it to the upper thumbs](https://github.com/smcateer/zmk-halcyon-config/commit/e4b9172c12567c44553d1ebddad95560d1f5fbe4) means I can ring it with either hand from anywhere. And what use is <kbd>Num Lock</kbd> to a split keyboard user anyway?

## Things I might try

* Hold <kbd>NAV</kbd> and flick the ball to issue a command. How often am I going to do this accidentally?
* Have a mouse click resolve a pending home-row modifier so I can <kbd>Ctrl</kbd>+click a bit faster.
* Change what the trackball buttons do on different layers. At present the six buttons the dongle sees have the same bindings throughout.
* Revisit whether a one-shot should return to a still-held layer. See `4nnn` above.

[Hardware](hardware.md) · [Plumbing](plumbing.md) · [Status](status.md)
