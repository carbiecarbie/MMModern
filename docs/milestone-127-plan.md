# Milestone 127 - Smooth turning

**Tier B. Status: in progress.** The motion half of step 1.4 of the
[road to 1.5](roadmap.md#15-picture). Unreleased. Save v26, Journey schema 9 and
content 14 are unchanged.

## Goal

An option, off by default, that fills the time between the two pictures of a turn: both
views rotate together like the corner of a room. The maintainer approved this look in a
trial on 2026-12-28. Walking, strafing, monsters and spells keep moving as in the
original, also by the maintainer's decision.

## Decisions

- **Only the window changes.** The game draws, times, saves and accepts input exactly as
  before. When a frame arrives with the party in the same place and facing one side
  further, the window shows the rotation from the previous view for 0.109 s, which is
  the pace of a held turn, and then the original picture.
- **The view without the interface.** The rotation needs the scene behind the gargoyles
  and gems of the border. With the option on, `CloudsMapComposer` attaches that picture,
  and which pixels the interface covers, to the frame it returns. With it off, nothing
  is captured.
- **Not a cycle of the game.** The window draws the rotation while it waits, so the game's
  loop runs exactly as often, and the original picture is on the screen when the turn ends.
- **What stays still.** Border, messages and everything drawn over the view come from the
  new frame. A dialog that waits for the player ends the rotation at once.
- **Any turn counts**, including combat turns and events that turn the party one side.
  A half turn, a move or another map shows the new picture directly.
- **Filters.** With VGA Monitor or Stylized CRT the rotation is reduced to 320x200 before
  the filter, as a monitor would have shown it.
- **A drawing failure** ends the rotation, never the game.

## Tasks

1. `SceneView` on `IndexedFrame`, filled by the composer; kept by Event compositions.
2. `SdlTurn`: the two views, the timing and the drawing; used by `SdlWindow` in the 4:3,
   square and filtered paths.
3. `smooth_turning` in `window.ini`, in the Windows launcher and the Linux setup screen.
4. Player guide, `original-quirks.md` (approved deviation) and `scummvm-differences.md`.

## Acceptance

- Option off: the same pictures and window work as before.
- Option on: the first and last instants match the original pictures, the direction is
  right, and held turns run without a pause or a jump.
- Game time, turns per second and saves do not depend on the option.
- Played in the real game in 4:3, square pixels and both filters; complete Windows and
  Linux suites; independent review; maintainer play-test of turning.
