# Build 290 · rollback manifest

[Behaviour inventory](behaviour.md) · [All six maps](bindings.tsv) · [Migration plan](../../kyria-engine.md)

Use [firmware.zip](firmware.zip) from this directory for rollback. This is the original 805,579-byte Actions archive. Git retains it after the [Actions artifact](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53119275243/artifacts/18392868686) expires on 2027-04-01 at 09:27:30 UTC. The source tag predates this directory, so extract the archive **before** changing branches.

## Restore the normal dongle

1. From the repository root on the `kyria-engine` branch, verify the archive and extract all four images into a fresh directory. Stop if any check fails.

   ```sh
   (
       set -eu
       cd docs/baseline/290
       sha256sum -c archive.sha256
       out=$(mktemp -d)
       unzip -q firmware.zip -d "$out"
       (cd "$out" && sha256sum -c -) < images.sha256
       printf 'Normal dongle image: %s/kyria-dongle.uf2\n' "$out"
   )
   ```

2. Stop replay, close Studio and double-tap reset on the USB dongle. Copy only the verified **kyria-dongle.uf2** to its UF2 bootloader volume. Leave the halves, settings, Bluetooth bonds and EM06 profile alone.
3. After reconnecting, open a blank editor and tap FUNC (LL1), then LT3. Check for `em06-eight-buttons` and `b928478`. Check typing from both halves, pointer movement and M5 zoom in a browser. If the revision differs, check the image and target device before changing any settings.

## Build 290 hardware run

