# Milestone 129 - Android phones with touch controls

**Tier A. Status: started by the maintainer (2026-12-29).** Save v26, Journey schema 9
and content 14 stay unchanged: nothing here is game state.

## Goal

The whole game runs on an arm64 Android phone, played with the fingers: the original
picture stays complete in the center and touch buttons fill the black bars beside it.
Windows, Linux and Steam Deck play exactly as before.

## Starting point

A technical proof on a Galaxy S24 Ultra (Android 17, 3120x1440) showed that:

- the pinned ScummVM builds for arm64 with no change to its source;
- the Darkside opening plays to its end and reaches the title, full screen, at 4:3;
- the title music matches the PC (correlation 0.999 at the same level);
- the opening keeps its pace: 143.6 s on the phone at 120 Hz and 142.5 s on the PC without
  a window. The difference is about 0.1 s in each scene change, whose fades wait for the
  screen at every step. No scene took 8 ms to read or prepare.

The first run seemed to stop for one second at seven scene changes. Recording the screen
caused it: with the recording on, the same fades take 1.1 s instead of 0.5 s.

Gameplay, saves, touch input and the application's life cycle were never tried there.

## Maintainer decisions (2026-12-29)

Made after playing a test page by hand on the phone:

1. Landscape, with the picture **centered** and buttons on both sides.
2. Long lists have a **sliding lens**: a finger on a list shows the row under it enlarged;
   sliding changes the row; lifting the finger marks it. A plain tap marks the touched
   row. The Cast button confirms. The second lens design was rejected.
3. The walking and combat panels are approved as they were on the page: stone buttons in
   the original's style, with the monsters' names as combat targets.

## Design

1. **Buttons are keys.** A touch button resolves to an internal key and becomes the key
   event of the English program, as in [M115](milestone-115-plan.md). Translation, queue,
   held-key repeat and stale-input fences apply unchanged, and no rule learns about touch.
   The key conversion and the place where the loop publishes its acquired context are
   shared with the controller. Two things are new: the command keys it lacks (digits,
   Backspace, `=`, Home and End), and a touch snapshot of its own (accepted keys, hits,
   row identities, combat names), published whether or not the controller option is on.
2. **`touch` option.** A field of `WindowPlacement` in `window.ini`: on by default on
   Android, off elsewhere, where it exists for tests and development. Off, there is no
   finger handling, no panel and no change to the picture's place.
3. **Three small units** in `src/platform/sdl`:
   - `XeenTouchLayout.h`, pure: output size, physical scale, safe area and context to
     picture place, buttons and lens rows, and a point to a button or a frame pixel.
   - `SdlTouch`, the owner of fingers. It translates a finger event when it arrives, under
     the published snapshot, as `SdlController` does. A key already sent keeps the original
     keyboard queue's rules, which may carry it to the next screen as DOS does. A gesture
     still in progress and a held button's repeats belong to their snapshot and end with it,
     also across nested windows.
   - `SdlTouchPanel`: draws the panels from art read at run time from the player's own
     game files. No original art enters the repository or the APK.
4. **One owner per thing held.** One finger owns the picture click; others may hold
   buttons. Keys held by fingers and by controllers share one count, Ctrl included, so one
   release never ends another's hold. The pointer is hidden while the last input was a
   finger and returns with the controller's stick. With `touch=on` both of SDL's synthetic
   directions, touch to mouse and mouse to touch, are off. With `touch=off` SDL's settings
   stay as they are, which the Steam Deck's touch screen uses in the setup screen.
5. **Cancellation is not a release.** SDL's Android surface reports `ACTION_CANCEL` as a
   lifted finger, ignores the canceled flag of a single finger (Android 13 and later), and
   the game acts on releases. `GameActivity` supplies a surface that reports either
   cancellation before the release. It drops, without acting, what that finger still
   holds: its key and repeat, the lens, an item drag, and a click that waits in the loop for
   its release. Other owners keep what they hold. Focus loss, a changed context and going to
   the background do the same.
