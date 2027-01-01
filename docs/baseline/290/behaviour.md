# Build 290 behaviour inventory

[Migration plan](../../kyria-engine.md) · [Firmware and pins](README.md) · [All assignments](bindings.tsv) · [Frozen source](https://github.com/smcateer/zmk-halcyon-config/tree/b92847846601019bdbbf0db6fa8b62c9f0f0d35a)

This is the comparison reference for the engine migration. It describes the compiled defaults at `b928478`, with no saved Studio overrides. Keep this snapshot fixed when changing the candidate. Treat the behaviour below as the target except for the explicit corrections at the end. Host checks establish routing and code paths. Physical performance, host interpretation and radio behaviour require separate measurements in 0.3.

## Read the map

[bindings.tsv](bindings.tsv) contains one row per (map, address). Each map has 68 physical positions in matrix order, including the eight spare module inputs, followed by EL, ER, BALL, WHEEL and PAN. The last five have no ZMK position number. LD0 and RD0 are the presses on the dials. EL and ER are turns.

`effective_binding` gives the C assignment after Base fallback, before gestures. `zmk_position_binding` shows what the position would present to ZMK. For example, M0 has `&none` in ZMK and still toggles precision. M5 presents a middle click to ZMK only after a qualifying tap. The TSV preserves exact arguments, including the **hold, tap** order for `hml/hmr` and `phtl/phtr`, and **tap, override** for `encoder_hold`.

| Map | Direct | Inherited | Explicitly disabled | Unassigned | Main function |
|---|---:|---:|---:|---:|---|
| BASE | 62 | 0 | 0 | 11 | APTMAK, home-row modifiers, selectors and default pointing |
| MNUM | 12 | 31 | 30 | 0 | Mirrored digits for the left hand |
| NUM | 20 | 28 | 25 | 0 | Arithmetic, right-hand digits and zoom |
| FUNC | 25 | 28 | 20 | 0 | F1–F12, status and EM06 controls |
| NAV | 30 | 28 | 15 | 0 | Editing, movement and right dial navigation |
| SYM | 31 | 27 | 15 | 0 | Symbols, arithmetic and punctuation |

- An omitted Base address is silent. Elsewhere an omitted address inherits Base, including Base silence. `none()` explicitly blocks inheritance. An excursion over MNUM falls straight through to Base.
- All five other maps inherit LM0 (Tab), LB0 (Enter), the upper and lower thumbs, M0–M7 and all three pointing inputs. RB0 inherits GUI except on SYM, where it sends Ctrl+Right. MNUM also inherits LT0 (Esc / GUI+L), RT0 (Caps Word) and RM0 (minus).
- Base leaves RL0, RL1, LD1–LD4 and RD0–RD4 unassigned. LD0 sends GUI+Tab on Base only. Every other map disables both dial presses and all spare module positions.
- The resolver checks held overrides first, then the persistent gesture lock, then the effective map and Base. Overrides affect only claimed addresses. Higher priority wins, newest wins a tie. Build 290 has eight active interaction slots. A failed physical hold allocation consumes its paired release.

## Mode and excursion state

Use `(persistent mode, excursion)`, initially `(BASE, none)`. A selected excursion replaces any previous excursion. Its release cannot be undone by releasing an older selector for a different map.

| Input | Result |
|---|---|
| LL1, LL2, LL4, RL4 | Select FUNC, NUM, NAV, SYM respectively on press. While held, keep the selection through repeated actions. |
| Release a used selector | Return to the persistent mode. |
| Release an unused selector | Leave a one-shot excursion for the next qualifying action. It expires 1,000 ms after release, including after a long unused hold. |
| LT0 in NUM, FUNC, NAV or SYM | Toggle that persistent mode against BASE and clear the excursion. |
| M7 | Toggle MNUM against BASE and clear the excursion. |
| LU1 alone | Return to BASE, clear the excursion and send the K_CANCEL tap used to stop Caps Word. This does not explicitly clear the separate M0/M3 lock. |

Keycode downs consume excursions, including modifier downs. Encoder actions with an output, zoom steps, status and pairing explicitly consume them. Bare motion, ordinary mouse clicks, M0 and M3 do not issue that consumption request. While a selector is held, consumption marks it used. A released one-shot ends immediately on consumption. ZMK remembers the active layer mask at position down for release. An M5 tap supplies both position edges at release time.

**Comparison trace.** Tap M7, LB4, LL4, RM3, LB4, M7. Expect MNUM digit 1, NAV Down, MNUM digit 1 and a return to BASE. In MNUM, tapping LL2 then LT1 must give no V or MNUM digit. NUM disables LT1.

## Keys and chords

- **Home row.** LM1–LM4 tap R/S/T/H and RM1–RM4 tap O/I/A/N. Both sides hold left GUI/Alt/Ctrl/Shift in that order. Base home-row bindings force a tap when the previous qualifying tap or non-modifier key-down was less than 500 ms earlier. At 500 ms that suppression ends. Positional `phtl/phtr` bindings have no 500 ms suppression.
- **Balanced hold-taps.** With no interruption or prior-idle suppression, release before 280 ms taps and release at or after 280 ms holds. Another key going down alone does not decide a hold. Completing an eligible opposite-hand key first can select the hold early. The positional rule samples the first other qualifying release, excluding self-release. A disallowed position forces a tap. Opposite-hand T/M/B rows, thumbs and dial press qualify. Mouse buttons, spare modules and rotation are outside the trigger lists. Preserve deferred event order.
- **Other positional keys.** Examples include LT0 on Base, calculator / Alt+F4 on MNUM LT5 and NUM RT5, arithmetic and digit modifiers, and NAV LB2/LB3 for Ctrl+C/V on tap or Ctrl+Shift+C/V on hold.
- **Shift and punctuation.** Base LB1 and RB1 are lazy sticky left Shift, ignore modifier-only presses, release quickly on the next qualifying key and expire after 1,000 ms unused. Holding permits multiple capitals. Base RB2 gives dot or question mark and RB3 gives comma or exclamation under Shift. Check actual sticky Shift plus punctuation separately from physically held Shift.
- **Caps Word.** Base RT0 toggles it. Letters receive Shift. Digits, modifiers, underscore, Backspace and Delete can continue the word. Space terminates it. SYM RM0 types ampersand, C and dot using 30 ms taps and 60 ms waits.
- **Chords.** On all maps, LU0+LU1 or RU0+RU1 within the 50 ms window replaces both individual actions with two Num Lock taps (40 ms tap, 100 ms wait). M1+M2 within 100 ms yields one Print Screen instead of copy and paste. Either order works. At the timeout the candidate is expired. Measure host timing separately from the configured windows. Audible feedback depends on the OS.

## Encoders

| Map and dial | No override, CW / CCW | Held address and CW / CCW | Unused short tap |
|---|---|---|---|
| BASE EL | GUI+Ctrl+Right / Left | LT5 holds Alt and taps Tab / Shift+Tab | B |
| BASE EL | Same | LT4 sends Ctrl+Tab / Ctrl+Shift+Tab | P |
| BASE ER | Scroll down / up | RT5 scrolls right / left | J |
| BASE ER | Same | RT4 scrolls down / up at 5× | L |
| NAV ER | Right / Left | RT5 sends Down / Up | Silent |
| NAV ER | Same | RT4 sends Page Down / Page Up | Home |

All other default turns are disabled. A held override survives a map change and affects its own dial only. For EL, tabs outrank apps. For ER the descending priority is pages, vertical arrows, horizontal scroll, fast scroll. Only the selected override consumes its tap. Release unused before 250 ms to tap, otherwise abandon. Turning the matching dial still works after 250 ms. The first app-switch detent acquires Alt and release returns it. App switching invokes each Tab synchronously. Other dial taps use the 40 ms queue setting. The reference scroll command magnitude is 50, fast 250, in ZMK scroll units.

## EM06

The adapter reads the button byte low bit first as M6, M4, M5, M2, M1, M0, M3, M7. Apply changed edges before processing motion in the same report. Preserve signed residuals across small steps and reversals, with independent axes. Each new gesture starts with fresh movement residuals.

| Input | Expected result |
|---|---|
| BALL, WHEEL, PAN | Ordinary X/Y pass through. A native wheel or pan count contributes half a detent. |
| M0 | Toggle ⅛-speed pointer on each press. Release does nothing. Replaces an M3 lock. |
| M1, M2 | Copy or paste once per press. The two shortcuts and screenshot use 30 ms taps with zero wait. |
| M3 | Claim BALL immediately, clear precision and scroll by X and −Y. Each 24 counts yields ¼ detent. Release restores ordinary movement unless locked. |
| M4, M6 | Right and left button respectively. Preserve down/up for dragging. |
| M5 | Defer middle click. While held, suppress pointer, wheel and pan. Use the zoom rules below. |
| M7 | Toggle MNUM. No modifier report is required from the trackball. |

**M3 lock.** Two unused taps each shorter than 280 ms, with a gap of 0–300 ms inclusive from release to press, lock on the second release. Ball movement cancels a pending tap even below a scroll step. A different position press clears the pending tap. A press on a locked M3 unlocks and consumes its release. A held M5 overrides locked scrolling or precision, then the lock resumes. EM06 disconnect clears the lock and pending tap.

**M5 zoom.** An uncancelled release clicks only below both 280 ms and 12 counts of cumulative absolute X plus absolute Y. Reversals still count towards click suppression. Zoom uses net −Y, 96 counts per full step, capped at four steps per report. Excess full steps beyond the cap are discarded. A stationary long hold sends nothing.

Acquire a separate left Ctrl claim at the first step and keep it across reversals. End it before any non-motion event, including release, turn or disconnect. A later step may reacquire it even while a key remains down. Preserve a physically held Ctrl. Failed initial Ctrl submission suppresses that step. NUM LT3/LT4 zoom out/in use individual Ctrl+wheel chords. The host negotiates 1–16 HID units per detent. At 16 an M3 step sends four units and a native wheel count sends eight. At 1, accumulate fractions until a whole tick is available.

**Comparison trace.** Toggle M0, hold M5, roll −96 then +96 vertically, press and release LT1, roll −96, release M5 and move (16, 8). Expect Ctrl down, +1, −1, Ctrl up, V down/up, Ctrl down, +1, Ctrl up, then (2, 1). This is the build 290 reversal case in [maps.json](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/routines/maps.json).

## Services and recovery

| FUNC address | Action | Check |
|---|---|---|
| LT1 | Performance | Queue peak, drops, USB errors, free system workqueue stack bytes and timing histograms. Record ballQ, splitQ, route, edge, frame, usb, usbWait, usbTX and inputUSB separately. |
| LT2 | EM06 diagnostics | Connection, HID map, report counters and battery diagnostics. Confirm the counter changes after motion. |
| LT3 | Firmware | Dongle branch, commit and build time. The halves have their own images. |
| LT4 | Batteries | Left, right and EM06. The triggering split source identifies the left half. Preserve unavailable and stale-reading handling. |
| LB1 / LB2 | Unpair / pair EM06 | Verify dispatch with mocks. A normal reconnect needs neither command. Keep live bond changes out of baseline replay. |

- Status types into the focused application with existing modifiers masked, using 5 ms down and 5 ms wait. Interrupt on a position press, including a consumed gesture button. Release any synthetic key and clear masking. Ball motion or rotation alone does not cancel typing.
- After both halves connect, reconnect the bonded EM06. Battery refresh is 15 minutes with 5 s and 30 s retries. A suspect zero needs confirmation by a read. Preserve the last confirmed sample during retries. Check idle after 30 s and the configured two-hour deep sleep where enabled. Test each half with a keypress. Encoder wake is unconfirmed.
- Split and EM06 each have a 64-entry queue. Disconnect invalidates stale events and schedules release of delivered inputs. Split overflow invalidates both split backlogs. EM06 reset clears gesture locks and output fractions. A cancelled M5 must never click. See D1 for the encoder exception.
- The normal reference uses Studio. Compare compiled defaults without overrides. The replay build uses USB serial instead. In an armed session a neutral LT3 press enables replay. Another press, other physical key/button input or a turn aborts. Loss of USB or a heartbeat gap over 750 ms stops a running case. Check cleanup and return to Base. Injected cases bypass wireless transport and raw HID decoding.

## Intentional corrections

These are reproducible reference defects. Record any additional differences separately. For source edits use a disposable checkout of `b928478`, starting each case clean.

| ID | Reproducer | Build 290 result | Required candidate result |
|---|---|---|---|
| D1 | Press LT5 at 0 ms, arm its Base encoder binding, deliver a cancelled release at 55 ms without turning. Compare an ordinary release, cancellation at 250 ms and cancellation after EL turns at 20 ms. | The 55 ms cancellation and ordinary release both emit B down/up. At 250 ms cancellation is silent. After a turn the release handler releases Alt. | Suppress B on cancellation at any time. Preserve the short ordinary tap and release any owned Alt exactly once. |
| D2 | Move NAV `action(arrows)` from ER to EL and disable ER. Run `python3 scripts/render_kyria.py` before and after. Compare `diagrams/halcyon_kyria.yaml`. | Drawing data stays identical. The native keymap check also passes because rotation is resolved in C. | Show NAV arrows on EL only. A stale diagram must fail verification. |
| D3 | Exchange the M0 and M3 assignments in Base. Repeat D2's rendering comparison. | Drawing data stays identical. The mapping test catches the swap independently. | Precision and drag-scroll labels follow their assigned addresses. |
| D4 | Replace NAV ER's `action(arrows)` with `action(scroll_vertical)`, leaving the former callback defined. Run `python3 tests/replay_test.py`. | Host compilation fails on unused `arrows` with `-Werror=unused-function`. | Removing the last binding must allow compilation with warnings enabled. Behaviour assertions should still flag changed output until deliberately updated. |

**Hardware limits.** Hold M0 then M3, or M5 then M7, in either order. The EM06 can withhold a press. The engine can only respond to reports it receives. Test simultaneous synthetic edges separately. Do not invent missing input. Earlier failures at exactly 280 ms predate the self-release fix. Verify 279/280/281 ms on build 290 before using hardware timings as comparison evidence.

## Verification record · 2027-01-01

1. Compared [keymap.c](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/config/keymap.c) with [layout.json](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/config/layout.json) and the [ZMK keymap](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/config/halcyon_kyria.keymap). Checked all 408 position cells for exact native binding and transparency. The remaining 30 entries cover rotations and motion.
2. A temporary host probe compiled the actual dispatcher with recording sinks. From neutral, every map forwarded 65 positions and intercepted M0, M3 and M5. Checked both dial defaults and a simultaneous (7, −8, 1, −1) frame on each map. The frame yielded (7, −8, 2, −2) in internal quarter-detent units. Forwarding includes silent positions. This check does not execute all downstream ZMK behaviours.
3. For D1 the probe connected the dispatcher to the actual [encoder press and release callbacks](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/src/behavior_kyria_encoder_mode.c) with a stub ZMK position sink. D2–D4 were reproduced in disposable source copies. No radio disconnect was induced.
4. Ran the [host regression commands](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/.github/workflows/em06-test.yml) against the unchanged reference, including the keymap consistency check, gesture and mode tests, hold boundary, queue and USB hooks. All passed. Replay compiled and compared 104 plans on the host. Device results belong to 0.3.

### Source guide

- [Mode transitions](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/src/kyria_modes.c), [consumption](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/src/behavior_kyria_mode.c), [settings](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/config/settings.h), [macros and hold policies](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/config/keymap.template) and [combos](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/config/combos.c).
- [Resolver](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/src/kyria_input.h), [gestures](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/config/interactions.c), [rotation outputs](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/config/rotation.c), [zoom](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/src/kyria_chord.h) and [status](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/docs/status.md).
- Pinned ZMK [hold-taps](https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/behaviors/behavior_hold_tap.c), [combo deadlines](https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/combo.c), [sticky defaults](https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/dts/behaviors/sticky_key.dtsi) and [Caps Word](https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/dts/behaviors/caps_word.dtsi).
