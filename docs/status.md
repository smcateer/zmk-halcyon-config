# Status

These printouts are the only way I have to see the devices’ live state on this setup. They’re particularly useful for testing and troubleshooting. When I’ve just flashed something, my first question is usually whether I’m actually running the thing I think I am.

Open a blank text editor, release any modifiers, tap FUNC (LL1) and then LT1 or LT2. The dongle types into whatever has focus. **Press any keyboard key to interrupt it.** A button press seen by the dongle also interrupts it. Moving the ball doesn’t.

## LT1 — firmware and batteries

```text
KYRIA
Branch: kyria-status-refactor
Commit: 9159ebf
Built: 2026-12-26 12:03
Battery:
LEFT   [##########--]  86%
RIGHT  [#########---]  75%
EM06   [###########-]  90%
```

That’s a real sample from the status branch. The build details identify the **dongle** firmware. They tell me nothing about which build I last flashed on either half. The build time is [Melbourne time](https://github.com/smcateer/zmk-halcyon-config/commit/9390d42a278bedaa8b1802c3345e4a7149996b30).

## LT2 — EM06

```text
EM06 STATUS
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

Start with `Stage` and `Link`. Move the ball, print again and compare `RX` and `Mouse`. If those counts are climbing, the dongle is receiving reports. In this sample the whole 166-byte live map matched. `Known map: 0` means the [fallback](trackball.md#bluetooth-hid-host) wasn’t needed.

`Bond` records whether there’s a stored bond. `Bonded` counts completed pairing events, so a reconnect can show `Bond: 1` and `Bonded: 0` together. Peer pairing fields can also be zero on a reconnect.

- `ready known map`, `Valid: 0` and ATT 5 together are expected when the captured report profile fallback is active. They do not mean the live descriptor was verified.
- `Sub OK: 3` means the three HID subscriptions were confirmed. `Sub queued` counts successful subscription requests rather than CCC acknowledgements.
- `Res` gives the effective vertical/horizontal resolution multipliers. `16/16` was observed on the test host. `1/1` is conventional scrolling.
- `BAS: uuid ok` means the Read By UUID fallback succeeded. `H: 0 Sub: 0` means no characteristic handle was discovered and notifications were not subscribed. `Pct: -1` means unavailable, and a valid zero means empty. The build/battery status prints unavailable as `--%`.
- Error and disconnect fields can retain earlier failures after recovery. Pairing requests reset the connection counters.

## Battery readings

The Battery Service (0x180f) and Battery Level characteristic (0x2a19) are optional. The host attempts discovery and a handle read, then Read By UUID if necessary. It subscribes when the characteristic is discovered and supports notifications. The test device returned 30% via UUID read without a discovered handle. The dongle rereads the battery 15 minutes after a confirmed sample, using the handle when available and falling back to a UUID read. A fresh notification also updates the cache. Disconnecting cancels scheduled reads and clears the cache.

After a zero or failed read, the dongle retries after 5 seconds and again 30 seconds later. During confirmation LT1 keeps the previous value, or shows `--%` if none exists. Three zero samples confirm an empty battery. Repeated notifications alone cannot confirm zero. If the attempts end without a confirmed sample, the reading becomes unavailable until the next refresh. LT2 shows the source and age in seconds of the last confirmed sample, or `none` and `--` when unavailable. Battery errors do not prevent HID readiness or delete bonds.

## From two bars to two reports

I started with [two battery bars](https://github.com/smcateer/zmk-halcyon-config/commit/e641a3cebdf5042b514080fc59d8912f44c8c3c2), then [added build details](https://github.com/smcateer/zmk-halcyon-config/commit/d1f4f3fa60dde450f3ed8a456a69454898f94abd). Trying to work out how far the trackball got through pairing led to [a second report](https://github.com/smcateer/zmk-halcyon-config/commit/65a2798c81055ca9f1982a94c830bd6aad9f644d). The [status refactor](https://github.com/smcateer/zmk-halcyon-config/commit/151bc1b3e564e316117bfe39fe7b844b10088097) separated taking a snapshot, formatting it and typing it.

The [two templates](../src/kyria_status.c) share a [typing engine](../src/kyria_text.c) set to 5 ms down and 5 ms up. LT2 shows the source and age of the last confirmed EM06 battery sample. Neither status key requests a fresh Bluetooth reading.

## Testing

On `9159ebf` I repeatedly pressed FUNC then LT1, switched between the two reports mid-print and interrupted with ordinary typing. Each new report started immediately. The text already typed stayed in the editor. A one-shot H interrupted the report and moving the mouse didn’t.

Run `python3 tests/status_test.py` for host tests with mock inputs. On the dongle, verify both reports in a text editor. Check the bars for dropped characters, then interrupt during a bar with a letter and confirm it appears once with no stuck Shift. Repeat with a mouse click. Reconnect the EM06 and compare LT2 source and age before and after the 15-minute refresh.

I’d particularly like to see the age drop after the scheduled refresh without a reconnect. The 21-second and 424-second samples show the age increasing. Neither demonstrates a 15-minute refresh.
