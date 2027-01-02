# Kyria engine migration

**Working branch** · `kyria-engine`  
**Reference** · [build 290](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53119275243) at [b928478](https://github.com/smcateer/zmk-halcyon-config/commit/b92847846601019bdbbf0db6fa8b62c9f0f0d35a) on `em06-eight-buttons`  
**Decision** · One portable C engine owns personal behaviour. Keep ZMK and Zephyr as the platform. Drop Studio completely.

## Where we're up to

**Phase 1 · testing.** 1A–1C are accepted. [All four recovery cases passed](kyria-interfaces.md#recovery-results-and-rollback). Both halves, both dials and the EM06 worked again after restoring the normal firmware without re-pairing. Only 1D remains open.

**Next task · 1.3** Review Steve’s [build 313 half sleep and wake test](kyria-interfaces.md#independent-half-sleep-and-wake) from `*-halves.jsonl` and confirm normal operation after rollback. If absent, the guided run is pending. Keep the [intermittent PC wake and reboot issue](kyria-interfaces.md#suspend-result-and-deferral) deferred unless it recurs.

**Open item** · The tag is recoverable from the repository bundle. Publishing it to GitHub's tag list still requires authenticated Git push access. This does not block 1.3.

## How to resume work

1. Read this document on the latest `kyria-engine` branch. Check the actual branch tip, working tree, recent commits and linked evidence for work since the last update. The numbered phase sections are authoritative. Flag any discrepancy with the summary.
2. For a **status question**, report the current phase, what has been demonstrated, open criteria, blockers and the smallest useful next task. Leave the repository unchanged.
3. For an **implementation request**, take the agreed task or the next unfinished item. Keep changes reviewable and work on this branch unless directed otherwise. Preserve unrelated edits. If hardware is needed, give the exact image, test sequence and expected observations.
4. At the end of a work session, update the relevant phase and the summary above together. Record the date, change, evidence, remaining uncertainty and next task. Use a tested commit, CI link, command and result, or identified hardware run. Keep the history below brief.
5. Tick criteria only with evidence. Keep untested hardware claims open. Reopen a phase if later evidence invalidates it. If a task is blocked, record the dependency and continue independent work.

| Status | Meaning |
|---|---|
| sketched | Scope and desired outcome are known. Design choices remain open. |
| planned | Tasks, dependencies and verification are defined. Work can start when prerequisites are met. |
| implementing | Work is underway. Record which parts exist and which remain. |
| testing | Implementation is complete for this phase. Verification or fixes remain. |
| accepted | Every acceptance criterion has supporting evidence and all required verification has passed. |

A blocker is a note alongside the status. Use exactly one of the five statuses in each phase. Keep the next task specific enough to start without the original conversation.

## Architecture to preserve

The personal configuration should answer “what does this input do?” in one place. The same physical addresses cover 68 positions, including M0–M7, plus EL, ER, BALL, WHEEL and PAN. Preserve the current halves, Bluetooth bonds and EM06 profile. Target dongle-only deployment.

| Owner | Responsibilities |
|---|---|
| ZMK and Zephyr | Scanning, debounce, encoder sensing, split transport, BLE stack, settings and bonds, power, HID reports, endpoints and transmission |
| Platform adapters | Split reception, EM06 host and decoding, sensor conversion, timestamps, activity, scheduling, battery, status, pairing, instrumentation and output translation |
| Portable engine | Bindings, modes, excursions, timers, combos, gestures, cancellation, modifier and output ownership |
| Personal configuration | Assignments, overrides, custom actions, thresholds and geometry |
| Tools | Replay, diagnostics and diagrams derived from the same configuration |

### Four interfaces

- **Input.** Preserve source, address, timestamp and cancellation. Use press, release, rotate, motion and disconnect events. Retain signed detents and simultaneous X, Y, wheel and pan in one frame. Keep independent split and EM06 queues and their recovery policies.
- **Time.** Let the engine process events, advance logical time and report its next deadline. Zephyr schedules the wake-up. Desktop tests use a simulated clock. Define ordering at coincident deadlines and across sources. No blocking waits in the resolver.
- **Output.** The engine requests logical keys, buttons, motion, scroll and modifier claims. One adapter translates these to ZMK HID operations. Specify units, ordering, error reporting and recovery. Preserve the familiar keycode vocabulary through a narrow mapping.
- **Services.** Request status, battery, performance, EM06 diagnostics, pairing and unpairing through a small platform interface. Keep platform types out of the engine.

Only platform-facing code may depend on ZMK, Zephyr or devicetree. Keep the engine compilable with a desktop C compiler. No permanent bridge between two personal behaviour engines. A minimal static ZMK keymap is acceptable where required for integration.

## Phase 0 — Preserve the reference

**Status** · accepted

**Next** · Retain the physical outliers for the repeat runs in 5B.

### Tasks

1. **0.1** Preserve the reference images and build metadata. Pin the exact source and dependencies, identify the rollback tag and verify it points at the reference. Record how to restore the normal dongle without clearing settings.
2. **0.2** Inventory assignments, gestures, service actions, timings and known defects from the [reference layout](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/docs/layout.md), [programming guide](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/docs/programming.md) and actual code. Distinguish intended behaviour from accidents.
3. **0.3** Establish repeatable reference runs using the [hardware tests](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/docs/hardware-tests.md). Capture report order, latency distributions, movement rate, queue drops, USB errors, flash, RAM and stack headroom. Record which image and commit produced each result.

### Acceptance criteria

- [x] **0A** Reference tag, exact revision, dependency pins, durable firmware location, checksums and rollback procedure are recorded.
- [x] **0B** A behaviour inventory covers all six maps and services. Each known divergence has a concrete input sequence and intended result.
- [x] **0C** Baseline reports and size measurements are reproducible and tied to the correct builds. Missing measurements are identified and filled.

**0A evidence · 2027-01-01.** The [rollback manifest](baseline/290/README.md) records the original ZIP, four image checksums, 57 West pins, container digest, flash and RAM by job, and restoration steps. Verified the Actions digest, ZIP integrity, UF2 block numbering and both checksum lists. Restored the bundled tag in a separate clone without tags and verified it resolved to `b92847846601019bdbbf0db6fa8b62c9f0f0d35a`. The connector has no tag creation operation and Git push lacked credentials. Remote tag publication remains open. No device was flashed.

**0B evidence · 2027-01-01.** [Inventory and comparison cases](baseline/290/behaviour.md) and [438 assignment records](baseline/290/bindings.tsv) cover six maps, services, timings and cancellation. Checked all 408 position bindings against the ZMK keymap and all six maps in a host routing probe. Reference host regressions passed. [D1–D4](baseline/290/behaviour.md#intentional-corrections) record the reproduced LT5 cancellation, NAV and M0/M3 diagram drift and unused callback failures. No firmware changed or hardware was flashed.

**0C evidence · 2027-01-02.** [Six reports and performance measurements](baseline/290/README.md#evidence-for-0c) cover 140/140 replay cases on 290 and 10/10 guided steps on 295. Only documentation changed between revisions. Both builds reported zero drops and USB errors. Free system workqueue stack was 1216 B and 952 B respectively. Repeat click-and-T movement (104.13 Hz against 125.03 Hz alone) and the encoder maximum gap (135.036 ms) in 5B. Keep build 289 results separate.

**0.3 preparation · 2027-01-01.** Verified the archived ZIP and all four extracted images with `sha256sum -c`. At `b928478`, all six `scripts/input_gaps.py` routines passed `--check`. The host tests passed (`python3 tests/input_gaps_test.py`, 17 tests, and `python3 tests/replay_test.py`, 104 plans plus scheduler and cancellation checks). Linked flash and RAM are in the [manifest](baseline/290/README.md#provenance). Device measurements followed on 2 January.

## Phase 1 — Prove the ZMK boundary

**Status** · testing

**Next** · 1.3, [review the hardware run](kyria-interfaces.md#review-criteria) for independent sleep and wake, both first taps, dials, continued EM06 operation and fresh battery samples. Keep 1D open pending evidence.

### Tasks

1. **1.1** Create an interface register. For each dependency record its source, caller, contract, public API versus private API or fork hook, failure behaviour, version pin and regression test. Start with [west.yml](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/config/west.yml), [CMake integration](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/CMakeLists.txt) and [the fork](https://github.com/smcateer/zmk/tree/460d01e78f340e7d1b73d2ef9ba4e87607a80c0d/app/src).
2. **1.2** Build a minimal diagnostic dongle with Studio disabled and no personal ZMK bindings. Determine which static keymap, transform and sensor declarations are required. Exercise input capture and controlled output independently.
3. **1.3** Test both halves, both encoders, EM06, HID output, power and recovery on hardware. Record the working boundary and rollback result before replacing the behaviour engine.

### Acceptance criteria

- [x] **1A** The register covers split interception, sensor conversion, activity events, HID and modifier semantics, endpoint changes, scroll resolution, USB timing hooks, bond compatibility, status interruption and settings. Changes to pinned internals have explicit checks.
- [x] **1B** A minimal image builds without Studio. Every address is accounted for, including unpopulated positions. All fitted controls produce the expected events, signed reversals and simultaneous axes.
- [x] **1C** Keyboard, consumer, mouse button, movement and fractional scroll reports reach the host. Verify overlapping modifiers, endpoint recovery and failure cleanup.
- [ ] **1D** Existing halves and EM06 reconnect with their bonds. Activity, idle, sleep, wake, battery, replay, diagnostics and rollback work on hardware.

**1A evidence · 2027-01-02.** The [interface register](kyria-interfaces.md) traces callers to pinned APIs, private implementation details, fork hooks and source patches. All 17 host workflow commands passed, including the fork tests against patched ZMK. Both patch guards accepted reapplication and refused altered source. Check activity for consumed inputs and explicit ownership cleanup across endpoint changes on hardware.

**1.2 evidence · 2027-01-02.** [Build 299](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53227219049) at `6cafb96` passed. The [effective configuration and linked symbols](kyria-interfaces.md#build-and-link-evidence--2-january-2027) confirm one inert 68-position layer, four sensor slots, no personal bindings and no Studio. Verified the packaged images, host tests and [runner](../scripts/diagnostic.py) simulation.

**1.3 evidence · 2027-01-02.** [Diagnostic log review](kyria-interfaces.md#first-device-results--2-january-2027) confirmed all 60 fitted controls, signed reversals on both dials and simultaneous X/Y with no unintended desktop input. F13, Mute, middle click, movement and both fractional scroll axes reached Linux. The only reported failure was the Mute alias in the Python reader. Zero drops or USB errors.

**1C accepted · 2027-01-02.** [Build 303 recovery results](kyria-interfaces.md#recovery-results-and-rollback) confirm both Ctrl release orders, exactly one deliberately rejected USB write and recovery after ZMK temporarily selected no output. Rechecked 36 changes in 32 Linux reports. No stuck keys, held buttons or queue drops.

**1D evidence · 2027-01-02.** Steve confirmed normal operation of both halves, both dials and the EM06 after restoring the normal dongle image without re-pairing. The recovery log ended while the EM06 was connecting. It recorded only active states.

**1D suspend evidence · 2027-01-02.** [Build 308](kyria-interfaces.md#suspend-result-and-deferral) survived 71.92 seconds of Linux suspend. The dongle went from idle to active, processed both halves and EM06, updated both split battery readings and completed 187 new USB transfers without errors. The Linux input counts were invalid due to a recorder path bug, now corrected. Steve deferred the intermittent wake and reboot fault pending recurrence. No further PC sleep test requested.

**1D replay verified · 2027-01-02.** [Both rounds passed](kyria-interfaces.md#replay-interruption-results) on build 308 with runner `85f7512`. M6 released after 755.3 ms without contact and on manual LT3 cancellation. Each was followed by one clean V tap. Eight USB transfers completed, with zero errors or drops. All 17 host workflow steps passed, including 28 runner tests.

**1D power checks prepared · 2027-01-02.** [Build 313 and runner f338d74](kyria-interfaces.md#independent-half-sleep-and-wake) stagger the two half timeouts by ten minutes. Replay reports the last confirmed EM06 sample time even when the percentage is unchanged. Verified the firmware archive and all 17 host workflow steps. Existing halves stay installed. Hardware results pending.

**Gate.** Accept this phase before starting the replacement engine. If a platform dependency cannot be preserved, document the specific incompatibility and alternatives before changing the architecture.

## Phase 2 — Build the portable engine

**Status** · sketched  
**Next** · 2.1, after Phase 1 acceptance, specify the C interface and event ordering with executable examples.

### Tasks

1. **2.1** Define data types and bounded storage for events, decisions, deadlines and output. Use a fake clock and recording output sink. Decide tie-breaking, overflow and stale-event handling.
2. **2.2** Implement physical state and binding selection. Capture the selected binding and owner on press. Resolve held overrides by priority then recency, followed by locked overrides, effective excursion or mode, Base fallback and disabled. Explicit disable stops inheritance.
3. **2.3** Adapt the existing [mode state machine](https://github.com/smcateer/zmk-halcyon-config/blob/b928478/src/kyria_modes.c). Keep persistent mode and temporary excursion independent of ZMK layers. Implement timed decisions, cancellation and output ownership.

### Acceptance criteria

- [ ] **2A** Desktop builds and tests require only standard C tooling and test utilities. CI rejects direct or transitive ZMK and Zephyr dependencies in the engine.
- [ ] **2B** Identical traces give deterministic results. Test before, at and after deadlines, simultaneous inputs, mode changes during holds, inheritance, overflow and disconnect.
- [ ] **2C** Owners release only their own claims. Test physical Ctrl plus zoom, interrupted zoom, Alt while switching apps, one-shot Shift and overlapping shortcuts. No orphaned keys or modifiers remain after cleanup.
- [ ] **2D** No blocking waits or feature-specific exceptions in the dispatcher. Storage bounds and failure behaviour are documented. Any extra queue has measured justification.

**Evidence** · Pending.

## Phase 3 — Port the personal configuration

**Status** · sketched  
**Next** · 3.1, demonstrate one ordinary binding, one timed binding and one custom gesture using the same configuration interface.

### Tasks

1. **3.1** Target `config/keymap.c` for assignments, combos and overrides, `config/actions.c` for personal functions, `config/settings.h` for tuning and `config/layout.json` for geometry. Define each behaviour once. Keep the file split provisional.
2. **3.2** Port ordinary keys, buttons, modes and excursions, encoders, trackball gestures, shortcuts and macros. Follow with combos, sticky Shift, Caps Word, punctuation morphs, home-row modifiers, status and pairing.
3. **3.3** Make the same binding descriptions available to tests and diagram tools. Demonstrate adding a custom action with no new ZMK behaviour, devicetree binding or exporter translation.

### Acceptance criteria

- [ ] **3A** Base, MNUM, NUM, FUNC, NAV and SYM cover the reference inventory, including all 68 positions, both encoders and three pointing inputs. No personal assignment needs a second manual definition or regeneration step.
- [ ] **3B** Timing tests cover 280 ms home-row taps, 500 ms prior idle, opposite-hand triggers, deferred ordering, 250 ms encoder taps, 50 ms bell combos, 100 ms screenshot combo and 1,000 ms sticky Shift. Check the separate positional hold-tap policies against source.
- [ ] **3C** M0 toggles ⅛ speed. M3 supports hold, 300 ms double-click lock and quarter-detents per 24 counts on both axes. M5 uses the 280 ms and 12-count tap limits, 96 counts per zoom step and four-step report cap. Verify precision restoration, interruption, direction reversals, wheel and encoder speeds.
- [ ] **3D** M1/M2 copy, paste and screenshot, M4/M6 clicks, M7 toggle, all encoder combinations, NUM zoom, status interruption, battery reporting and EM06 controls have tests or a named hardware check.

**Evidence** · Pending. Preserve the known EM06 limitations for simultaneous M0+M3 and M5+M7. Synthetic replay can generate pairs the device may withhold.

## Phase 4 — Compare the implementations

**Status** · sketched  
**Next** · 4.1, turn the baseline inventory into versioned input traces with explicit expected outputs.

### Tasks

1. **4.1** Run equivalent timestamped inputs through the reference and candidate. Use recorded reference device output where the original path depends on ZMK. Distinguish physical reports, resolver inputs, logical outputs and host observations.
2. **4.2** Compare ordered presses and releases, modifier lifetimes, movement totals, fractional scroll, mode transitions, timing and final state. Record timing tolerances and any grouping of simultaneous reports before comparing.
3. **4.3** Keep an exceptions table with the reproducer, observed reference behaviour, intended result, rationale and regression test for each intentional change.

### Acceptance criteria

- [ ] **4A** The comparison can be rerun from a clean checkout. Each case identifies its source revision, injection point and observation point.
- [ ] **4B** No unexplained differences remain. A cancelled LT5 at 55 ms produces no B, an ordinary tap still produces B and cancellation after a turn releases Alt.
- [ ] **4C** Include rolling while typing, zoom with physical Ctrl, continuing to roll during a held key, mode changes mid-gesture, held-button disconnect, timeout boundaries, queue overflow and recovery. Verify neutral state after cleanup.
- [ ] **4D** Host-only checks and remaining device checks are listed separately. All tests possible before integration pass.

**Evidence** · Pending.

## Phase 5 — Integrate and verify on hardware

**Status** · sketched  
**Next** · 5.1, connect the tested engine to the Phase 1 adapters and identify the exact candidate images.

### Tasks

1. **5.1** Build normal and replay dongle images with identical personal behaviour and Studio off. Keep the reference images available. Verify no parallel legacy handler can emit a second output.
2. **5.2** Run `--maps`, `--smoke`, `--timing` and `--stress` on replay, then `--functional` and `--physical` on the normal image. Use the maintained [hardware instructions](hardware-tests.md) and record any changed commands, retries and failures.
3. **5.3** Check real applications, continuous motion under load, pairing, sleep, reconnect, status and rollback. Compare like-for-like workloads to Phase 0.

### Acceptance criteria

- [ ] **5A** Normal and replay builds pass CI. All intended hardware cases pass on the identified candidate. Confirm browser zoom with and without M0, typing during zoom, middle click and fine horizontal and vertical scrolling outside the input grab.
- [ ] **5B** Ordinary pre-transport decision p99 is below 1 ms. Report queue delay, decision time and USB completion separately. Sustain approximately 125 Hz under comparable continuous-motion loads. Investigate outliers and report repeat runs.
- [ ] **5C** No dropped inputs, USB errors or stuck outputs in normal reference workloads. Deliberate fault tests recover without phantom taps. Record flash, RAM and stack headroom against build 290 and explain regressions.
- [ ] **5D** Verify dongle-only flashing with unchanged halves, settings, bonds and EM06 profile. Test idle, wake, power-cycle, reconnect and restoration of the reference. Surface any necessary half or bond change before deployment.

**Evidence** · Pending.

## Phase 6 — Remove superseded code and document the result

**Status** · sketched  
**Next** · 6.1, after hardware acceptance, prove which old files and build dependencies are unused.

### Tasks

1. **6.1** Retire the old exporter, dual macro interpretation, behavioural template, generated behavioural keymap, obsolete wrappers, duplicate gesture logic and Studio migration where safe. Keep required static platform declarations and preserve bond storage.
2. **6.2** Generate documentation from configuration metadata. Update build, programming, hardware, rollback and architecture guides. Mark historical documents clearly and remove stale CI paths.
3. **6.3** Finish the interface register and write an upgrade checklist for ZMK, Zephyr and the Halcyon module. Repeat clean builds and regression checks after removal.

### Acceptance criteria

- [ ] **6A** One engine owns personal behaviour. No Studio dependency or second personal keymap remains. A clean checkout builds after a personal assignment edit without manual firmware regeneration.
- [ ] **6B** CI checks generated diagrams against actual assignments. Moving NAV arrows from ER to EL and swapping M0/M3 change the corresponding labels. Removing an unused personal action does not break compilation.
- [ ] **6C** Platform dependencies, fork hooks, patches, pins and upgrade tests are documented. No obsolete module, script or CI step remains necessary for the new build.
- [ ] **6D** Final build identifiers, regression results, hardware confirmation and rollback instructions are recorded. Summarise any remaining limitations and update the top section to show completion.

**Evidence** · Pending.

## Session history

| Melbourne date | Phase | Change and evidence | Next |
|---|---|---|---|
| 2027-01-01 | 0 | Created `kyria-engine` from `b928478`. Verified the source revision and both successful Actions runs. Planning only. | 0.1, verify and preserve the rollback artifact |
| 2027-01-01 | 0 | Preserved [build 290](baseline/290/README.md), checked all hashes and restored the source tag from its bundle. Remote tag publication pending. | 0.2, inventory all six maps, services, timings and divergences |
| 2027-01-01 | 0 | Completed 0.2. Verified [six maps and four divergences](baseline/290/behaviour.md) against the pinned source. | 0.3, collect build 290 device evidence and stack headroom |
| 2027-01-01 | 0 | Prepared [0.3 hardware checks](baseline/290/README.md#build-290-hardware-run) and verified the reference runner and images. | Review build 290 logs and status reports before closing 0C |
| 2027-01-02 | 0 | Accepted 0C and Phase 0 after checking [replay 290 and guided 295](baseline/290/README.md#evidence-for-0c). | 1.1, document the pinned ZMK interface contracts |
| 2027-01-02 | 1 | Completed [1.1 and 1A](kyria-interfaces.md). Verified host tests and both patch guards. | 1.2, build the Studio-free diagnostic dongle |
| 2027-01-02 | 1 | Completed 1.2. Verified [diagnostic build 299](kyria-interfaces.md#diagnostic-dongle--phase-12) and the Linux runner. | 1.3, review Steve’s diagnostic log and rollback |
| 2027-01-02 | 1 | Accepted 1B after the [first device run](kyria-interfaces.md#first-device-results--2-january-2027). Fixed the Mute label in host capture. | 1.3, test overlapping modifiers and output recovery |
| 2027-01-02 | 1 | Prepared [build 303 and the automatic recovery checks](kyria-interfaces.md#modifier-and-recovery-run) for 1C. | 1.3, review the recovery log and normal firmware reconnect |
| 2027-01-02 | 1 | Accepted 1C after [four recovery cases and confirmed rollback](kyria-interfaces.md#recovery-results-and-rollback). | 1.3, complete power, battery and replay checks for 1D |
| 2027-01-02 | 1 | Recorded post-suspend loss of all input and a conditional desktop reproduction. | 1.3, capture USB and dongle state across Linux sleep |
| 2027-01-02 | 1 | Prepared [longer sleep capture](kyria-interfaces.md#longer-sleep-test) with replay 308 and recorder 9fc2c04. | 1.3, review the suspend JSONL and recovery observations |
| 2027-01-02 | 1 | Reviewed build 308 sleep log, deferred the intermittent fault and added replay interruption tests. | 1.3, verify both cancellation rounds on hardware |
| 2027-01-02 | 1 | Verified both replay interruptions and normal typing on build 308. | 1.3, check each half’s independent sleep and wake |
| 2027-01-02 | 1 | Prepared staggered half sleep and EM06 refresh checks on 313. | 1.3, review the halves log and rollback |
