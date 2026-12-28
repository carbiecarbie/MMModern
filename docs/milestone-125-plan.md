# Milestone 125 plan - Sound

**Tier A. Status: approved plan.** The maintainer approved the direction and
the decisions below (2026-12-27); the plan was then corrected after two independent reviews.
Step 1.3 of the
[road to 1.5](roadmap.md#15-sound). Save v26, Journey schema and content stay unchanged.

## Goal

The player changes the music device while playing, without the song starting over, and
gains the original devices that really sound different: Sound Canvas and PC speaker.
The device in `XEEN.CFG` stays the default. The output of the devices already supported does
not change, except the Clouds introduction with the MT-32 (Part A, item 6).

## Decisions of the maintainer (2026-12-27)

| Subject | Decision |
| --- | --- |
| Key | Ctrl+F11, beside F11 (filter) and Shift+F11 (interface). Today it is a second key for the filter |
| Button | A Sound line in the Control Panel, under Interface, in both modes. The device's name appears over the picture for a moment, as with F11 |
| Sound Canvas | The Nuked-SC55 emulator with ROMs supplied by the player, as with the MT-32. Without them the device is skipped in the cycle |
| Game time | The chosen device never changes game time. DOS slows or freezes its clock with the PC speaker; this becomes an approved deviation |
| Wave Blaster and TAP-10 | One bounded investigation at the end, then a decision. 1.3 ships without them if it fails |

## Evidence

- **Songs run in lockstep.** A throwaway probe ran 52 song resources (maps, services,
  introductions, endings and entrances) through `admus`, `blastmus`, `promus` and `rolmus`
  for 44,000 ticks, about ten minutes each. Position, countdown, call stack and playing
  state were equal at every tick. Interpreting ten minutes took under 5 ms in `rolmus`,
  without synthesis. `canmus` was not compared.
- **Nuked-SC55 fits our license.** The [original](https://github.com/nukeykt/Nuked-SC55)
  and the [library fork](https://github.com/jcmoyer/Nuked-SC55) became GPL-2.0-or-later in
  September 2026. Part B checks the files of the pinned revision.
- **Two clocks.** `XeenAudio` keeps a logical driver on the game's presentation time and
  `XeenFmSource` a second one on rendered samples. Either can be ahead of the other.
- **Unknown:** the cost of Nuked-SC55, above all on the Steam Deck; the complete `canmus`
  command set; the sound of the speaker effects.

## Part A - Quick switch

### What the player gets

1. **Cycle:** stereo FM, mono FM, MT-32 if its ROMs are present, then the devices of the
   later parts. Mono FM is the exact device of `XEEN.CFG` when that is a mono one, otherwise
   Sound Blaster. From None or a device not supported yet, the first press selects stereo
   FM; sound setup returns to them.
2. **Label:** it always names the device chosen last. Further presses while one is being
   prepared replace that choice. An absent device is skipped in silence; the log and sound
   setup say why. The label never uses the CD notice channel, which would bring back hidden
   NPC text.
3. **Voices:** effects in `.voc`, CD speech, captions and their waits do not change. A
   playing music-device effect ends.
4. **Volume:** `XEEN.CFG` alone decides the card: its model, ports, initialization, and voice
   and CD levels, in every program start and whatever device is chosen. Otherwise voices
   could change by 24 dB ([reference combinations](rules/audio.md#reference-combinations)).
   The last `0x100` level since the program start is applied once, in the new driver's own
   way: the card's FM level for `promus`, the driver's own volume for the others.
5. **Memory:** the choice is a new key in `window.ini`, over `XEEN.CFG`, which is not
   written. At the next start it acts as a switch made over that `XEEN.CFG`; if the device
   is absent, `XEEN.CFG` applies. Closing during preparation keeps the choice requested.
   - Sound setup edits the device of `XEEN.CFG` and shows the one in use apart, so the exact
     mono device is never lost. Saving or resetting it clears the key, in the file and in
     the settings already loaded.
   - Developer entries and `--xeen-cfg` do not use the key, and keep it when they save the
     window settings.
   - A device set in `XEEN.CFG` without its ROMs keeps the approved MT-32 rule: one notice,
     silence and normal logical timing. The Canvas follows it once integrated.
6. **Introductions:** each new song request uses the active device; a composition already
   playing stays. This includes the DOS choice for Clouds, which MMModern lacks today:
   `bigtheme.m` for the MT-32, `cantheme.m` for the Canvas, `mm4theme.m` otherwise
   ([scenes](rules/cutscenes.md)).

### How it works

1. **Two handovers.** The logical driver changes on the main thread, at its own tick. The
   rendered one changes in the callback, at the position already delivered to the mixer:
   what the old converter still holds is not counted, and the new device plays it. Each
   keeps its tick count and fractional phase, so repeated switches never drift.
2. **Playback unit.** Driver, synthesizer and rate converter form one unit, prepared by a
   worker for a given song, output rate and count of applied music operations. The callback
   takes it only between mix blocks, never inside a pull, and advances it the few remaining
   ticks. If the song, the operations or the rate changed meanwhile, it is discarded and
   prepared again.
3. **Ownership.** The operation queue moves out of the unit, so producers never read its
   driver. The retired unit goes back to the main thread to be destroyed. The switch adds no
   allocation or release to the callback. Its FM gain is published with it, in one block.
4. **State.** The worker runs the real driver over the song from its start and collects the
   result. Earlier effects are not replayed: the new device continues as if none had played,
   a state the original also reaches. DOS has no switch to compare with.
   - FM: final registers, with the sounding notes keyed on last.
   - MIDI: uploads, programs, controllers, pitch and sounding notes, stamped for the new
     synthesizer's own clock. The rhythm channel's notes are not repeated.
   - A sustained note may repeat its attack. This is accepted.
5. **Fades.** A switch waits for a fade in progress, including its repeated commands, so the
   two [World ending](rules/cutscenes.md) waits finish under the device that began them.
6. **Music state.** The party's option, the loaded buffer, whether the driver is really
   playing and pending requests are carried separately. Loading a game with Music off can
   leave a song running; the switch keeps that.
7. **Devices without music** keep a silent song position on both clocks, which follows
   every request, so returning to FM continues the song. It answers no wait: null devices
   keep today's behavior.

## Part B - Sound Canvas

1. **Protocol, no ROMs needed.** Analyze INTRO `canmus` as M94 did `rolmus`: dispatch,
   initialization, fades, effects and mixer. Capture its raw MIDI in DOSBox as the oracle,
   and add it to the lockstep test.
2. **Trial, needs the maintainer's SC-55 ROMs.** Render the capture with the pinned
   Nuked-SC55 and measure cost and start-up time. Stop and report if one core of the
   development PC renders less than four times faster than real time.
3. **Integration.** One more driver profile, with the emulator behind an adapter like
   `XeenMt32`, in its own target because it needs a newer C++ than C++17.
4. **Build and packages.** Pin the revision, check the licenses of its files, document how
   to obtain it, and update both CI jobs, the AppImage, the license notices and source
   references. Builds and CI work without ROMs.
5. **Voice level.** `canmus` does not initialize the card mixer, so with the Canvas set in
   `XEEN.CFG` voices may be 24 dB louder than with other devices. MIDI cannot show this:
   capture the audio of a known voice, or the mixer's writes and initial state, in DOSBox.
   The maintainer chose consistent voice levels (2026-12-28). Use the ordinary
   digital-port mixer initialization even with the Canvas configured.

Without the ROMs only step 1 is done; Part C goes ahead and the maintainer decides whether
1.3 waits for the Canvas.

## Part C - PC speaker

1. Analyze `ibmmus`: its four effect types, timer programming, fade query and mixer writes.
2. Render the timer output on the renderer's timeline only. Game time keeps the fixed rate
   of the other devices.
3. It plays no music, and its label, sound setup and launcher say "effects only".

## Part D - Wave Blaster and TAP-10

Establish which freely usable synthesizer, if any, can represent each board, and what the
Wave Blaster upload does. Report before implementing anything.

## Risks

- **Threads:** the main risk, held by the ownership rules above and by tests with the
  renderer ahead of the game, behind it and absent.
- **Fade lengths differ per device**, so after a switch a later song or World ending page
  can come slightly earlier or later, as between two `XEEN.CFG` settings today. This is
  presentation time, never game time.
- **Late ROMs** can delay Part B; no other part depends on it.

## Acceptance

- Without a switch, the digests, capture comparisons and gains of the devices supported
  today are unchanged, apart from the Clouds introduction with the MT-32. Tests that expect
  a silent stand-in for the Canvas or the speaker change only when that device is integrated.
- For each ordered pair of devices, a switch in mid-song keeps the position on both clocks
  and leaves no hanging note. The old device plays until the new one is ready; the join is
  at most 20 ms. FM and MT-32 take over within one second on the development PC, apart from
  a fade in progress. The Canvas limit is three seconds on the development PC, based on the single-core trial and measured handovers.
- The same holds during a fade, both World ending waits, an effect, a voice and CD speech;
  with Music off in both ways; with a song change or Music On during preparation; after a
  long song history; and on the title, in an introduction and in an entrance scene.
- FM to speaker and back after two minutes and a map change plays the right song at the
  right position.
- Voice, CD and FM levels stay right through a switch after an entrance scene, a program
  start and a restart, with each digital device and with the mixer flag off.
- Repeated switches add no allocation or release in the callback. A change of output device
  or rate, a missing output and closing the game during preparation are safe.
- Ctrl+F11 acts once per press and never reaches the game; F11 and Shift+F11 are unchanged.
  The Sound line works in both interfaces and both languages. A sketch of the panel in each
  language is approved before programming; the Russian one is 20 pixels shorter.
- With a fixed wall clock, game time, random draws and saves are identical with and without
  switches. Text, Speech and captions do not change.
- The choice survives a restart, a failed write leaves the session working, and
  diagnostics, setup and launcher show the device really in use.
- `canmus` messages match the DOSBox capture; `ibmmus` timer writes match its analysis.
- The deviations are recorded in `original-quirks.md` and `scummvm-differences.md`.
- Listen to private renders of the joins, effects and speech over music. Compare them
  with available DOS recordings and measure gaps, levels and clipping separately.
- Both complete suites pass. One maintainer play-test at the end checks the controls
  and playback on the PC. The maintainer deferred the physical Steam Deck load
  check to another occasion (2026-12-28).

## Out of scope

Host MIDI ports, SoundFonts, the five missing digital drivers, and separate devices for
music and effects.
