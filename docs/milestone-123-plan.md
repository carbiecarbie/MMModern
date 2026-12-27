# Milestone 123 - Fidelity sweep

**Tier B. Status: completed and accepted by the maintainer (2026-12-27).**
Implemented in `aabe07d` and released in
[1.1.0](https://github.com/carbiecarbie/MMModern/releases/tag/v1.1.0). Step 1.1 of
[the road to 1.5](roadmap.md#15-fidelity).
Save v26, Journey schema 9 and content 14 are unchanged.

## Scope

Find signs of something clearly wrong by comparing MMModern with the DOS game,
and correct what a player would notice. The sweep ran once. It did not try to
prove the game identical to DOS: speed and sound varied between PCs. A costly
investigation with a small gain was offered to the maintainer as an accepted
difference.

## Corrections

The [evidence table](rules/evidence.md#m123-rules-a-player-feels) lists what the
original program confirms, each correction with its offsets and what stays
unsettled. DOSBox was driven automatically from exported saves, by a private
script, and compared with MMModern screen by screen.

Corrected against DOS: weak hits, Speed 0, Luck in the Physical save, Insect
Spray's miss, empty item categories, Equip on a worn item, Bronze prices, window
sizes, centered text and the Text-off NPC window
([quirks](original-quirks.md#fidelity-sweep-corrections-m123)). MMModern's own
defects, also corrected:

- The Training and Quick Fight windows showed each other's icons on their two
  buttons.
- In Darkside services, a key or click could be lost while the picture animated.
  `XeenEventFlow::pulseServiceArt` now keeps the menu frame until the next one is
  shown. No draw, order or time changed.

**Tier A part.** Two corrections change the interval of an existing random draw or
whether a later one happens: Luck in the Physical save, whose draw is `1..V + 20`
with a larger `V`, and Insect Spray's miss, which draws nothing. No new kind of draw
was added, and the generator and its saved state are untouched, so an older save
loads exactly. From there a fight can differ, as in DOS.

## Whole campaign

One party went from New Game to the Darkside, Clouds and World endings in 92
stages, each loading the save the previous one left, on Adventurer with seed 1 and
a controlled clock. All progress came from player inputs. The last save has the
three wins. Nothing blocked the campaign and no save was refused. The oddities it
met were checked against the original scripts and the recorded rules, and none is a
defect. The automatic player is on the local branch `m123-campaign`; its orders and
saves are private.

The run does not show everything. The party reached levels 50 to 89 through
fountains and training, so it says little about how hard fights are. It covers the
route to the endings, not every quest or map, and was not replayed in one go.

## Results

- Two independent reviews by Astra; every confirmed finding was fixed.
- Complete suites on `aabe07d`: Linux 430/430. Windows passed except the four M44
  digests that the Luck rule changes; the maintainer approved the new values and
  the four then passed.
- The maintainer's play-test passed in all five items (2026-12-27).
- The maintainer accepted leaving the
  [unsettled points](rules/evidence.md#m123-rules-a-player-feels) as they are. None
  showed a sign of being wrong.
