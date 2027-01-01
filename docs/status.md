# Status

I decided to put rotary encoders where the displays would otherwise go. I'm very happy with that decision. It does, however, present a minor difficulty when you want to know what's going on inside the keyboard.

As it happens, the keyboard has a perfectly good way of communicating with the computer. It can type.

These four printouts are the only way I have of looking at the live state of the devices in normal use. They've been extraordinarily useful for testing and troubleshooting, particularly when trying to get the EM06 to talk to the dongle.

1. Put the cursor somewhere you don't mind having a small essay typed (I suggest a blank text editor).
2. Release any modifiers. Tap <kbd>FUNC</kbd> (`LL1`) then `LT4` for batteries, `LT3` for firmware, `LT2` for the trackball or `LT1` for input performance.
3. If you've seen enough, start typing. A keypress interrupts a report. A button press the dongle sees will do the same. Moving the ball won't.

The battery, firmware and EM06 examples below are from an earlier build, shown with the current report headings.

## How much battery is left?

<kbd>FUNC</kbd> then `LT4` shows the last known reading for each device.

```text
BATTERY
LEFT   [##########--]  84%
RIGHT  [##########--]  80%
EM06   [#########---]  75%
```

A reading of `--%` means it's unavailable. See [battery monitoring](plumbing.md#battery-monitoring) for how the readings are obtained and refreshed.

## What did I just flash?

<kbd>FUNC</kbd> then `LT3` prints the build details.

```text
FIRMWARE
Branch: unified-input-layout
Commit: ee46b56
Built: 2026-12-28 16:06
```

