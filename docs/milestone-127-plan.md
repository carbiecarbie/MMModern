# Milestone 127 - Smooth turning

**Tier B. Status: completed and accepted by the maintainer (2026-12-28).**
Implemented in `6733545` and released in
[1.5.0](https://github.com/carbiecarbie/MMModern/releases/tag/v1.5.0).
The motion half of step 1.4 of the
[road to 1.5](roadmap.md#15-picture). Save v26, Journey schema 9 and
content 14 are unchanged.

## Result

An option, off by default, that fills the time between the two pictures of a turn: both
views rotate together like the corner of a room. It is in the Windows launcher, the
Linux setup screen and `window.ini` (`smooth_turning`). Walking, strafing, monsters and
spells move as in the original, by the maintainer's decision.

## How it works

- **Only the window changes.** When a frame arrives with the party in the same place and
  facing one side further, `SdlTurn` shows the rotation for 0.109 s, the pace of a held
  turn, and then the original picture. The window draws it while it waits, so the game's
  loop runs exactly as often as with the option off.
- **The view without the interface.** The rotation needs the scene behind the gargoyles
  and gems of the border. With the option on, `CloudsMapComposer` attaches that picture,
  and which pixels the interface covers, to its frame (`SceneView`). With it off, nothing
  was captured. Since Alt+F11 can switch it during play, the view is always attached and
  the window decides.
- **What stays still.** Border, messages and everything drawn over the view come from the
  new frame. A dialog that waits for the player ends the rotation at once.
- **Any turn counts**, including combat turns and events that turn the party one side. A
  half turn, a move or another map shows the new picture directly.
- **Filters.** The rotation is reduced to 320x200 before VGA Monitor or Stylized CRT, as
  a monitor would have shown it.
- **A drawing failure** ends the rotation, never the game.

## Verification

- Played in the real game under WSL in 4:3, square pixels and Stylized CRT, by keyboard
  and mouse. VGA Monitor and combat were inspected only before and after a turn.
- With the option on and off, 14 turns took the same 2 s and changed the same save fields.
- The drawing test passed on Direct3D 9, Direct3D 11 and OpenGL.
- An independent review had four findings, all fixed.
- Windows and Linux each passed 439 tests. The maintainer play-tested turning on Windows,
  in Castleview and in Vertigo.
