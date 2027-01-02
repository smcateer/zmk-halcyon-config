# Kyria and ZMK interface register

[Migration plan](kyria-engine.md#phase-1--prove-the-zmk-boundary) · [Reference measurements](baseline/290/README.md#evidence-for-0c) · 2 January 2027

The dongle takes ownership of a split sample when it returns `true` from the BLE hook. From there the adapter owes two things besides the input itself. It must tell ZMK about activity and it must undo any outstanding outputs if the source disappears. The diagnostic image should prove both before we replace the resolver.

## Reading the register

Each row names the current caller and source, the contract at the pinned revision, what can go wrong and a check. **API** means declared in a platform header. It makes no promise about future revisions. **Private** means we depend on implementation details, data layout or listener order. **Fork** identifies a local extension. **Patch** identifies a build-time source edit. A reference to a host test means it covers part of that row. Device checks remain open under 1B–1D.

| Pin | Applies to |
|---|---|
| K · [b928478](https://github.com/smcateer/zmk-halcyon-config/tree/b92847846601019bdbbf0db6fa8b62c9f0f0d35a) | All local callers below. [Build matrix](../build.yaml), [CMake](../CMakeLists.txt) and [West manifest](../config/west.yml). |
| Z · [460d01e][fork] | Every ZMK symbol and implementation below, including fork hooks. Links point to the unpatched source. |
| H · [89de50c](https://github.com/splitkb/zmk-halcyon-module/tree/89de50cb69abbf8ddab84b72687e2aa4975d6076) | Halcyon board, shields, sensor configuration and devicetree labels. |
| E · [10ba6d0](https://github.com/zmkfirmware/zephyr/tree/10ba6d0cb38bc3d258775d27982f707599320085) | Zephyr kernel, input, Bluetooth and settings APIs. [Complete pins](baseline/290/west-pins.tsv). |

## Input and time · 1B

| Caller → source | Contract and failure | Regression check |
|---|---|---|
| [Layout checks](../src/layout_check.c) → H and Z [matrix][matrix] · API and private DT labels | Preserve the 68-entry transform, physical layout and keymap length within the 128-bit split bitmap. Positions include unused slots and M0–M7. EL and ER are sensors. Equal lengths alone cannot detect a permutation. | Run `layout_test.py`. Inspect generated DTS with Studio off. Enumerate all 68 addresses, mark unpopulated ones and compare fitted controls against [layout.json](../config/layout.json) on unchanged halves. |
| Z [BLE central][split] → [split adapter](../src/kyria_split.c) · fork | Weak `zmk_split_ble_input(source, event)` runs on changed position bits, sensor notifications and slot release. Copy the borrowed payload before returning. True suppresses ordinary delivery. True on NULL suppresses stock synthetic releases. False falls through. Battery stays on the stock path. A missing override can silently restore stock routing. | Check the linked symbol is strong. Trace one down/up and one turn per side exactly once. Disconnect one side with keys held on both, cancel only its delivered presses, reject stale queued samples and reconnect into the reused slot. Verify battery updates continue. |
| [Split worker](../src/kyria_split.c) and [mouse worker](../src/em06_input.c) → E workqueue, spinlock and message queue APIs | Two independent 64-entry queues. One sample per worker turn, resubmit if more. Split overflow discards backlog and schedules cancellation for all split sources. A disconnect advances only its source epoch. Mouse submission failure makes the host reset its own queue, advance the epoch and schedule releases. Losing a release can strand a modifier. | `unified_test.py` plus forced overflow of each queue with the other active. Check drop counts, cleanup before fresh input and no stale frame or phantom tap. Include [known LT5 cancellation D1](baseline/290/behaviour.md#intentional-corrections). |
| [Edge clock](../src/kyria_time.h) and [replay](../src/kyria_replay.c) → E uptime and delayable work APIs | Capture arrival ticks before queueing. Edge time in ms is floored press time plus floored elapsed duration. Flooring endpoints separately changes boundary decisions. Work scheduling time can lag logical time. Independent queues supply no global tie order. | `edge_clock_test.c` and `hold_boundary.py`. Replay 249/250/251 and 279/280/281 ms under load. Record arrival, processing and actual output separately. Specify coincident deadline and source ordering in the engine phase. |
| [Encoder action](../src/behavior_kyria_encoder_action.c) → Z [sensor rotation][rotation] and [keymap][keymap] · private | The split worker raises a one-channel sensor event. The driver uses a private behaviour header and reads triggers by sensor and layer. With val1 zero, val2 is signed ticks, including replay. Otherwise accumulate degrees and millionths, carry whole degrees, divide by integer `360 / triggers_per_rotation` and retain signed residue. A replay-only test misses conversion faults. | Inspect each actual sensor index, channel and nonzero trigger configuration. Trace raw values and signed counts for single clicks, rapid reversal, partial opposite turns, multiple detents and interleaved dials. Prevent duplicate processing and residual motion crossing a disconnect. |
| [Mouse host](../src/em06_host.c) → E GATT callbacks → [decoder](../src/em06_report.h) and [adapter](../src/em06_adapter.h) · API and private report format | Filter global connection callbacks. Copy the notification with timestamp and epoch. Mouse bits low to high are M6, M4, M5, M2, M1, M0, M3, M7. Dispatch changed buttons before one signed X/Y/wheel/pan frame. Ignore undecodable payloads. Reset cancels held buttons and clears the lock. | `em06_report_test.c`, `em06_mapping_test.py`, then inject both button transitions and four nonzero axes in one report. Disconnect during zoom, reconnect and verify neutral state without changing the profile. |
| [Dispatch](../src/kyria_input.c), split sensor and [motion output](../src/kyria_output.c) → Z [activity][activity] · private listener wiring | Z listens for position and sensor events. With pointing enabled it also registers an E input callback and submits activity work. Direct HID output alone bypasses this path. The public state getter does not refresh the private activity clock. | From idle test key, consumed key, turn, mouse button and motion independently. Observe the state and renewed idle deadline, including a control producing no HID. Prove one activity path without invoking personal bindings. If unavailable, document the missing hook before adding one. |

## Output · 1C

| Caller → source | Contract and failure | Regression check |
|---|---|---|
| [Dispatch](../src/kyria_input.c), [mode behaviour](../src/behavior_kyria_mode.c) and encoder action → Z [keymap][keymap], [hold-tap][hold] and [behaviour queue][queue] · API, private ordering and fork tap helper | Today position events enter the binding pipeline. Layer index and ID can differ. Encoder key taps use `zmk_behavior_queue_tap`, mouse actions invoke bindings directly. Queue admission can fail and queued releases can outlive cancellation. These are reference dependencies to retire. | Run `mode_keymap_test.py`, `encoder_test.c` and `hold_boundary.py`. For 1.2 use inert static bindings where required. A captured input alone must emit nothing. A commanded output must appear once without a second resolver. |
| [Key output](../src/kyria_input.c) and [text](../src/kyria_text.c) → Z [HID listener][listener], [HID API][hidapi] and [state][hid] · API and private semantics | Encoded key events enter the listener. It pre-releases repeated non-modifiers. Keyboard and consumer usages have distinct pages. Modified consumer presses may require a keyboard report first. Direct HID mutation still requires the matching endpoint send. | Capture keyboard, consumer and modified consumer down/up. Claim the same usage twice and release in both orders. Verify no early up, stuck key or missing final report. Exercise report capacity and unsupported pages. |
| [Zoom](../src/behavior_kyria_zoom.c), [chord](../src/kyria_chord.h) and text → Z [HID state][hid] · API and private ownership | Explicit modifier **indices** and mouse buttons have reference counts. Implicit modifiers and the explicit-modifier mask are each shared state. Releasing one implicit chord can strip another. Zoom takes one explicit left Ctrl reference (index 0), sends keyboard before wheel and unwinds on keyboard failure. It saves and restores the mouse body. Wheel send errors currently go unchecked. | Hold real Ctrl across M5, reverse, type V, resume and release in both orders. Repeat with overlapping Ctrl+A and Shift+B, two owners of a mouse button and an injected send error. Check ownership after each release. Reject the wheel if Ctrl submission fails. |
| [Motion output](../src/kyria_output.c) → E `input_report_rel` and Z [input listener][point] · API and private framing | Synchronous pointing input emits nonzero X, Y, wheel, horizontal wheel in order with sync only on the last. The listener sends the accumulated mouse report. Stale relative fields can repeat on a button change. The current emitter ignores return values. | Observe one composite report, no movement on a following click and correct held buttons across motion. Exercise negative axes and zero frames. Check failure cleanup independently of successful submission. |
| [Scroll patch](../patches/zmk/apply_scroll_resolution.py) and [axis scaling](../include/zmk/kyria_scroll.h) → Z [listener][point], [profiles][profiles], [USB HID][usbH] and [USB state][usb] · patch | Vertical and horizontal feature values 0–15 mean 1–16 counts per detent. Default zero, return the mouse report ID, reset USB profile on reset/disconnect. Scale EM06 quarter units once, other sources use divisor one. Signed remainders reset on multiplier, endpoint index or epoch change. Zoom already sends full detents. | Apply patch twice. Check GET/SET for independent axes at 0 and 15. Four quarter units yield one detent at either resolution. Reverse partial motion, switch endpoint and reconnect mid-remainder. Verify no leakage or double scaling. |
| Zoom, replay and prospective output adapter → Z [endpoints][endpoints] · API and private transition order | On an instance change Z clears report bodies and attempts keyboard and consumer sends **before** switching and raising `zmk_endpoint_changed`. That path sends no neutral mouse report. Clearing bodies leaves separate ownership counts intact. Same-endpoint USB reset need not produce a change event. | Observe selection and USB state separately. Switch or unplug with Ctrl, key and mouse button down. Check old endpoint where reachable, neutral first state on recovery, balanced counts and a fresh press/release. Include transport unavailable and suspended USB. |
| [Metrics](../src/kyria_metrics.c) → Z [USB HID][usbH] and [USB status][usb] · fork and private linker wrappers | Keyboard and mouse send wrappers count submission errors. Consumer sends bypass those wrappers. Configured USB waits up to 30 ms for a semaphore. `zmk_hid_tx_start` precedes write, failure cancels, IN-ready completes. Reset/disconnect calls `zmk_usb_hid_abort_pending`. Suspend requests wake. Successful return alone does not establish delivery. | Run `usb_hooks.py`. Inspect strong hook symbols and both linker wraps. Force timeout, rejected write, reset before completion and next successful send. Check no stale completion attribution, duplicate token or blocked output. Measure consumer delivery independently. |

## Services, settings and recovery · 1D

| Caller → source | Contract and failure | Regression check |
|---|---|---|
| [Mouse pairing controls](../src/behavior_mouse_host_pair.c) → [host](../src/em06_host.c), E Bluetooth and settings APIs | Boot reconnect uses `mouse_host/addr` and the existing Bluetooth keys. Both explicit pair and unpair forget the current mouse. Pair starts discovery, unpair pauses it. Saving the address can fail independently of a live connection. | Keep forget-on-boot disabled. With mocks, test address save failure, wrong-peer callbacks and both commands. On Steve’s setup only test normal reconnect, profile retention and both halves after power cycling. Never use pair as a reconnect shortcut. |
| [Build options](../build.yaml) → Z [legacy HID option][kconfig] and E [keys.c](https://github.com/zmkfirmware/zephyr/blob/10ba6d0cb38bc3d258775d27982f707599320085/subsys/bluetooth/host/keys.c) · fork and patch | Legacy external HID pairing changes the compiled Bluetooth key layout. [Guarded replacement](../patches/zephyr/apply_bond_compat.py) preserves existing secure connection records. A layout mismatch can leave working devices unable to reconnect after reboot. Unexpected source must stop the build. | `bond_compat_test.py` covers storage with both ABI alignments. Compare the generated configuration with the reference. Cold boot, reconnect and roll back without clearing settings or reflashing either half. |
| [Layout migration](../src/layout_migration.c) → E settings and Z [main][main] · API and private storage schema | With keymap storage enabled, APPLICATION priority 99 runs before ordinary settings load. It copies old bindings, deletes old entries and writes `kyria_layout/em06_positions_v2` last. Studio can be dropped. Bluetooth and endpoint settings still need ordinary settings load. | `layout_migration_test.py`. Check diagnostic configuration and link map for absence of migration when storage is disabled. Leave existing overrides untouched. Check selected transport, bonds and rollback after a cold start. |
| [Status](../src/behavior_kyria_status.c) → [formatter](../src/kyria_status.c), Z [split battery][battery] and E [mouse BAS client](../src/em06_battery.c) · API and local cache | CMake supplies revision and time. Preserve the originating source through service dispatch. LT4 identifies the left slot, the other is right. Split zero means unavailable. EM06 can confirm zero. Invalid source or truncated text must not start typing. | `status_test.py`. Check both slot orders, absent battery, stale mouse reading and confirmed zero. Verify build ID, performance, EM06 and battery independently. |
| [Status typing](../src/kyria_text.c) → E delayed work and Z [position events][position] · API and private listener order | Text masks explicit modifiers and schedules key edges. A position press interrupts. Ignored presses have a separate dispatch check. A consumed input can bypass both. Cancel before handling the interrupting press, release any active synthetic key and clear the mask. Motion alone is not a press. | Interrupt mid-key and between keys with a letter, consumed modifier and mouse button. Hold real Shift throughout. Verify no trailing text, swallowed input, stuck key or lost Shift. Test endpoint loss during typing. |
| [Replay](../src/kyria_replay.c) → E chosen UART, Z [endpoint][endpoints], sensor and layer state · API and private DT choice | The replay build uses `zmk_studio_rpc_uart` with Studio disabled. Require neutral Base, USB and physical LT3 authorisation. Physical interruption, serial loss, heartbeat timeout over 750 ms or loss of USB selection must stop injection and cancel owned positions. Deferred binding work can still finish. | `replay_test.py`. Inspect chosen UART separately from Studio. Abort a held chord by physical input, timeout and USB loss. Verify Base, neutral output and no late taps. Do not expose replay on the daily image. |
| [Timeout configuration](../config/halcyon_kyria.conf) → Z [activity worker][activity] and E PM · API and private policy | Idle is configured at 30 s and sleep at two hours. Effective sleep depends on role, compiled options and connection state. The powered dongle and two halves can behave differently. | Inspect each image’s generated configuration. Check idle while only the other half is active, then wake each half independently. Record first delivered key, reconnect delay, encoder response and mouse recovery. Compare with rollback under the same conditions. |

## Checks on 2 January 2027

- Ran all 17 command steps from [host CI](../.github/workflows/em06-test.yml) against the unchanged reference firmware source at `ba344bc`. Both fork-dependent tests used a disposable checkout of Z **after** applying the scroll patch. All passed, including 32,768 clock phases, replay aborts, USB timeout, failed write and reset recovery.
- Applied each patch twice in disposable trees. The scroll patch changed exactly the four registered Z files. The bond patch accepted E blob `6740d43b1cd084f0069772485eef4e0159923f95` and produced the checked-in replacement. Both refused deliberate source drift. The scroll guard left the other three files untouched on rejection.
- These checks establish the register and host evidence for 1A. See the diagnostic build below for linked symbols. See the device results below for input, output and rollback evidence. The [baseline](baseline/290/README.md#evidence-for-0c) used the original resolver.

## Diagnostic dongle · Phase 1.2

### First device run

Use the [build 299 firmware archive](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53227219049/artifacts/18436227368). Extract both `kyria-diagnostic.uf2` and `kyria-dongle.uf2` before starting. Only flash the USB dongle. Keep the halves, settings, bonds and EM06 profile unchanged.

**Arrange an independent keyboard or mouse first.** This image deliberately leaves the Kyria and EM06 unable to type or move the desktop pointer. Keep the file manager open for rollback. Close Studio. Use the latest [runner](../scripts/diagnostic.py) on this branch. It needs the same Ubuntu packages as replay, `python3-evdev` and `python3-serial`.

1. Double-tap dongle reset and copy `kyria-diagnostic.uf2` to the bootloader volume. Run the following from the repository root. You can also start it up to three minutes before flashing.

   ```sh
   sudo python3 scripts/diagnostic.py
   ```

2. Check for `KYRIA-DIAG 1 6cafb96 68 4`. Tap and release each prompted position. No Enter between prompts. The [address diagram](../config/halcyon_kyria.keymap) shows the 50 keyboard positions, two dial presses and eight mouse buttons. LD1–LD4 and RD1–RD4 are the eight unpopulated module positions. A prompt advances on the matching release or times out after 12 seconds.
3. Turn each dial one detent clockwise then anticlockwise when asked. Roll the ball diagonally, then leave everything still. The runner checks for unexpected HID output during capture. It separately requests a fixed F13 tap, Mute tap and middle click with X, Y, wheel and pan. The runner grabs the dongle’s event devices so these should stay out of applications.
4. Keep the resulting `logs/*-diagnostic.jsonl` even on failure. If the script stalls, stop it from the independent keyboard. Double-tap reset and copy `kyria-dongle.uf2` back. If needed use the [archived rollback](baseline/290/README.md#restore-the-normal-dongle). Check typing from each half, both dials and the pointer. Report any missing first input or reconnect issue with the log.

A clean run has all 65 prompts, no unexpected host events, no lost or pending trace samples, balanced USB presses/releases and one composite motion report. Review the raw detents, source identities, queue and USB counters too. It does not prove every fault path, modifier overlap, idle/wake or replay recovery in 1.3.

### Build and link evidence · 2 January 2027

[Build 299](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53227219049) passed for both halves and all three dongle images at [6cafb96](https://github.com/smcateer/zmk-halcyon-config/commit/6cafb96465c7517db1092e19448124d674ad136a). Use [runner 58f9f25](https://github.com/smcateer/zmk-halcyon-config/commit/58f9f25e6be63dc115e959a89524292d742ceba2) or its equivalent on this branch. That change affects Linux capture and tests only. Build 298 linked but the verification step looked for zephyr.elf. The corrected check uses the configured binary name, zmk.elf.

- The [diagnostic job](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53227219049/job/164831667501) linked 285256 B flash and 89232 B RAM. The generated DTS contains one layer with 68 `&none` entries, the shared 6 × 14 transform and physical layout, and four shield sensor phandles at 20 triggers per revolution. EL and ER use indices 0 and 1. Indices 2 and 3 are the soldered alternatives. No sensor bindings were needed. This is the tested static configuration. We have not tried removing the entire keymap node.
- The effective configuration enables synchronous input, USB CDC, smooth scrolling, both split slots, split battery fetching, the BLE mouse host, legacy external HID pairing and Bluetooth settings. Studio, keymap storage, replay, personal encoder and typed status behaviours are off. The Studio-named snippet supplies only the serial transport here. The system workqueue has 3072 B of stack. Idle is 30 s. Deep sleep is disabled on this dongle, so the configured two-hour value must be checked separately on the halves.
- [CMake](../CMakeLists.txt) selects [diagnostic dispatch](../src/kyria_diagnostic.c) instead of the personal resolver and output drivers. Split and EM06 workers retain their separate queues. Real edges enter the inert layer for activity. Sensor samples retain raw values and signed counts. Motion reports notify the global activity callback without selecting the mouse HID listener. Only the explicit USB probe requests host actions.
- The [ELF check](../tests/diagnostic_link.py) verified strong text symbols at the following addresses. It also rejects selected personal symbols and conflicting build options. These addresses belong to build 299 only.

| Symbol | Address |
|---|---|
| `zmk_split_ble_input` | 0x2bff8 |
| `zmk_hid_tx_start` | 0x2c37c |
| `zmk_hid_tx_cancel` | 0x2c3bc |
| `zmk_hid_tx_complete` | 0x2c3e0 |
| `zmk_usb_hid_abort_pending` | 0x315f8 |
| `__wrap_zmk_usb_hid_send_keyboard_report` | 0x2c340 |
| `__wrap_zmk_usb_hid_send_mouse_report` | 0x2c34c |

Verified the [firmware ZIP](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53227219049/artifacts/18436227368) against the Actions SHA-256 digest and checked UF2 framing and block numbers for all five images. Both dongles below contain `6cafb96`. Only the diagnostic of the two contains the diagnostic greeting and probe command.

| File | SHA-256 |
|---|---|
| firmware.zip | `a9cd7d2d3077dbe45f176e1b7cf6851b7b507ae2dad04ee10dee055ad565fcc1` |
| kyria-diagnostic.uf2 | `5699bac54a18dfc161d92af10a8e0be3b456101e1adf64c6258cfc03096353e4` |
| kyria-dongle.uf2 | `29a1e2370d81ec59b07deac294e2e226b9fe3850b1a8f196ec44192e0ff19215` |

**Host evidence.** [Host CI 120](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53227218754) and [runner CI 121](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53227538980) passed. Locally, `python3 tests/input_gaps_test.py` passed 19 tests with the updated runner. A simulated run completed all 65 prompts and detected a missing pan event in a negative control. See the first device results below.

### First device results · 2 January 2027

Steve’s `20270102121944-diagnostic.jsonl` identifies build 299 (`6cafb96`, 68 positions and four sensor slots). All 65 physical prompts passed. No firmware change or repeat run is needed for the reported USB failure.

- **1B.** The 50 keys, two dial presses and eight EM06 buttons each produced exactly one press and release in the requested order. The left half supplied 26 pairs on source 0, the right 26 on source 1 and EM06 eight on source 255. The eight spare positions are accounted for above. No cancellations or unexpected host events appeared.
- **Dials and ball.** Recomputed signed turns from 16 raw samples at 18 degrees per click. Each dial produced +1 then −1 with no remainder. The first left turn included small changes of direction but produced one click. A single ball sample contained X +5 and Y −9.
- **1C, basic output.** F13, Mute and middle click each went down and up once. Middle down, X +12, Y −9, wheel +7/120 and pan −7/120 of a detent shared one Linux report. The runner reads separate Linux devices in batches, so list order across devices does not establish USB transmission order.
- **False failure.** The dongle returned `PROBE 0`. Linux defines `KEY_MIN_INTERESTING` as `KEY_MUTE` (113) in `linux/input-event-codes.h`. The original log uses the first name on both edges. [Input capture](../scripts/input_capture.py) now normalises the alias. Rechecking the recorded events with that conversion passed the original comparison. All 17 host workflow commands passed, including 20 input tests covering both alias orders and single names.
- **1D, observations.** EM06 reported ready at 65%, with both split batteries readable. Peak queue depth was one, with zero drops, USB errors, lost samples or pending samples. The system workqueue reported 2192 B free. Both activity snapshots were active. This run did not exercise an idle transition.

## Modifier and recovery run

**2 January 2027 · 4/4 passed.** This is the second device run for 1.3. Skip the original 65 prompts. The [build 303 firmware ZIP](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53252864282/artifacts/18446488817) contains the diagnostic and normal dongle images. Extract both first. Have an independent mouse or keyboard available because the diagnostic still suppresses ordinary typing and pointing.

From a checkout of this repository, start the [runner](https://github.com/smcateer/zmk-halcyon-config/blob/afc99a16d5ad2cd1753148e8657d892b2bd242e1/scripts/diagnostic.py) before flashing. For another run in the same worktree just repeat the Python command.

```sh
git fetch origin kyria-engine &&
git worktree add --detach ../kyria-recovery afc99a16d5ad2cd1753148e8657d892b2bd242e1 &&
cd ../kyria-recovery &&
sudo python3 scripts/diagnostic.py --recovery
```

Flash only the dongle with `kyria-diagnostic.uf2`. Expect `KYRIA-DIAG 1 e263653 68 4`. Leave the dongle plugged in and controls untouched. The runner takes exclusive access to the dongle’s Linux input devices. It saves `logs/*-recovery.jsonl` even on failure. After it finishes, restore `kyria-dongle.uf2` from the same ZIP. Keep the log and report whether both halves, dials and EM06 worked again without changing settings, pairing or flashing the halves.

### What the four cases prove

A represents a control holding Ctrl. B holds Ctrl and Shift together. The dongle taps F13 to show which modifiers are still held after one control releases. Each case ends with another F13 tap that must have no modifiers.

| Command | Required Linux observations | Increase in USB errors |
|---|---|---:|
| FIRST | A releases first. Ctrl and Shift stay down during F13. Shift then Ctrl release. | 0 |
| LAST | B releases first. Shift releases before F13 and Ctrl remains down until afterwards. | 0 |
| FAIL | With Ctrl, F13 and middle down, reject the keyboard release once. Retry neutral keyboard and mouse reports. Both must release, then a fresh middle click and F13 tap must work. | 1 |
| LOSS | With the same controls held, make USB unavailable to ZMK, verify it selects no output, release all claims, restore USB and send neutral reports. Require the same clean follow-up events as FAIL. | 0 |

Require a zero command result, no new queue drops and no held Linux inputs after each case. Check order within each device. The keyboard and mouse can arrive in separate batches. The single expected USB error is cumulative and should still be visible after LOSS.

### Scope and checks

- Only the diagnostic links the two new test hooks. [FAIL and LOSS](../src/kyria_diagnostic.c) run on the serial thread. FAIL rejects a write at `hid_int_ep_write` so the fork must release the USB transfer lock. LOSS changes the readiness response for the real ZMK endpoint listener while the serial connection and power remain live. Neither changes the stored transport preference. The tests decline to start with an active Bluetooth computer profile or a non-USB output.
- LOSS tests a change of selected output in a running dongle. It does not simulate a bus controller reset, suspend, a switch to a Bluetooth computer or physical power loss. Check physical recovery and idle/wake separately for 1D.
- [Build 303](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53252864282) at `e263653` passed for all five images. The [diagnostic job](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53252864282/job/164914017768) used 286276 B flash and 89240 B RAM. It verified all nine strong symbols, including the USB readiness and write hooks. SHA-256 of the downloaded ZIP matched Actions. UF2 block checks passed for all five images. Only the diagnostic included the four command strings.
- All 17 [runner workflow commands](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53253161734) passed. A desktop simulation compiled the new diagnostic functions with the pinned modifier, button, key and endpoint code and a simulated USB device. The runner accepted 8, 8, 10 and 10 Linux changes respectively. The 23 input tests include negative cases for premature release, missing events and incorrect error counts. Hardware results follow.

### Recovery results and rollback

Steve’s `20270102171125-recovery.jsonl` identifies build 303 (`e263653`). Rechecked all 36 changes across 32 Linux reports against the four expected sequences. Every case returned zero, ended with a plain F13 tap and left no keys or buttons held.

| Case | Observed on the device | New USB errors |
|---|---|---:|
| FIRST | Ctrl and Shift remained down through the first F13 tap. Shift and then Ctrl released. | 0 |
| LAST | Shift released first. Ctrl remained down through the first F13 tap and then released. | 0 |
| FAIL | The deliberate rejection was counted once. Ctrl, F13 and middle released and both fresh inputs worked. | 1 |
| LOSS | ZMK selected no output and returned to USB while powered. Ctrl, F13 and middle released and both fresh inputs worked. | 0 |

Queue drops stayed at zero. Together with build 299’s consumer and fractional scroll checks, this satisfies 1C.

**1D evidence.** Both split battery values were available by the end of the run. The EM06 was still connecting at the final snapshot. Steve confirmed that both halves, both dials and the EM06 worked after restoring the normal dongle firmware without re-pairing. That confirms rollback and retained pairing. All five snapshots showed active state, so idle, sleep and wake still need separate observations.

## Linux suspend and resume

**Deferred pending recurrence · 2 January 2027.** Steve reports that after waking Linux, neither half nor the EM06 works until the dongle is reset. The affected firmware revision, USB power continuity and state of the radio connections during the failure are unknown. The earlier LOSS case exercised output selection with the USB bus running.

[USB state][usb] cancels pending transfers on bus reset and disconnect. Suspend and resume can preserve the configured state. [USB HID][usbH] serialises reports with a single semaphore. A missing completion can therefore block the keyboard, consumer and pointer paths together. Each wait times out after 30 ms. Timing out does not recover the semaphore.

A temporary desktop harness used the pinned status callback and send path with the mock USB primitives from [usb_hooks.py](../tests/usb_hooks.py). With completion delivered, resume worked. With one completion deliberately withheld across suspend and resume, USB reported ready but all 100 subsequent submissions returned `-EAGAIN` before writing. Delivering the delayed completion restored writes. A separate reset and configuration also restored writes. This establishes a possible failure mode only. Do not force the semaphore open while an earlier transfer might still complete.

### Longer sleep test

Steve thinks the failure occurs only after deeper PC sleep. Duration and the Linux sleep state are independent observations. A selected mode in `/sys/power/mem_sleep` is not proof that Linux entered it. Check the kernel entry and exit messages when available.

Use [build 308 firmware](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53260304748/artifacts/18450777014) with the [Linux recorder](../scripts/suspend.py). Extract the replay and normal dongle images first. Flash **kyria-replay.uf2** on the dongle only. This image uses the ordinary bindings with Studio disabled. Leave both halves and the mouse profile alone. Close Studio and other serial tools.

```sh
git fetch origin kyria-engine &&
git worktree add --detach ../kyria-sleep-recheck FETCH_HEAD &&
cd ../kyria-sleep-recheck &&
sudo python3 scripts/suspend.py
```

1. Wait for `Ready (fe7bdb0)`. Use the usual sleep routine that triggers the problem. The script waits for one system sleep of at least a second. It does not suspend the PC or change settings.
2. Wake the PC independently. Try each half and roll the ball immediately, then again after about 20 seconds. Leave the dongle connected for at least 70 seconds before resetting it, even if the desktop is locked.
3. Retain `logs/*-suspend.jsonl` even on failure. Record what worked immediately, recovered later or needed a reset. Restore **kyria-dongle.uf2** afterwards. For a comparison run from the same worktree, repeat just the Python command with the replay image installed.

The recorder closes the serial port before sleep. It detects sleep from the difference between Linux boot and monotonic clocks. On resume it records USB device identity, runtime power state and interface changes. It counts Linux key/button presses and relative events without recording individual keys or coordinates. It does not grab the devices. It asks for dongle snapshots after approximately 10, 20, 40 and 60 seconds and records failures if the serial connection is missing. Opening an input device or the serial port can itself affect runtime power management. Compare any spontaneous recovery time with those observations. A separate input grab such as keyd may hide events from this process.

### How to review the sleep log

- Compare the boot label and uptime before comparing cumulative counters. A new label suggests a dongle reboot. A new Linux device number alone only shows that USB was enumerated again. If serial fails, retain the host evidence and leave internal state unknown.
- Inspect `suspend`, `resume`, `reset`, `detach` and `config` changes alongside Linux kernel events. Distinguish the USB controller’s state from ZMK’s `ready` and `selected` flags.
- Compare `slot0` and `slot1` with `splitWork`, and `mouseRx` with `mouseWork`. Slots follow connection order. Check disconnect counters, battery readings and drops. These are input and work counts, not one-to-one output totals.
- A transfer pending across sleep, increasing `ageMs`, rising `again` errors and no new starts or completions despite ongoing input would support the blocked transfer hypothesis. A count of `-EAGAIN` alone is ambiguous. The USB class may also reject a write. Do not infer missing acknowledgements from ordinary gaps between inputs.
- Require an observed long sleep and successful input from both halves and EM06 without a manual reset before considering recovery verified. One short successful run does not resolve an intermittent longer-sleep failure.

### Build 308 evidence · 2 January 2027

[Build 308](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53260304748) passed at `fe7bdb0`. The [replay job](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53260304748/job/164937671469) linked 329656 B flash and 128144 B RAM. Only replay wraps Zephyr’s `usb_enable` to count controller callbacks and forwards the original callback unchanged. The read-only `WAKE` command works only when replay is idle. It never starts injection, extends a replay heartbeat or releases a pending transfer.

Both [left](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53260304748/job/164937671507) and [right](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53260304748/job/164937671541) jobs configured idle at 30 seconds and sleep at two hours, prevented while USB-powered. The [normal dongle](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53260304748/job/164937671508) and replay dongle have 30-second idle and no ZMK deep sleep. These are build settings. The installed half revisions are unconfirmed.

Verified the ZIP digest against Actions and all five UF2 block sequences. Only replay contained the `WAKE1` response. [Host tests](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53260706224) exercised pending transfers across suspend/resume, counter wrap, callback forwarding and reset, malformed replies, Linux sleep timing, filtered kernel messages, missing USB interfaces and serial reconnection.

### Suspend result and deferral

On 2 January 2027, `20270102175130-suspend.jsonl` recorded 71.92 seconds asleep on build 308. The kernel confirmed `s2idle` entry and exit. The dongle kept its boot identifier, uptime advanced from 232515 to 485204 ms and Linux still saw bus 1 device 10. Suspend and resume each advanced once. No new reset, detach, configuration, busy transfer at suspend/resume or radio disconnect was recorded.

At +10 s the dongle was idle. At +20 s it was active and both split counters had advanced. By +60 s each had gained six events, EM06 reception and processing had each gained 175, and USB starts and completions both went from 2925 to 3112. No pending transfers, USB errors or queue drops appeared. Split battery readings changed from 87/79 to 85/62 by connection slot. EM06 stayed at 65%, so refresh of that reading remains unproven.

Steve reported no recurrence. The original recorder tried `/dev/eventN` after resume and logged file lookup errors. Disregard its Linux event totals. The corrected recorder uses `/dev/input/eventN` and retains `/dev/ttyACM*` for serial. The dongle and kernel evidence above is independent of those totals.

Steve also needed to reset the dongle after a PC reboot. No trace covers that incident. Revisit host recovery only if the symptom returns. No firmware fix was made. Independent sleep and wake of the battery-powered halves remains a separate check.

### Replay interruption check

Use the [build 308 ZIP](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53260304748/artifacts/18450777014). Load only `kyria-replay.uf2` on the dongle if it is not already installed. Close serial tools, use Base and leave the ball still. From the repository with the updated runner run `sudo python3 scripts/input_gaps.py --interrupt`. Confirm the interfaces with Enter. The runner captures the keyboard and pointer exclusively.

1. Tap LT3 (F) to start. The runner holds M6 and stops contacting the dongle. Wait for the prompt, then tap LT1 (V).
2. Tap LT3 to start the second hold. Tap LT3 again **when prompted** to cancel it. At the typing prompt tap LT1 again.

Keep `logs/*-interrupt.jsonl` and restore `kyria-dongle.uf2` from the same ZIP. The runner always requests STOP on exit. If a button remains held, reset the dongle.

Each round must abort after only the first planned event, before the scheduled 12-second release. Linux must see exactly one left-button press and release before STOP, then one V press and release with no extra events for 600 ms. The automatic round checks a 700–1100 ms hold around the 750 ms timeout. The manual round keeps contacting the dongle. Check unchanged boot, drops and errors, ready USB and no pending transfer. This covers missing contact and physical interruption while USB stays connected. Actual cable removal is outside this test.

### Replay interruption results

On 2 January 2027, `20270102180513-interrupt.jsonl` confirmed both rounds on replay build 308 (`fe7bdb0`) with runner `85f7512`. Both reported `5 1` (aborted after the first planned event). Linux saw exactly M6 down, M6 up, V down and V up in each round. The automatic hold lasted 755.3 ms against the 750 ms timeout. The 3750 ms manual hold includes the time taken to tap LT3.

The boot identifier stayed constant. USB remained ready and selected at both snapshots. Starts and completions advanced together from 207 to 215 with no errors, pending transfers or drops. EM06 read 60% twice. The earlier 65% reading came from a different dongle boot, so refresh during a session remains open.

## Independent half sleep and wake

**1D · prepared 2 January 2027.** [Build 313](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53264487163) at `865448e` passed. The [left](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53264487163/job/164950783700) and [right](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53264487163/job/164950783738) builds both enable sleep after 7,200,000 ms on battery and idle after 30,000 ms. Installed half revisions remain unknown. Keep them unchanged. The [replay image](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53264487163/job/164950783641) adds the low 32 bits of the last confirmed EM06 sample time in milliseconds to `WAKE`. Only that image contained the new field. Verified the ZIP digest (`4da3d4d9513955cb3533f14bbb8a5830635b41f0df1d5c2d5e8be7787ce134d2`) and all five UF2 block sequences.

### Hardware run

Allow about 2 hours 10 minutes plus prompts. Leave the laptop open, plugged in and awake, both halves on battery, EM06 on the dongle and the keyboard in Base. Close serial tools. From the [313 ZIP](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53264487163/artifacts/18451689178), flash only `kyria-replay.uf2` on the dongle. Keep `kyria-dongle.uf2` for afterwards. Reuse the previous test directory. From inside `kyria-interrupt` run

```sh
git fetch origin kyria-engine &&
git switch --detach f338d7435c0bb2979439bc320ac940490a505951 &&
sudo systemd-inhibit --what=sleep:idle --mode=block python3 scripts/half_sleep.py
```

The temporary sleep block ends when the command exits. The [runner](../scripts/half_sleep.py) sends only read-only status requests. It briefly takes exclusive control of the Kyria and EM06 during guided actions. Use the laptop keyboard for Enter, unlocking and Ctrl+C. During long waits the EM06 and laptop can be used normally. Leave both Kyria halves untouched except on cue.

1. Follow prompts for the ball, both dials and taps. These check the Linux outputs and identify which half owns which connection.
2. At about 10 minutes, confirm with laptop Enter and tap RT2 (Y) when prompted. This delays sleep on the right while the left continues resting. Note the two return times printed by the runner.
3. Be back for each disconnect at about 2 hours and 2 hours 10 minutes. Confirm with laptop Enter within five minutes. Wait for the WAKE prompt before the single tap. Retry only if asked. The runner also checks the dial and ball. It checks the left half while the right sleeps. Typing on the right while the left sleeps would restart its two-hour wait, so the first round checks continuity of the right connection only.
4. Save `logs/*-halves.jsonl` even on an early stop. Restore the normal dongle image from 313 and confirm both halves, dials and EM06 work without re-pairing.

### Review criteria

- Check each resting half for no input and exactly one disconnect around its own two-hour deadline, with the other connection retained. The dongle observes a released connection and subsequent input. It cannot read a half’s internal power state. The snapshot activity field belongs to the dongle.
- Require the first LT1 (V) and RT2 (Y) wake taps to arrive with matching releases, followed by the expected clockwise dial actions and working mouse movement. A successful retry still counts as a missed first tap. `cue_ms` measures from the printed prompt to the first Linux input observed, including human reaction time. It is an upper bound on delivery time for a tap made after the cue. Exact Bluetooth reconnection time is unavailable.
- Check for an unchanged dongle boot, no PC sleep, no new USB errors or drops and an advancing `mouseSampleMs` across valid samples on the same EM06 connection. The [battery policy](../src/em06_battery_policy.h) schedules reads every 15 minutes after success. A fresh reading can have the same percentage.
- Review partial evidence separately if a half sleeps early, never disconnects or changes connection unexpectedly. Record the installed firmware if known. Keep PC suspend diagnosis deferred.

All 17 local host workflow commands passed with the patched pinned ZMK checkout, including 32 Python runner tests. The simulated stagger covered reversed connection order, both timed disconnects and unchanged battery percentage. Separate checks cover early or missing disconnect, extra input, battery timestamp wrap and reconnect. Hardware results pending.

## When a pin changes

Use a fresh checkout for each configuration because CMake patches dependency sources in place. Compare the resolved pins, the three BLE hook call sites, sensor units and indexing, activity subscriptions, HID counters, endpoint clear order and USB reset paths with this register. Review any changed patch target before updating its guard. Repeat the host workflow, build the diagnostic image and repeat the affected device checks. Keep the old image available until rollback passes.

For the two fork tests, the following commands run from the configuration repository with `ZMK_APP` pointing to the disposable fork’s `app` directory.

```sh
export ZMK_APP
test "$(git -C "$ZMK_APP" rev-parse HEAD)" = 460d01e78f340e7d1b73d2ef9ba4e87607a80c0d &&
python3 patches/zmk/apply_scroll_resolution.py "$ZMK_APP" &&
python3 tests/hold_boundary.py &&
python3 tests/usb_hooks.py
```

[fork]: https://github.com/smcateer/zmk/tree/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app
[matrix]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/include/zmk/matrix.h
[split]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/split/bluetooth/central.c
[rotation]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/behaviors/behavior_sensor_rotate_common.c
[keymap]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/keymap.c
[activity]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/activity.c
[hold]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/behaviors/behavior_hold_tap.c
[queue]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/behavior_queue.c
[listener]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/hid_listener.c
[hidapi]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/include/zmk/hid.h
[hid]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/hid.c
[point]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/pointing/input_listener.c
[profiles]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/pointing/resolution_multipliers.c
[usbH]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/usb_hid.c
[usb]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/usb.c
[endpoints]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/endpoints.c
[kconfig]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/Kconfig
[main]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/main.c
[battery]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src/split/central.c
[position]: https://github.com/smcateer/zmk/blob/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/include/zmk/events/position_state_changed.h
