# Milestone 125 - Sound

**Tier A. Status: completed and accepted by the maintainer (2026-12-28).**
Implemented in `f3bec00` and released in
[1.5.0](https://github.com/carbiecarbie/MMModern/releases/tag/v1.5.0).
Step 1.3 of the [road to 1.5](roadmap.md#15-sound). Save v26, Journey schema 9 and content 14 are unchanged.

## Switching during play

Ctrl+F11 and **Sound** below **Interface** in the control panel cycle through
stereo FM, mono FM, MT-32, Sound Canvas and PC speaker. Both interfaces and
both languages show the selection. Mono uses the configured mono driver or
Sound Blaster. The cycle skips Roland devices without the required ROMs.

The player entry remembers the last request in `window.ini`. Sound setup
shows the active device separately from the one in `XEEN.CFG`. Saving or
resetting setup clears the quick choice. Developer entries and explicit
`--xeen-cfg` overrides ignore and preserve it.

`XeenAudio` follows presentation time. `XeenFmSource` tracks the native
samples delivered through SDL, excluding queued audio. A worker prepares
the new driver, synthesizer and converter while the old one plays.
Each clock keeps its own position. A newer request supersedes a pending
one, and a fade finishes before the handover. The main thread reclaims
the retired unit.

A held note can repeat its attack. Earlier effects and drum hits do not
replay. Digital voices and CD speech continue. The speaker keeps the song
position silently. New Clouds intro requests use `bigtheme.m` for MT-32,
`cantheme.m` for Canvas and `mm4theme.m` otherwise.

## Devices and limits

- The [Nuked-SC55 backend](dependencies.md#sound-canvas-backend) uses the
  player's five SC-55 Mk I v1.21 ROMs. The configured Canvas uses the same
  digital voice level as the other devices, avoiding a 24 dB jump in DOS.
- The PC speaker plays effects only. Its timer follows `ibmmus` without
  slowing game time. Cabinet response and loudness are estimates.
  See the [approved differences](original-quirks.md#dev-live-sound).
- The [driver investigation](rules/audio.md#sound-canvas-and-pc-speaker)
  identified the Wave Blaster preset upload. No matching synthesizer was
  verified for either Wave Blaster or TAP-10. Both remain unsupported.

## Verification

Three FM drivers, MT-32 and Canvas stayed in sync across 52 compositions.
All 1,069 Canvas messages matched the DOSBox recording. All 20 ordered
switches were exercised. On the development PC the slowest switch into
Canvas took 1.62 seconds, within the three-second limit. The others took
under 26 ms. The aligned recordings of Ellinger's speech matched sample
for sample with and without switching.

Windows and Linux each passed 438 tests. The maintainer passed both
Windows play-test items, switching devices and changing sound during
Ellinger's speech. The physical Steam Deck load check was deferred.
