# Milestone 121 — Release validation

**Tier B. Status: completed and accepted by the maintainer (2026-12-25),
with the exceptions below.** Released as
[0.21.1](https://github.com/carbiecarbie/MMModern/releases/tag/v0.21.1) from
`ab4bb88`. A visitor to the project page can install it or upgrade from
0.20.1 and keep playing World of Xeen CD. It keeps
[save v26, schema 9 and content 14](milestone-120-plan.md).
[Campaign coverage and release 1.0](roadmap.md#towards-10) remain separate.

## Results

- The README and player guide put package choice and backup advice first
  and explain automatic saves and recovery by version.
- [0.21.0](https://github.com/carbiecarbie/MMModern/releases/tag/v0.21.0)
  was a public preview from 2026-12-13. The maintainer's play-test of its
  packages passed, including Steam Deck.
- Four defects that ended the game session were fixed after the preview
  (`cfa7428`): Temple Heal with temporary Fire, Energy or Magic resistance,
  defeat after using an item outside combat, and Bash with
  [nobody able to act](original-quirks.md#sv-bash-nobody-able) or
  [at an indoor map edge](original-quirks.md#sv-bash-map-edge).
- The inventory transfer test could stall on Windows before sending its
  first key. It now queues the key as a player would (`ab4bb88`). The game
  did not change.
- Both complete original-data suites passed 427/427 at `ab4bb88` without
  skips, on Fedora and on Windows UCRT64. CI passed at the same commit.
- The Windows ZIP came from the tested executable. The AppImage came from
  the manual workflow at the same commit. In each package we started a
  party, moved, saved, closed the game and reloaded.

## Exceptions accepted by the maintainer

- The preview window closed on 2026-12-25, one day before its planned 14
  days. The open reports then were two mod requests from before the preview.
- The independent documentation reviews in the original plan have no
  recorded completion against the published packages.
- The 0.21.1 packages were not tested on a physical Steam Deck, through
  Proton, with a physical controller or as an upgrade of a 0.20.1 profile.
- Audio, filters and Russian text were not checked by hand again in the
  0.21.1 packages.