**Repeat procedure.** See the [recorded run](#evidence-for-0c) for the actual images used on 2 January. Use the two dongle images from the same verified ZIP above. Leave the halves and EM06 profile unchanged. The [runner guide](../../hardware-tests.md) contains earlier measurements from build 289. Keep those separate.

From the repository root, create a fresh checkout for the runner and its logs. On Ubuntu the runner needs `python3-evdev` and `python3-serial`.

```sh
git fetch origin kyria-engine &&
git worktree add --detach ../kyria-290 b92847846601019bdbbf0db6fa8b62c9f0f0d35a &&
cd ../kyria-290
```

### Replay

Flash **kyria-replay.uf2** on the dongle. Close Studio, start on Base and leave the ball still. Run one command at a time. Check the detected devices, press <kbd>Enter</kbd> and tap LT3 once when prompted. During replay another tap aborts the suite.

```sh
sudo ./scripts/input_gaps.py --maps
sudo ./scripts/input_gaps.py --smoke
sudo ./scripts/input_gaps.py --timing
sudo ./scripts/input_gaps.py --stress
```

Keep the dongle powered between suites. Save all four JSONL reports before restoring the normal image. Record any resets, aborts or retries.

### Normal operation

Flash **kyria-dongle.uf2** on the dongle. In a blank editor tap FUNC (LL1) then LT3. Save the firmware report and check for `em06-eight-buttons` and `b928478`. Start on Base and follow each prompt.

```sh
sudo ./scripts/input_gaps.py --functional
sudo ./scripts/input_gaps.py --physical
```

Keep rolling for the full interval of each physical step. Before restarting the dongle, tap FUNC then LT1 in the editor and save the [performance report](../../status.md#how-is-input-performing). Return both printouts and all six new `logs/*.jsonl` files, including failures. Identify any changes to the image sequence above.

### Evidence for 0C

**2027-01-02 · 140/140 replay cases and 10/10 guided steps passed.** The run used two builds. Keep their size and stack figures separate.

| Workload | Image and source | Flash (B) | RAM (B) | Free stack (B) |
|---|---|---:|---:|---:|
| Replay | [290](#provenance) · `kyria-replay.uf2` · `b928478` | 328284 | 127296 | 1216 |
| Guided | [295](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53140036821/job/164555532178) · `kyria-dongle.uf2` · `5bdebf7` | 348048 | 126134 | 952 |

Steve identified the replay image as 290. The JSONL files contain no firmware ID. The normal dongle reported `kyria-engine`, `5bdebf7`, built 2027-01-01 23:43. Its EM06 report showed ready, map 166/166, three active subscriptions and zero disconnects.

Only README.md and docs changed [between revisions](https://github.com/smcateer/zmk-halcyon-config/compare/b928478...5bdebf7). All 57 checkout prefixes and the build container digest in the normal job match the reference. This supports comparing behaviour. The normal image links four bytes smaller than 290. Use [build 290](#provenance) for rollback and linked size comparisons. The 952 B stack reading applies to 295 only.

#### Replay

Each case matched the pinned name, inputs and expectations. All injection counts and report comparisons passed. In two cases Linux listed Right Arrow, Ctrl and GUI releases in a different order within one report (other dial with L armed, detent 10 ms after LT5 release). The reference comparator allows this. All other event lists matched exactly.

| Report | Passed | Injections | Lateness p50 / p95 / p99 / max (µs) | Over 1 ms |
|---|---:|---:|---|---:|
| 20270102110545-maps.jsonl | 12/12 | 71 | 112 / 224 / 286 / 286 | 0 |
| 20270102110622-smoke.jsonl | 10/10 | 42 | 108 / 249 / 268 / 268 | 0 |
| 20270102110647-timing.jsonl | 36/36 | 5820 | 147 / 13232 / 17408 / 19446 | 1713 |
| 20270102111129-stress.jsonl | 82/82 | 10767 | 202 / 7958 / 16811 / 19107 | 868 |

Lateness is actual injection offset minus scheduled offset, pooled by suite using nearest ranks. All delays over 1 ms occurred at 980 Hz plus 20 key reports or 1000 Hz with typing. At 1000 Hz without typing the maximum was 382 µs. These runs expose USB load limits. Their pass result covers event delivery and order.

- With precision on, M5 held Ctrl across wheel +1 and −1. Ctrl came up 1.018 ms before V went down, resumed for the next +1 and released on M5 up. Movement (16, 8) then produced (2, 1).
- Five rounds across eight home-row keys gave 40 letters at 279 ms and 40 modifiers each at 280 and 281 ms. Actual holds scheduled at 280 ms ranged from 280.090 to 280.274 ms. The exact boundary is a scheduled input.
- LT5 and RT4 produced B and L at 249 ms and stayed silent at 250 and 251 ms in all five rounds.

#### Guided checks

All prompts and thresholds matched the pinned routines. Both logs contain one passing attempt per step.

`20270102113841-functional.jsonl` recorded T, left click, right click in order, V then W 0.994 ms apart, a middle click, 17 clicks with 16 T presses, then 614 moves with 26 T presses.

| 20270102113947-physical.jsonl | Moves | Hz | Gap p99 (ms) | Max gap (ms) |
|---|---:|---:|---:|---:|
| Rolling alone | 1251 | 125.03 | 22.145 | 29.993 |
| V and W | 1217 | 121.88 | 37.033 | 66.989 |
| Left click and T | 1025 | 104.13 | 67.990 | 105.167 |
| Right encoder | 1233 | 123.22 | 22.014 | 135.036 |

M5 zoom produced 769 wheel events with one Ctrl press. The click-and-T rate fell 16.7% from rolling alone. Repeat that workload and the encoder run for criterion 5B. A single hand-rolled trial cannot distinguish changes in ball speed from lost input.

#### Dongle measurements

Peak queue depth was one, with zero queue drops and USB submission errors in every report. Free system workqueue stack was 1488 B after maps and 1216 B after each remaining replay suite. Use the final cumulative replay snapshot and the separate normal performance printout. Each cell gives sample count followed by p50 / p95 / p99 / maximum in µs. The intervals overlap.

| Metric | Replay 290 | Normal 295 |
|---|---|---|
| ballQ | 3291 · 64 / 64 / 123 / 123 | 9075 · 64 / 64 / 64 / 153 |
| splitQ | 262 · 62 / 62 / 62 / 62 | 1774 · 64 / 64 / 125 / 184 |
| route | 20319 · 32 / 32 / 125 / 184 | 10239 · 32 / 32 / 32 / 62 |
| edge | 9842 · 250 / 500 / 999 / 1435 | 1131 · 250 / 500 / 1404 / 1404 |
| frame | 10302 · 125 / 999 / 1160 / 1160 | 8914 · 125 / 500 / 1500 / 2900 |
| usb | 16020 · 32 / 999 / 1130 / 1130 | 10360 · 32 / 500 / 999 / 1099 |
| usbWait | 16020 · 32 / 999 / 999 / 1099 | 10360 · 32 / 500 / 999 / 1069 |
| usbTX | 16020 · 999 / 1252 / 1252 / 1252 | 10360 · 999 / 1500 / 1500 / 1740 |
| inputUSB | 15919 · 999 / 2000 / 2000 / 3693 | 10163 · 999 / 2000 / 3937 / 3937 |

## Provenance

- [Run 53119275243](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53119275243), firmware artifact 18392868686, created 2027-01-01 at 09:30:17 UTC. The [archive SHA-256](archive.sha256) matches GitHub's artifact digest. [Image SHA-256 values](images.sha256) cover the extracted bytes.
- [Source](https://github.com/smcateer/zmk-halcyon-config/tree/b92847846601019bdbbf0db6fa8b62c9f0f0d35a) at `b92847846601019bdbbf0db6fa8b62c9f0f0d35a`. See the [matrix](https://github.com/smcateer/zmk-halcyon-config/blob/b92847846601019bdbbf0db6fa8b62c9f0f0d35a/build.yaml) for flags and the [workflow](https://github.com/smcateer/zmk-halcyon-config/blob/b92847846601019bdbbf0db6fa8b62c9f0f0d35a/.github/workflows/build.yml) for the reusable build.
- [West project pins](west-pins.tsv) list all 57 checkouts. Full revisions come from the configuration, ZMK and Zephyr manifests including the optional submanifest. Zephyr's tag resolved to `10ba6d0cb38bc3d258775d27982f707599320085`. The revision prefixes agree with all four job logs.
- Zephyr 4.1.0, SDK 0.16.9, build container `zmkfirmware/zmk-build-arm@sha256:edb1c953438c6f720ddb79c3762f3972013b7fbbaf4fff3592fc869983e7afc5`. Keep any later rebuild separate. Build metadata includes a timestamp.

| Image | Purpose | UF2 bytes | Linked flash (B) | Linked RAM (B) | Job |
|---|---|---:|---:|---:|---|
| kyria-dongle.uf2 | Daily driver with Studio | 696320 | 348052 | 126134 | [normal](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53119275243/job/164490679921) |
| kyria-replay.uf2 | Automatic tests with Studio off | 656896 | 328284 | 127296 | [replay](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53119275243/job/164490679886) |
| kyria-left.uf2 | Left half | 410112 | 204804 | 38432 | [left](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53119275243/job/164490679901) |
| kyria-right.uf2 | Right half | 409600 | 204768 | 38408 | [right](https://github.com/smcateer/zmk-halcyon-config/actions/runs/53119275243/job/164490679839) |

Linked memory figures come from the build logs. Measure stack headroom separately on the device.

## Source tag

The [incremental Git bundle](pre-kyria-engine.bundle) carries the lightweight tag `pre-kyria-engine`. It requires parent commit `1d46341a76655ee41ee0d79bbc741796b0f50d47`, available in a full checkout of this branch. Restore and check the tag from the repository root with these commands.

```sh
git bundle verify docs/baseline/290/pre-kyria-engine.bundle &&
git fetch docs/baseline/290/pre-kyria-engine.bundle refs/tags/pre-kyria-engine:refs/tags/pre-kyria-engine &&
test "$(git rev-parse refs/tags/pre-kyria-engine^{commit})" = b92847846601019bdbbf0db6fa8b62c9f0f0d35a
```

Publication to GitHub is separate. From an authenticated checkout, after verifying the target, run `git push origin refs/tags/pre-kyria-engine` and check `git ls-remote --tags origin refs/tags/pre-kyria-engine` against the source above. Never force-move a conflicting tag.