That’s a real sample from my current branch at the time of writing. The build details identify the **dongle** firmware. They tell me nothing about [which build I last flashed on either half](https://github.com/smcateer/zmk-halcyon-config/issues/40). The build time is [Melbourne time](https://github.com/smcateer/zmk-halcyon-config/commit/9390d42a278bedaa8b1802c3345e4a7149996b30).

This started life as two bars showing the state of the coin cells. It turns out that when you're flashing several versions of the firmware in an afternoon it's also quite useful to be able to establish which one you're testing. I've separated the two reports so they're quick to read.

The branch name is the one it was built on. Merging it into main doesn't retrospectively change the text in my keyboard.

## What's the trackball doing?

Here's <kbd>FUNC</kbd> then `LT2` from the same build.

```text
EM06
Stage: ready
Bond: 1 Link: 1
Scan: 0 Match: 0 Conn: 2
HID: 3 Map: 166/166 Diff: -1 Valid: 1
Sub queued: 3/3
RX: 219 Mouse: 219 Key: 0 Other: 0 Len: 7
Error: none 0 Disc: 62
Peer auth: 0 Key size: 0
Sec: 2 Bonded: 0 Retry: 0
MTU: 247 Preflight: 8 Sub OK: 3
Res: 16/16
PnP: 1 Known map: 0
BAS: uuid ok 0 H: 0 Sub: 0 Pct: 90
Source: uuid Age: 21s
```

## Reading the diagnostics

I generally read the first couple of lines, skip down to `RX` and see whether the numbers change when I roll the ball and print it again.

| What I'm trying to establish | Where I look |
| --- | --- |
| Do we know one another? | `Bond` is a saved pairing. `Link` is a current connection. `Stage` tells me how far we've got. |
| Did we find it? | `Scan`, `Match` and `Conn` give me clues about scanning, matching and connection attempts. An existing bond can save us having to find it afresh. |
| Did we get through pairing? | `Sec` is the security level. `Bonded` counts pairing completions. On a reconnect I can quite happily have `Bond: 1`, `Bonded: 0` and zeroes for the fresh pairing fields. |
| Do we understand the reports? | `HID`, `Map`, `Diff`, `Valid`, `PnP` and `Known map`. See the two examples below. |
| Is anything coming in? | `Sub queued` counts subscription requests. `Sub OK` counts confirmations. I want three. `RX` counts reports, broken down by type. `Len` is the last report length. |
| How fine are the scroll steps? | `Res` is vertical/horizontal resolution. `1/1` is conventional scrolling and `16/16` gives me sixteenths in both directions. |
| How old is the battery reading? | `BAS`, `Source` and `Age`. Pressing `LT2` doesn't make the mouse take another reading. |

## What does broken look like?

### Connected but no movement

`Link: 1` on its own doesn't get me a working mouse. I'd look at `Stage`, check whether all three subscriptions have been acknowledged and then compare two reports with a good roll of the ball in between.

On the build above I went from `RX: 219 Mouse: 219` to `RX: 3708 Mouse: 3708`. If those numbers are going up, I can stop wondering whether the ball is sending anything. I still need to know whether the dongle is accepting the reports and passing the movement on.

### This one looks broken

```text
Stage: ready known map
Bond: 1 Link: 1
HID: 3 Map: 0/166 Diff: -1 Valid: 0
Error: map read att 5 Disc: 62
Sec: 2 Bonded: 1 Retry: 3
MTU: 247 Preflight: 8 Sub OK: 3
Res: 16/16
PnP: 1 Known map: 1
BAS: uuid ok 0 H: 0 Sub: 0 Pct: 30
```

This was a working mouse. The EM06 had refused to cough up a single byte of the map, but it had passed the other checks and we were using a copy I'd obtained via Linux. Hence `Valid: 0`, `Known map: 1` and that rather important word `ready`. There are [fairly specific conditions](plumbing.md#the-bluetooth-rabbit-hole) under which the firmware will do this.

Compare that with the full report above. `166/166`, `Diff: -1` and `Valid: 1` mean we read the lot and it matched. `Known map: 0` is good news in this case.

An error or disconnect code can hang around after recovery. Both examples have `Disc: 62`. I'd be quite reluctant to start unpairing things on the strength of that.

### Flat or missing battery readings

`BAS: uuid ok` means the fallback read worked. `H: 0 Sub: 0` means we didn't find a handle and aren't getting battery notifications. I still have a perfectly respectable 90% reading.

* `Pct: -1` or `--%` means I haven't got a usable reading.
* A confirmed 0% on the EM06 is an actual zero. The [retry logic](plumbing.md#battery-monitoring) gives the mouse a couple of opportunities to reconsider.
* `Source: uuid Age: 424s` means the last confirmed value was read by UUID just over seven minutes ago. It doesn't tell me the level was measured again when I pressed the key. The 21-second and 424-second samples above show the age increasing, but don't establish that the [scheduled 15-minute refresh](https://github.com/smcateer/zmk-halcyon-config/issues/41) works without a reconnect.

## How is input performing?

<kbd>FUNC</kbd> then `LT1` prints the queue and timing statistics accumulated since the dongle was booted. These were originally appended to the build and battery report. The following is a sample from the programmable-input experiment, shown in the new standalone format.

```text
PERFORMANCE
Q 1 Drop 0 USBerr 0 Free 1120
us n p50 p95 p99 max
ballQ 1788 32 62 62 62
splitQ 361 64 64 64 92
route 2082 31 31 31 31
edge 279 250 999 1832 1832
frame 1778 125 125 500 580
usb 2971 32 64 500 1008
usbWait 2971 32 32 500 977
usbTX 2971 999 1374 1374 1374
inputUSB 2045 999 1500 2000 2808
```

`Q` is peak queue depth, `Drop` counts failed admissions, `USBerr` counts USB submission failures and `Free` is unused system workqueue stack space in bytes. The columns are sample count, median, 95th and 99th percentiles and maximum, all times in microseconds. The [timing guide](unified.md#measuring-the-dongle) explains what each row measures. The timings overlap and don't include Bluetooth delivery to the dongle or host processing. Printing a report itself contributes USB samples to subsequent measurements.

## How the keyboard types

I started with [two battery bars](https://github.com/smcateer/zmk-halcyon-config/commit/e641a3cebdf5042b514080fc59d8912f44c8c3c2), then [added build details](https://github.com/smcateer/zmk-halcyon-config/commit/d1f4f3fa60dde450f3ed8a456a69454898f94abd). Trying to work out how far the trackball got through pairing led to [a second report](https://github.com/smcateer/zmk-halcyon-config/commit/65a2798c81055ca9f1982a94c830bd6aad9f644d). The [status refactor](https://github.com/smcateer/zmk-halcyon-config/commit/151bc1b3e564e316117bfe39fe7b844b10088097) separated taking a snapshot, formatting it and typing it.

The [four reports](../src/kyria_status.c) share a [typing engine](../src/kyria_text.c) set to 5 ms down and 5 ms up. `LT2` shows the source and age of the last confirmed EM06 battery sample. None of the status keys requests a fresh Bluetooth reading.

The formatter takes a snapshot and fills in the blanks. The typing code then has the fairly tedious job of turning that text into key presses and releases, including putting <kbd>Shift</kbd> down and getting it back up. This also means the character I get depends on the keyboard layout on the computer.

## A few things I've tried

On `9159ebf` I repeatedly pressed <kbd>FUNC</kbd> then `LT1`, switched between the two reports mid-print and interrupted with ordinary typing. Each new report started immediately. The text already typed stayed in the editor. A one-shot <kbd>H</kbd> interrupted the report and moving the mouse didn’t.

Spamming a status key produces quite a collection of partially typed reports. This is what I wanted. The alternative is to sit there waiting for the keyboard to finish everything I've asked it to type.

Run `python3 tests/status_test.py` for host tests with mock inputs. On the dongle, verify all four reports in a text editor. Check the bars for dropped characters, then interrupt during a bar with a letter and confirm it appears once with no stuck <kbd>Shift</kbd>. Repeat with a mouse click. Reconnect the EM06 and compare `LT2` source and age before and after the reconnect.

[Plumbing](plumbing.md) · [Flashing and pairing](build.md)