6. **Picture place.** 4:3 at full height. Where the side bars would be narrower than 60
   game pixels, the picture shrinks until they fit. The camera cutout stays outside the
   buttons in both landscape directions. Drawing, overlays, turning and both directions of
   the pointer mapping receive the same rectangle instead of computing it again.
   `aspect=square` is ignored while touch is on.
7. **Fingers on the picture** are clicks of the left button at that place. A tap just
   outside a small original button goes to the nearest one, within a margin measured on
   the glass; a tap inside a button never moves.
8. **Panels by context.**

   | Context | Left | Right |
   | --- | --- | --- |
   | Exploration | Panel, Rest; turn, walk, strafe | Quests, Map; Act, Cast, Shoot |
   | Combat | Run, Use; one plaque per monster in reach | Block; Attack, Quick, Cast |
   | List | Page up, page down | Details and Exit; the confirming action |
   | Other dialog | Arrows it accepts | Enter, Exit, or Yes and No |
   | Number entry | - | Digits, delete, Enter, Exit |

   A button appears only when the context accepts its key. Number entry is a text entry
   that takes neither strings nor free text; its digits are typed characters (design 10),
   which the dialog does not list as keys. Commands with a place on the original picture
   (Bash, Dismiss, Info, Quick Reference, portraits) stay there. A small More tag above the
   buttons turns the panel to the commands that only the keyboard has in Original: Wait in
   exploration, Map and automap in combat, Home and End in Quests. The
   combat context gains the displayed names of the rows and which one is marked; it
   carries no other state.
9. **The lens and other gestures.** A dialog opts in to the lens where a click on a row
   only marks it: the spell lists first, then each list checked one by one. Release sends
   one mark for the row, page and member it showed; if any of them changed, nothing. The
   lens never makes a double click, so marking a spell twice cannot cast it, not even in
   Enhanced. On Enhanced item rows the order is: long press opens the details, movement
   drags, and a tap marks; those rows have no lens. A list whose click acts at once keeps
   the plain tap.
10. **Text entry** opens the phone's keyboard only while a dialog takes text. Its
    characters go one at a time through the controller's typing sequence, which no longer
    needs the controller option. Back is one
    Escape: with the keyboard open it cancels the entry and closes the keyboard.
