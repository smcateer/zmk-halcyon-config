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

When home row modifiers are enabled by the prior-idle rule, the intended hold threshold is 280 ms. In [replay testing](hardware-tests.md#2027-01-01-test-results), the earlier firmware tapped at 280 ms and held at 281 ms. The [self-release fix](programming.md#test-on-the-dongle) passes the native regression test. Repeat it on hardware after flashing.

Take away the bottom row of a conventional keyboard and you've got to find somewhere to put <kbd>Ctrl</kbd>, <kbd>Shift</kbd>, <kbd>Alt</kbd>, &c. I have them on the home row, in the same order on both hands counting in from the outside.

| Hold | Left | Right |
| --- | --- | --- |
| <kbd>GUI</kbd> | `LM1` <kbd>R</kbd> | `RM1` <kbd>O</kbd> |
| <kbd>Alt</kbd> | `LM2` <kbd>S</kbd> | `RM2` <kbd>I</kbd> |
| <kbd>Ctrl</kbd> | `LM3` <kbd>T</kbd> | `RM3` <kbd>A</kbd> |
| <kbd>Shift</kbd> | `LM4` <kbd>H</kbd> | `RM4` <kbd>N</kbd> |

I am happy to use these for chording things like <kbd>CTRL</kbd>+<kbd>F</kbd>, but really hate it for capitalizing letters for typing. For that reason I also (kinda redundantly) have `LB1` and `RB1` as one-shot <kbd>Shift</kbd> keys. Tap either, release it, then type the letter (can be held too for multible caps). I *loooovvee* typing with one-shot <kbd>Shift</kbd>! I also have <kbd>Caps WORD</kbd> on `RT0`.

## Modes and excursions

One of the reasons I wanted [all those thumb keys](hardware.md#all-thumbs) was to avoid having to use tap/hold keys for layer access. I just don't like chording, especially when typing since it breaks my rhythm. For that reason, I use a different model to the usual stack of layers and have a dedicated key for accessing each layer.

The mental model has two registers (the code has variables that keep track of these too):
* **mode** which you deliberately set and which persists until you explicitly kill it
* **excursion** which is more volatile only lasts one keystroke or while you hold a layer key

These state diagrams show the register values after each event. `X` and `Y` are arbitrary starting values for the mode and excursion.

![Mode and excursion register transitions](images/mode-transitions.svg)

Blue indicates a tapped excursion and red a held excursion. Lock works in either case, and reset (`LU1`) works from every state.

An excursion takes precedence over the mode, and clearing it reveals the mode again. There is no stack of layers to unwind - you can access any layer from state. Transparent keys fall-through to `BASE` from all layers.

## Symbols and numbers

Symbols are roughly **mathsy on the left, typingish on the right**. The Number layer has digits on the right and arithmetic on the left. <kbd>/</kbd>, <kbd>*</kbd>, <kbd>-</kbd> and <kbd>+</kbd> are in the same places on both layers. I want to reach for <kbd>+</kbd> in the same place whether I’m typing code or entering a calculation.

My right-hand number pad has <kbd>7</kbd>, <kbd>8</kbd>, <kbd>9</kbd> across the top, <kbd>4</kbd>, <kbd>5</kbd>, <kbd>6</kbd> in the middle and <kbd>1</kbd>, <kbd>2</kbd>, <kbd>3</kbd> down the bottom. <kbd>0</kbd> is under the little finger on the home row. Tap `RT5` for the calculator, hold it for <kbd>Alt</kbd>+<kbd>F4</kbd>.

## Mirrored number layer (`MNUM`)

A use case I'm particularly interested in is typing numbers with my hand on the mouse. On a normal keyboard, the approach is to reach across yourself to the numpad, but that doesn't work here (I'm hardly even willing to leave the home row).

The `M7` side button on the trackball changes the mode to `MNUM` (i.e. it sticks until you hit <kbd>RESET</kbd>), and it does what it says on the tin - mirrors the right hand number layer onto the left hand.

Say you are entering numbers into Excel:

1. Tap `M7` on the mouse
1. Click on a cell
1. Type <kbd>123</kbd>
1. Scroll to another part of the sheet with the mouse
1. Click on another cell
1. Type <kbd>456</kbd>
1. Tap <kbd>RESET</kbd>

All this would be possible without `MNUM`, but it would either involve a lot of moving your hand between the keyboard and mouse a bunch of times, or some split keyboard gymnastics (<kbd>NUM LOCK</kbd> and reach across to the other half and try to find the keys)

## Navigation and editing

On NAV I have <kbd>Left</kbd>, <kbd>Down</kbd>, <kbd>Up</kbd>, <kbd>Right</kbd> across the right home row (VIM style). <kbd>Home</kbd>, <kbd>Page Down</kbd>, <kbd>Page Up</kbd> and <kbd>End</kbd> are immediately above them. If I'm moving a fair way through a document I can use the right encoder as well.

On the left I've got <kbd>Select All</kbd>, <kbd>Undo</kbd>, <kbd>Redo</kbd>, <kbd>Cut</kbd>, <kbd>Copy</kbd>, <kbd>Paste</kbd>, <kbd>clipboard history</kbd> and <kbd>Print Screen</kbd> (for screenshots). Hold <kbd>Copy</kbd> or <kbd>Paste</kbd> to add <kbd>Shift</kbd> to the shortcut (handy in a terminal and a few other places).

At the moment, there's a bit of legacy redundancy here - copy/paste are on this layer, and also on the mouse. A different approach would be for mouse movement to activate right hand layer with:
* mouse buttons
* copy, paste, cut, screenshot, ...
* mnum activated on a keypress ...

## Encoders

Each half of the keyboard has an encoder - a stepped dial that emits events with each click CW or CCW. They can also be pressed down like a regular button.

Encoders offer a different type of input that I find really useful for particular types of interaction.

I have them set up so that when you hold the adjacent keys you get alternate operations. With your thumb and index finger on the encoder, you can comfortably hold:
| | Left | Right |
| --- | --- | --- |
| Thumb and index | Left encoder | Right encoder |
| Middle | `LT5` | `RT5` |
| Ring | `LT4` | `RT4` |


### Left encoder

Press the left dial on Base for <kbd>GUI</kbd>+<kbd>Tab</kbd>

| Layer / encoder | `--` | Hold `LT5` | Hold `LT4` |
| --- | --- | --- | --- |
| Base / left | Workspace flipping | App flipping (<kbd>Alt</kbd>+<kbd>Tab</kbd>) | Tab flipping (<kbd>Ctrl</kbd>+<kbd>Tab</kbd>) |

### Right encoder

| Layer / encoder | `--` | Hold `RT5` | Hold `RT4` |
| --- | --- | --- | --- |
| Base / right | Scroll down / up | Scroll right / left | Fast scroll down / up |
| NAV / right | <kbd>Right</kbd> / <kbd>Left</kbd> | <kbd>Down</kbd> / <kbd>Up</kbd> | <kbd>Page Down</kbd> / <kbd>Page Up</kbd> |

### Tap, turn or abandon

The logic on the encoder mod keys is as follows:

* tap and release without turning the encoder
    * hold less than 250 ms - get the underlying tap action (<kbd>P</kbd>, <kbd>B</kbd>, <kbd>J</kbd> or <kbd>L</kbd> on `BASE`)
    * hold for 250 ms or more - nothing happens (interpreted as an aborted encoder mod)
* tap and turn the encoder before release - start firing off the encoder actions

Note that for the app flipping, the sequence is
1. press <kbd>B</kbd> - do nothing 
1. turn encoder - press <kbd>Alt</kbd> and tap <kbd>Tab</kbd> (or <kbd>Shift</kbd>+<kbd>Tab</kbd>)
1. subsequent encoder turns tap <kbd>Tab</kbd> (or <kbd>Shift</kbd>+<kbd>Tab</kbd>)
1. release <kbd>B</kbd> - release <kbd>Alt</kbd>

(There's something really satisfying about how that works, IMHO.)

## Trackball integration

The EM06 sends eight button bits to the dongle using the [arctopro-hub profile](plumbing.md#button-assignments). These actions carry through all six layers.

| Button | What I get |
| --- | --- |
| `M0` | Toggle precision pointer (⅛ speed) |
| `M1` / `M2` | Copy / paste, combo for a screenshot |
| `M3` | Drag scroll, hold or double-click to lock |
| `M4` | Right click |
| `M5` | Middle click or hold and roll trackball up/down zoom |
| `M6` | Left click |
| `M7` | Toggle MNUM |

### Precision and drag scroll

Press M0 once for one-eighth speed and again for normal speed. It switches on button down. Holding it or letting go makes no further change. Hold M3 and roll up or down to scroll vertically, left or right to scroll horizontally. Let go to return to ordinary movement. Small movements accumulate independently on each axis. Each 24 counts produces a quarter-detent, or 96 counts per full detent.

Double-click M3 with the ball still to lock scrolling. Each press must be shorter than 280 ms, with at most 300 ms from the first release to the second press. Click once to unlock. Pressing the other function clears the previous lock. M5 zoom takes priority while held and the lock resumes on release. Disconnecting clears the lock.

Avoid pressing M0 and M3 together, or M5 and M7 together. See [button tests](plumbing.md#button-assignments).

### Zoom

I quite like middle-clicking a tab to close it. I also quite like holding the middle button and rolling the ball to zoom. What I *don't* particularly want to do at the end of zooming a web page is close it.

When I press `M5`, the dongle waits before sending a middle click. While I hold it, rolling vertically zooms in or out. Each 96 counts of net vertical movement gives one zoom step, up to four per report. Ordinary pointer movement and scrolling are suppressed during the hold. The first zoom step holds Ctrl until I release M5 or use another key, button or encoder. The next zoom step takes Ctrl again.

Releasing the button gives a middle click only if the hold was strictly shorter than 280 ms and total travel across both axes was under 12 counts. So a little movement can cancel a click without producing a zoom step. A long stationary hold does nothing.

## Odds and ends

### Function keys

FUNC has <kbd>F1</kbd>–<kbd>F12</kbd> on the right, with <kbd>F1</kbd>–<kbd>F9</kbd> laid out like the numbers on NUM. On the left are the [status printouts](status.md) (`LT1`–`LT4`) and [EM06 unpair and pair](build.md#pairing-the-trackball) (`LB1` and `LB2`). `LL0` gives me <kbd>Ctrl</kbd>+<kbd>Enter</kbd> on Base and the thumb binding carries through.

### Cross-platform work

Where practical I change OS shortcuts so I can use the same layout on both machines. This usually means changing Ubuntu to match Windows. I have rather more say in how my home computer is configured than my work one.

### The bell

I wanted a quick test to make sure the keyboard is connected so I set combos `LU0`+`LU1` and `RU0`+`RU1` ring the bell on the OS. The macro toggles <kbd>Num Lock</kbd> twice. The sound depends on the computer’s lock-key accessibility settings. Individually those positions still give <kbd>Delete</kbd>, reset, <kbd>@</kbd> and <kbd>:</kbd> respectively.

The [original bell](https://github.com/smcateer/zmk-halcyon-config/commit/206a72bc5bcee6cdc964ecc845f18654e0282969) took a key on each of two layers. [Moving it to the upper thumbs](https://github.com/smcateer/zmk-halcyon-config/commit/e4b9172c12567c44553d1ebddad95560d1f5fbe4) means I can ring it with either hand from anywhere. And what use is <kbd>Num Lock</kbd> to a split keyboard user anyway?
