# Milestone 122 plan - Known defects and the untested quest chain

**Tier B. Status: open (started by the maintainer, 2026-12-26).**
Towards [1.0](roadmap.md#towards-10). Save v26, Journey schema 9 and
content 14 stay unchanged.

## Goal

Leave no known defect that stops a player from launching the game, keeping
progress or finishing, and test the story steps between the three endings
that current tests supply ready-made.

The maintainer chose the high-risk transitions over one continuous campaign
from New Game (2026-12-26). The 1.0 notes must state that no single party
has been verified from New Game through all three endings.

## Part A - Known defects

A source audit (2026-12-24) listed 76 defects by reading only. Four ended the
session and were fixed in `cfa7428`. Of the other 72, 41 are in tests, 18 in
comments or documentation, 9 in the game and 4 in build or developer tools.
Read again on 2026-12-26, none of those 13 stops launching, saving or
finishing. The bug report form, one of the documentation items, was already
corrected.

Reproduce first, then fix if confirmed:

- [ ] Defeat during a Super Shelter rest started from an item.
  `respondRest` (`XeenRestFlow.cpp`) takes the item-use lease back before it
  marks the defeat, so the death scene may never start. Existing Shelter
  tests cover items and the dying-risk warning, but not a defeat. Compare
  with the same defeat from the learned spell.

Fix, each with a test that fails before the fix where one is practical:

- [ ] A `window.ini` that cannot be replaced is reported as saved, so the
  setting is lost without a message (`writeWindowPlacement`).
- [ ] After a failed launch, the setup screen opens its error page scrolled
  past the heading, exit code and log lines (`XeenSetupScreen::failed`).
- [ ] On Windows, save errors 390-399 and 1120-1129 are shown as a full disk
  (`xeenIsOutOfSpace`).
- [ ] With a trailing slash in `HOME`, the log and the diagnostic report keep
  the user name in paths (`replacePath`).
- [ ] Remove on a Misc item leaves the row highlighted and the next action is
  ignored once (`performItemOption`). Check the original's behavior first.

Repair tests that can hide a save or defeat regression:

- [ ] `headFlagsWire` (`XeenSaveFormatTests.cpp`) is never called.
- [ ] The Eradicate session (`XeenMonsterAbilityGameplayTests.cpp`) discards
  its result, so a failure passes.
- [ ] The M44 restart check cannot notice an F9 that writes nothing.

The remaining low-severity items stay out of 1.0, as do the audit's code
removals.

## Part B - From the Soul Box to the altar

The three wins are tested, but their presets supply the Soul Box with Corak
(quest item 78), the Cube of Power (53), the Scepter (8) and the Sleeper
awards (61-64). The original scripts grant them in this order (Darkside maps):

| Step | Event | Requires | Gives |
| --- | --- | --- | --- |
| 1 | 37 `(10,14)` E | - | Soul Box (77) |
| 2 | 87 `(4,8)` W | first visit; Soul Box | game flag 169, award 80; Soul Box with Corak (78) |
| 3 | 29 `(25,21)` | - | quest item 52 |
| 4 | 86 `(6,9)` W | item 52, flag 169 | flag 170, awards 81 and 45, quest item 39 |
| 5 | 25 `(3,12)`, 26 `(12,12)`, 27 `(12,3)`, 28 `(3,3)` | award 45 | awards 61, 62, 63, 64 |
| 6 | 51 `(2,13)` N | Soul Box with Corak | Darkside win, Cube of Power (53) |
| 7 | 129 `(13,15)` | Scepter, Cube, awards 61-64 on the first member | World win |

- [ ] One original-data test runs steps 1-7 with one party. Every item, flag
  and award above comes from its own Event. Only the Scepter, which the
  [Clouds tests](milestone-90-plan.md) cover, and travel between sites may be
  supplied.
- [ ] Save and reload after each step. The reloaded party must write the same
  save and get the same result from the next step.
- [ ] Refusals: Corak without the Soul Box; map 86 without item 52 and without
  flag 169; each Sleeper without award 45. None may grant a later step.
- [ ] Repeats: no step pays its reward twice, unless its original script does.
- [ ] Change the party order between steps 5 and 7. The altar reads the first
  member's awards.
- [ ] Check the ways in and out of maps 25-28, 37, 51, 86, 87 and 129 against
  the original scripts: keys, passwords, stairs and teleports. Test each gate
  that no current test covers.
- [ ] Energy Disks (quest item 84): twenty Event sites on Darkside maps 12, 13,
  15, 29, 42, 57, 63, 67, 72 and 77 give them. Test one pickup of each script
  shape, and confirm that one party can collect the 20 that Ellinger's four
  stages take.

## Rules

- A defect found in Part B that blocks progress is fixed here. One that
  touches the save format, random draws or scheduling is a Tier A fix and
  gets an independent review before it lands.
- If a fix needs a new save format, stop and amend this plan first.
- Behavior kept from the original goes to
  [original quirks](original-quirks.md) in the same change.

## Acceptance

- Every Part A box is fixed or closed with evidence that it cannot happen.
- The Part B tests pass, and mutations of a grant, a requirement and a save
  field each make them fail.
- Both complete original-data suites pass without skips, on Windows and on
  Linux, and CI passes.
- One short maintainer session: Part A's visible fixes, then steps 6 and 7
  with the party the test produced.

## Still open for 1.0 after this milestone

The released packages on a physical Steam Deck and through Proton, the
upgrade of a 0.20.1 profile, the independent documentation reviews and the
maintainer's acceptance of save compatibility.
