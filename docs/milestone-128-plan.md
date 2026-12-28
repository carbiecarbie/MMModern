# Milestone 128 - General review for 1.5

**Tier B. Status: completed and accepted by the maintainer (2026-12-28).**
Implemented in `2f70ce8`, `a2937f1`, `cf42e96`, `aa30f83` and `56c3f8f`, and
released in [1.5.0](https://github.com/carbiecarbie/MMModern/releases/tag/v1.5.0).
The last step of the [road to 1.5](roadmap.md#15-closing). Save v26, Journey schema 9
and content 14 are unchanged.

## Scope

What entered after 1.1.0 was reviewed and played alone: Enhanced, the sound switch, the
picture filters and smooth turning. This milestone checked them together, and checked
that Original is still what 1.1.0 shipped. It added no feature.

## Result

- **Original unchanged.** The 92 stages of the [M123](milestone-123-plan.md) campaign
  gave the same saves with the code of 1.1.0 and with today's. With every option off the
  pictures match 1.1.0, except for the approved differences.
- **Saves and settings** work in both directions between 1.1.0 and today.
- **Packages.** The Windows ZIP and the AppImage start and play.

## Defects fixed

- The game froze when some picked chests opened: the open lid was drawn with a frame
  kept from the closed one (`2f70ce8`).
- A key or click could be lost while a rest notice, the tired notice or a treasure
  receipt waited (`a2937f1`).
- Stick arrow, cursor, sound label order, hint closing and trigger release during a
  controller drag; the Windows setup window did not fit small monitors (`cf42e96`).
- The AppImage lacked the license notices of the Nuked OPL3 and mt32emu cores (`aa30f83`).
- The game closed when the party left a Darkside shop or trainer on a day that renews the
  wares, with voices on (`56c3f8f`). Found by the maintainer's play-test; 1.1.0 has it too.

## Search for similar crashes

The last defect came from an update that retired the displayed frame and returned no new
one. A temporary check in a separate copy reported any step of the game that did this. It
found the original defect with the fix removed, and nothing else in the 440 tests, in the
same tests with restocking, split random draws or a busy voice forced, or in the 92
campaign stages. The only other reports came from test cases that corrupt the state on
purpose. This covers what those tests and stages play, not every possible situation.

## Kept as it is

When F11, a click and Ctrl+F11 arrive in the same instant, the name of the sound device
can cover a notice until that name leaves the screen by itself. Nobody presses them that
fast, so it was not changed.

## Verification

Independent reviews covered `v1.1.0..main` and every fix to game code. Windows and Linux
each passed 440 tests on the final code. The maintainer played the whole session on Windows.
