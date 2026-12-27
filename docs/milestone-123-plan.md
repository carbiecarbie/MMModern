# Milestone 123 - Fidelity sweep

**Tier B. Status: tasks done, awaiting the maintainer's play-test and acceptance;
started by the maintainer on 2026-12-26.**
Step 1.1 of [the road to 1.5](roadmap.md#15-fidelity). Save v26, Journey
schema 9 and content 14 stay unchanged.

## Goal

Find signs of something clearly wrong by comparing MMModern with the DOS game,
and correct what a player would notice. The sweep runs once. It does not try to
prove the game identical to DOS: speed and sound varied between PCs.

A correction that would touch the save format, random draws, timing or an owner
is Tier A: this plan is amended and reviewed first.

**Amendment (2026-12-27).** Two corrections change the interval of an existing
random draw or whether a later one happens: Luck in the Physical save, whose draw
is `1..V + 20` with a larger `V`, and Insect Spray's miss, which draws nothing. No
new kind of draw is added, and the generator and its saved state are untouched, so
an older save loads exactly. From there a fight can differ: a saving throw that
now succeeds can skip or add the draws that depend on it, as in DOS. Both were
implemented before this amendment; the second independent review covered them as
Tier A.

## Tasks

1. **Original program.** Check the rules marked "Reference only" in
   [the rules](rules/README.md) that a player feels, by static analysis of
   `WORLD/XEEN.DAT`: combat first, then items and shops, magic, and time.
   Record each settled rule with its offsets and update its evidence label.
2. **Side by side.** Try to drive DOSBox automatically from an exported save.
   If it works, repeat the same steps in both games in a town, a fight, a shop,
   a rest and a dungeon. Compare fights by rules and ranges: DOS mixes the clock
   into its draws. If it does not, report what a manual comparison would add.
3. **Whole campaign.** Take one party from New Game to the three endings by
   player inputs only. A controlled clock, a fixed seed and reading the game's
   internal state to decide are allowed; supplying progress is not.
4. **Corrections.** Fix, with evidence and a test, what a player would notice.
   Write down small differences. Put the ones nobody can prove in one list for
   the maintainer.

An investigation that costs a lot for a small gain stops and is offered to the
maintainer as an accepted difference.

## Findings so far

All four tasks are done. The [evidence table](rules/evidence.md#m123-rules-a-player-feels)
lists what the original confirms, the DOS corrections and what stays unsettled.
DOSBox is driven automatically from an exported save, by a private script outside
the repository.

Corrected against DOS: weak hits, Speed 0, Luck in the Physical save, empty item
categories, Equip on a worn item, Bronze prices, window sizes, centered text and
the Text-off NPC window ([quirks](original-quirks.md#fidelity-sweep-corrections-m123)),
and Insect Spray's miss. MMModern's own defects, also corrected:

- The Training and Quick Fight windows showed each other's icons on their two
  buttons.
- In Darkside services, a key or click could be lost while the picture animated:
  drawing the shopkeeper's random pose retired the menu frame before the next one
  was shown. `XeenEventFlow::pulseServiceArt` now keeps it. No draw, order or time
  changed.

**Whole campaign (2026-12-27).** One party went from New Game to the Darkside,
Clouds and World endings in 92 stages, each loading the save the previous one
left, on Adventurer with seed 1 and a controlled clock. All progress came from
player inputs. The last save has the three wins. Nothing blocked the campaign and
no save was refused. The oddities it met were checked against the original scripts
and the recorded rules, and none is a defect. The automatic player is on the local
branch `m123-campaign`; its orders and saves are private.

The run does not show everything. The party reached levels 50 to 89 through
fountains and training, so it says little about how hard fights are. It covers the
route to the endings, not every quest or map, and was not replayed in one go.

## Acceptance

- Every player-facing "Reference only" mark in the four chapters is confirmed,
  corrected or listed as unsettled with its reason.
- The five side-by-side stretches are compared, or the report says why not.
- The campaign reaches the three endings with one party, or the report names the
  exact step where it stopped and why.
- Each correction has DOS evidence, a test and an entry in
  [original quirks](original-quirks.md).
- Both complete suites pass, the game change has its independent review, and the
  maintainer play-tests what no cheaper check settles.
