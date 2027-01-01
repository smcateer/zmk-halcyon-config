# Programming the Kyria

The [C keymap](../config/keymap.c) covers 68 positions, both dials and three pointing inputs. Edit that file for assignments, [combos.c](../config/combos.c) for chords, [settings.h](../config/settings.h) for timing and [interactions.c](../config/interactions.c) for the code that runs when something happens. [Rotation outputs](../config/rotation.c) use ZMK keycodes and scroll units.

## Make a change

From the repository root on Linux with Python 3 and a C compiler, run

```sh
python3 scripts/generate_keymap.py
python3 scripts/generate_keymap.py --check
python3 tests/mode_keymap_test.py
python3 tests/unified_test.py
python3 tests/replay_test.py
git diff -- config
```

Commit both the sources and the generated `config/halcyon_kyria.keymap`. CI checks that they agree. The generator compiles and executes a small native C program, so only run it in a trusted checkout. If the physical geometry changes, run `python3 scripts/generate_layout.py` first. Update tests and diagrams for intentional layout changes. A new custom action will need its own legend if you want the drawing to explain it.

The same C initialisers are compiled twice. The [exporter](../scripts/export_map.c) emits ordinary ZMK bindings using the [template](../config/keymap.template). The [firmware](../config/input_routes.h) builds callback tables from the same addresses. This keeps the existing ZMK combo, hold-tap and layer machinery and preserves the saved Studio position numbers. Studio can change a ZMK binding. It cannot edit compiled callbacks or remove a physical override. Replay uses the compiled defaults.

## How lookup works

* An omitted address inherits Base. An empty Base position is disabled. Use `none()` to mask an inherited binding.
* `EL` and `ER` mean turns. `LD0` and `RD0` mean dial presses. `BALL`, `WHEEL` and `PAN` are independent inputs in one motion report.
* A held map overrides only the addresses for which it supplies callbacks. Higher priority wins. Equal priorities favour the most recently armed map. A hold survives a mode change. At most eight overrides can be armed at once. Physical holds beyond that limit are swallowed until release.
* `encoder_hold(B, apps)` uses the existing Studio encoder behaviour ID. ZMK arms the map on press. The first matching turn consumes the tap. Release ends the interaction, including Alt ownership. Changing the active layer does not select a different release behaviour.
* `tap_or_hold(mouse(MB3), drag_zoom)` arms immediately before ZMK processes positions. A qualifying tap forwards a position press and release at release time. Its fallback uses the then-active ZMK binding (see [action lifecycle](https://github.com/smcateer/zmk-halcyon-config/issues/39)). A cancelled physical hold never synthesises a tap. Choose this form for a new held map. The default timeout is the encoder term. Zoom sets its own term.
* A direct `action(fn)` on a position receives both edges, even if the layer or override changes. A direct action replaces the ZMK binding. Use `zmk(&some_behavior ...)` for an ordinary ZMK behaviour instead.

## Precision and drag scroll

```c
[M0] = toggle_map(precise),
[M3] = hold_lock(drag_scroll),
```

Both overlays claim `BALL`. M0 toggles the locked overlay on press. M3 arms its overlay immediately and checks for two short, unused taps on release. A locked map sits below held maps in lookup order. The exporter emits `&none` on Base because the resolver consumes these edges. Studio cannot change these compiled actions.

Adjust `KYRIA_PRECISION_DIVISOR`, `KYRIA_SCROLL_COUNTS_PER_QUARTER_TICK` and `KYRIA_DOUBLE_CLICK_MS` in [settings.h](../config/settings.h). Use positive divisors. The scroll callback emits quarter-detents. Each physical wheel count contributes two of these units. Each gesture gets fresh signed remainders for both axes.

## Callback contract

Callbacks are ordinary C functions on the system workqueue. Keep them short. Never sleep, wait for USB or retain pointers after return. The resolver owns the state. Its decision is applied after the callback returns.

| Handle | Meaning |
| --- | --- |
| `c->event` | Source, timestamp in ms and the edge, displacement or turn payload |
| `c->address`, `c->layer` | Address being resolved and active ZMK layer |
| `held(c, LT5)`, `held_for(c, LT5)` | Physical state including this edge and elapsed ms while down |
| `kyria_mode_snapshot()` | On-demand snapshot of persistent mode and excursion in firmware |
| `c->owner` | Active override or NULL. Scratch fields belong to that hold. A release callback should not assume the original override is still held. |
| `consume_tap(c)` | Suppress the owner's fallback. Turns and overridden key presses already do this. |
| `tap_key(c, code)` | Request one encoded ZMK key tap per input decision |
| `hold_key(c, code)` | Hold one key until the physical trigger releases or disconnects. A turn or movement needs an override owner. |
| `c->out->motion` | Set x, y, wheel, pan or zoom steps for this frame. Preserve other axes. |
| `c->out->mode` | Select a rotation output for this detent |

The two 64-entry queues share admission accounting and rescheduling. Split overflow releases held positions by source. EM06 overflow triggers a disconnect and resets the report epoch. Cross-device order is workqueue order. Physical and synthetic key durations are quantised once from tick differences. USB profiling uses fork hooks after successful endpoint acquisition. Disable detailed transfer profiling with `CONFIG_KYRIA_USB_PROFILE=n`. The basic report counters remain available.

## Test on the dongle

Save the previous working image. On an existing 68-position setup flash only **kyria-replay.uf2**. Close Studio. Run each command separately, check the interfaces, press Enter and tap LT3 when prompted. Keep the ball still during replay. A second LT3 aborts. Each run automatically detects the devices and creates a result file in `logs/` named `YYYYMMDDHHMMSS-type.jsonl` using the JSON specification.

```sh
sudo apt install python3-evdev python3-serial
sudo ./scripts/input_gaps.py --maps
sudo ./scripts/input_gaps.py --smoke
sudo ./scripts/input_gaps.py --timing
```

Expect 10 map cases, 10 original cases and 36 diagnostic cases. The timing suite is generated automatically on each invocation. Check actual hold durations when interpreting a failure. The old release-first path mistook the held key's own release for a second key, forcing a tap under the opposite-hand rule. The fork now handles self-release before recording positional triggers. The native regression runs the relevant fork code with a simulated scheduler. The hardware replay checks the full ZMK path.

After replay, flash **kyria-dongle.uf2** from the same build and repeat the [guided physical checks](hardware-tests.md#repeat-the-physical-load-test). Check Studio, both encoders, ordinary clicks and zoom. Reflash the saved dongle image if you need to roll back. No bond reset is required.
