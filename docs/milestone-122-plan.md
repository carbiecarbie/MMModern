# Milestone 122 - Known defects and the untested quest chain

**Tier B. Status: completed and accepted by the maintainer (2026-12-26).**
Implemented in `e9b2e30`, not released yet. Towards
[1.0](roadmap.md#towards-10). Save v26, Journey schema 9 and content 14 are
unchanged.

## Scope

Leave no known defect that stops a player from launching the game, keeping
progress or finishing, and test the story steps between the three endings
that earlier tests supplied ready-made.

The maintainer chose the high-risk transitions over one continuous campaign
from New Game. The 1.0 notes must state that no single party has been
verified from New Game through all three endings.

## Part A - Known defects

A source audit (2026-12-24) listed 76 defects by reading only. Four ended the
session and were fixed in `cfa7428`. None of the remaining game or build
defects stops launching, saving or finishing. Fixed here:

- A `window.ini` that cannot be replaced is reported instead of lost silently.
- After a failed launch, the setup screen opens its error page at the heading
  and exit code.
- On Windows, only errors 112 and 39 are described as a full disk.
- A trailing slash in the home folder no longer leaves the user name in the
  log and the diagnostic report.
- Remove on a Misc item does nothing and clears the row, as in the original
  ([quirk](original-quirks.md#sv-remove-misc)). The next key, even one already
  queued, works.

The suspected loss of the death scene after a defeat during a Super Shelter
rest started from an item does not happen (`shelterDefeat`,
`XeenTravelSpellOriginalTests.cpp`). Three tests that could hide a save or
defeat regression now check their result: `headFlagsWire`, the Eradicate
session and the M44 restart. The remaining low-severity audit items and its
code removals stay out of 1.0.

## Part B - From the Soul Box to the altar

The original scripts grant the final items and awards in this order (Darkside
maps):

| Step | Event | Requires | Gives |
| --- | --- | --- | --- |
| 1 | 29 `(25,21)` | - | quest item 52 |
| 2 | 86 `(6,9)` W, first visit | - (takes item 52) | flag 170, award 81 |
| 3 | 37 `(10,14)` E | - | Soul Box (77) |
| 4 | 87 `(4,8)` W, two visits | flag 170 to enter map 87; Soul Box | game flag 169, award 80; Soul Box with Corak (78) |
| 5 | 86 `(6,9)` W, second visit | flag 169 | award 45, quest item 39, flag 117 |
| 6 | 25 `(3,12)`, 26 `(12,12)`, 27 `(12,3)`, 28 `(3,3)` | award 45 | awards 61, 62, 63, 64 |
| 7 | 51 `(2,13)` N | Soul Box with Corak | Darkside win, Cube of Power (53) |
| 8 | 129 `(13,15)` | Scepter, Cube, awards 61-64 on the first member | World win |

Quest item 52 is not a requirement: the original takes it without checking,
and its counter [wraps](original-quirks.md).

- `soulBoxToAltar` (`XeenEndingTests.cpp`) takes one party through steps 1-8.
  Only the Scepter and the travel between sites are supplied. It reloads
  before every visit and covers refusals, repeats and a changed party order.
- `finalGates` (`XeenDarksideTests.cpp`) covers the passages and gates of the
  maps involved, and `energyDisks` the twenty Energy Disk sites, which give 25
  disks. Ellinger's four stages take 20.
- No defect that blocks progress was found.

## Validation

- Mutations of a grant, a requirement and a save field each made the Part B
  tests fail.
- Both complete original-data suites passed 428/428 without skips, on Windows
  and in Ubuntu under WSL 2, from identical files. CI passed at `e9b2e30`.
- An independent review of the changes led to five important corrections, one
  of them in the game: Remove dropped a key already queued.
- The maintainer's Windows session passed on 2026-12-26: Remove on Misc items,
  the Alamar win and the World win.
- The setup error page and the log paths were checked in the running Linux
  build only. The `window.ini` report and the disk-full text rest on automated
  tests.

## Still open for 1.0

The released packages on a physical Steam Deck and through Proton, the
upgrade of a 0.20.1 profile, the independent documentation reviews and the
maintainer's acceptance of save compatibility.
