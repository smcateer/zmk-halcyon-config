# Building, installing and rolling back

## Getting the firmware

I build with [GitHub Actions](https://github.com/smcateer/zmk-halcyon-config/actions/workflows/build.yml). Choose a successful run for the branch and commit you want and download its firmware artifact. The [build matrix](../build.yaml) names the three targets. Save a known working build before changing anything.

For the mode behaviour described in [Layout](layout.md#modes-and-excursions), choose a build containing the [mode changes](https://github.com/smcateer/zmk-halcyon-config/commit/c96e61f). For example, `9159ebf` in the [status examples](status.md) predates them. A documentation-only change doesn't require a reflash.

## Which device needs flashing?

| Image | Device | When I use it |
| --- | --- | --- |
| `kyria-dongle.uf2` | USB dongle | Keymap, modes, gestures, status or EM06 changes |
| `kyria-left.uf2` | Left half | Left peripheral firmware, including sleep settings |
| `kyria-right.uf2` | Right half | Right peripheral firmware, including sleep settings |

Put the target device into its UF2 bootloader and copy the matching file to the mounted drive. Let it reboot before testing. With compatible halves already installed, a keymap change only needs the dongle. I learnt the hard way that this doesn’t change when the halves [go to sleep](plumbing.md#power-and-sleep).

## Combined input layout upgrade

The unified layout has 68 positions. The first 60 matrix entries are unchanged, including the ten Halcyon module inputs. M0–M7 now occupy positions 60–67. The full layout is selected by default; the original keys-only Studio layout remains selectable and uses an explicit position map.

For the first upgrade from the old 60-position firmware, save a working set of all three UF2s and flash both halves, then the dongle, from the same build. Do not use a settings-reset image. Bluetooth bonds and ProtoArc Hub assignments are unchanged.

The dongle moves any saved ZMK Studio bindings at the old mouse positions (51–58) to their new positions (60–67) once, before loading ordinary keymap settings. It leaves all unrelated settings alone. If the storage migration fails, the firmware deliberately stops rather than starting with potentially misplaced bindings; boot the previous firmware to recover and inspect the storage. Studio binding migration has mock tests but has not yet been verified on hardware. If you used Studio to override mouse bindings, record those overrides before upgrading or rolling back. Avoid using the old firmware to make new Studio mouse overrides after the migration (the one-time marker remains saved). For rollback across this change use the corresponding three older firmware images, and restore any custom mouse bindings by address.

## Pairing the trackball

If you're already paired, skip to [checking the build](#checking-the-build). **FUNC then LB2 deletes the existing EM06 bond.**

Read the [pairing limitations](plumbing.md#the-bluetooth-rabbit-hole) first. Pair in a trusted environment. Keep a copy of the [pre-EM06 firmware ZIP](https://github.com/smcateer/zmk-halcyon-config/releases/download/pre-em06/firmware.zip) handy.

1. Wake both halves and check ordinary typing.
2. Set the [ProtoArc Hub assignments](plumbing.md#button-assignments). Choose a spare Bluetooth channel on the EM06 so the computer’s existing pairing stays available.
3. Put the EM06 in pairing mode on that channel. It must advertise as `ProtoArc EM06`. Tap FUNC (LL1), then LB2.

| Function key | Action |
|---|---|
| LT1 (01) | Build and battery status |
| LT2 (02) | EM06 status |
| LB1 (25) | Unpair EM06 |
| LB2 (26) | Fresh EM06 pairing |

For an ordinary reconnect, wake both halves and give the bonded trackball time to reconnect automatically. Check LT2 before deciding to pair again.

## Checking the build

* In a blank editor with modifiers released, tap FUNC then LT1. Check the dongle commit and both half batteries.
* Tap FUNC then LT2. Look for `ready` or `ready known map`. Roll the ball and check that the mouse report count increases on a second [printout](status.md).
* Check ordinary clicks, M1 and M2 separately and together, M3 scrolling and M5 click versus zoom.
* From Base tap M7, type a number with the left hand, tap NAV then Down and enter another number. Tap M7 to get back to Base.
* Try typing B, then holding it and turning the left encoder. Check that Alt comes back up when you let go.

## Rollback

To roll back, flash the dongle UF2 from the [pre-EM06 release](https://github.com/smcateer/zmk-halcyon-config/releases/tag/pre-em06). Unpairing the EM06 first is optional. Doing so requires fresh pairing on returning to EM06 firmware. Do not use a settings reset as part of routine rollback. Rollback and restoration with existing half bonds were tested successfully on this setup.

## Next check

The [bond compatibility tests](https://github.com/smcateer/zmk-halcyon-config/commit/f0cd613026af23020987b3fce69a4080f0012b44) grew out of a real loss of keyboard bonds. After a change to storage or pairing I’d repeat the physical rollback and restoration test and check that both halves still type without pairing again.