11. **Game files.** The first screen explains what is needed and opens Android's folder
    picker. Both layouts of the [player guide](player-guide.md#which-game-files-you-need)
    are accepted. The files go to a temporary folder in private storage, with progress,
    cancellation and a free-space check. Before they replace the previous copy they pass the
    detector and the startup's own checks: archives, English program text, configuration,
    title and cutscene data. The previous copy stays recoverable until the new one is active. The setup
    screen (sound, controller, import again) is reachable by touch.
12. **Life cycle.** Suspending is idempotent. It cancels input, pauses sound and holds the
    presentation clock, so animations, fades, repeats and logical audio resume where they
    were. Play resumes only when surface, renderer and audio are back; if the textures
    cannot be rebuilt, the renderer is. Leaving for the folder picker, an incoming call and
    the lock screen are the same path.
13. **Accumulated play time** is a different clock: DOS counts wall-clock seconds, it is
    saved, and the Clouds score uses it. See the decision below. The save format does
    not change.
14. **Saves** use the existing POSIX writer, in private storage, which Android deletes with
    the application. Export writes the whole `Saves` tree to a folder the player chooses.
    Import first stages the files and checks slot names, game data identity and, with the
    matching data installed, the normal restore in fresh owners. Saves of other data are kept
    apart until they can be checked. A different save is never overwritten without asking,
    and an interrupted import leaves the slots as they were.
15. **One code path for files.** Reading needs no change. The loader is the same on every
    platform.

## Decision on play time

Does time in the background count as play time? On the PC a minimized or idle game counts,
as in DOS. A phone game may stay in the background for days. **Decided (maintainer,
2026-12-29):** on Android that time is left out, an
[approved deviation](original-quirks.md#dev-background-play-time). It is part of Part B.

## Parts

Each part is checked in the real game with the `verify` skill, adapted to the phone, and
passes the Windows suite and one independent review before it is pushed.

| Part | Content | Done when |
| --- | --- | --- |
| A - Base | Android build in the tree; folder import and setup; life cycle; saves; a diagnostic entry, in debug builds only, that starts the game with given arguments and a save | By the segment times of `XeenCutsceneFlow`, no scene change of the opening takes over 0.25 s longer on the phone than on the PC, with the screen at 120 Hz and at 60 Hz. The frozen saves of the matching data open; one is saved again, and loads after a forced stop. Music, voices and picture resume in step after lock, application switch and folder picker |
| B - Walking and fighting | Layout, fingers, panels for exploration, combat and plain dialogs, clicks on the picture | From a prepared save, touch alone walks, turns, fights, rests, buys and saves over an existing slot |
| C - Lists and text | Lens, item gestures, number and text entry, title, New Game, control panel, Inn | From a clean installation, touch alone starts a new game, creates a character, plays, saves, closes and continues. Every play action in [controls](controls.md) has a touch route, in Original and in Enhanced; the exceptions are the window and developer keys (Alt+Enter, F11, Shift+F11, Ctrl+F11, Alt+F11 where the control panel has the same option) |
| D - Closing | Save export and import, licenses in the APK, player documentation, both suites, the play-test kit adapted to Android | Both suites pass and the kit has been rehearsed. The maintainer's session and acceptance follow |

## Tests

- **On the PC, without a phone.** Layout and hit tests at 16:9, 18:9, 19.5:9, 20:9, 21:9 and
  4:3, with the cutout on either side; every new button at least 7 mm on a 6.1-inch screen
  (original rows are smaller; the lens and the margin serve them); no overlap; the 177
  monster names of both sides fit. Finger sequences: two fingers at once, a finger and a controller on the
  same key, sliding off a button, cancellation, context changes under a held finger, two
  quick marks of one spell. Loop tests push SDL finger events into the real window with
  `touch=on`: a held walking button that opens an Event prompt, a canceled press on a
  confirming button, and number entry in the Bank, Town Portal and Teleport with the
  controller off. A refusal behaves the same from keys and touch. With `touch=off`, SDL's
  settings and existing picture tests hold. Import and save restore are tested with missing,
  malformed and mismatched files, no space, cancellation and interruption.
- **On the phone.** The diagnostic entry fixes the wall clock and the random seed, so that a
  route of injected touches must give the same saved state as the same route by keys on the
  PC. Life-cycle checks use real lock, application switch and cancellation.
- **By the maintainer,** once, after Part D: comfort of the buttons, the lens on real
  lists, and a normal session with interruptions.

The phone is shared with another project. It is used only when the maintainer says it
is free.

## Risks

- **Slower screens.** Fades wait for the screen. Part A measured a scene change 0.63 s longer at
  60 Hz: each level lasted two refreshes. `XeenCutsceneFlow` now has the next level ready for the
  next refresh, on every platform, and the longest excess is 0.21 s at 60 Hz and 0.06 s at 120 Hz.
- **The window loop is large and delicate.** Touch enters as key and mouse events. The
  loop gains only the panel drawing, the picture rectangle and the cancellation points.
- **SDL may recreate the graphics context** differently from the renderer's own. Seen only
  in its source; Part A provokes it on the phone.
- **Android closes background applications.** Progress since the last save is lost then, as
  when a PC game is closed. An automatic save is not part of this plan: it would be a new
  behavior for the maintainer to decide.
- **ARM differences.** `char` is signed and floating-point contraction is off, as on the PC.
- **No Android job in CI.** The build needs the NDK, SDL, Ogg, Vorbis and ScummVM sources.
  `docs/dependencies.md` pins them, and the APK is built locally.

## Out of scope

- Publishing the APK or a store page.
- The Russian translation on Android: its text entry depends on physical keys.
- Picture filters on Android: they need desktop OpenGL. The picture stays unfiltered and the
  option is hidden there.
- MT-32 and Sound Canvas ROMs on Android.
- Tablets and folding phones as a tested target, phones without 64-bit ARM, portrait
  orientation, button customization, automatic saves and iOS.

## Deviation

The original has no touch input. On Android it is the platform's necessary input and is on
by default; elsewhere it stays off. `dev-touch` in
[original quirks](original-quirks.md#approved-deviations) records it with Part B, and
`docs/scummvm-differences.md` gets its item.
