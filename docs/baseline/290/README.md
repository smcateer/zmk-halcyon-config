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

**2027-01-01 · Ready for testing.** Use the two dongle images from the same verified ZIP above. Leave the halves and EM06 profile unchanged. The [runner guide](../../hardware-tests.md) contains earlier measurements from build 289. Keep those separate.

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

| Image | Routine | Expected coverage | Device result |
|---|---|---|---|
| Replay | maps | 12 cases including M5 reversal | Pending |
| Replay | smoke | 10 cases | Pending |
| Replay | timing | 36 cases including 279, 280 and 281 ms holds | Pending |
| Replay | stress | 82 cases | Pending |
| Normal | functional | 5 guided steps | Pending |
| Normal | physical | 5 guided steps with movement under load | Pending |

When the reports arrive, record filenames and results by image. Use the linked flash and RAM figures in [Provenance](#provenance).

- Compare inputs and event order with the pinned routines. With precision on, M5 holds Ctrl across wheel +1 and −1, releases it before V, then presses it again for the next wheel +1. After M5 release, movement (16, 8) gives (2, 1). A sustained zoom can produce many wheel events with one Ctrl press.
- Separate the exact 280 ms results from either side. Check scheduled and actual injection offsets before attributing a difference to firmware.
- Record the final metrics of each boot, including queue peak, drops, USB errors, free system workqueue stack in bytes and timing distributions in microseconds. Replay metrics accumulate across suites. Keep host output times and injection lateness separate from firmware timings.
- Compare movement rate and p99 and maximum gaps for each load against rolling alone. Retain missed inputs and repeated attempts.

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
