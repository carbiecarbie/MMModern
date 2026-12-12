# Milestone 119 — Review by player impact

**Tier B. Status: completed and accepted by the maintainer (2026-12-12).**
The review added tests for World of Xeen CD. No gameplay defect was
reproduced in the cases reviewed. Save v26, Journey schema 9 and content 14
are unchanged.

## Progression and saves

- The [campaign pilot](milestone-118-plan.md) earns Jethro's quest and
  combat rewards from New Game. The longer Clouds and Darkside checks
  use [prepared parties](development.md#developer-test-saves) to reach
  specific Events. They supply such prerequisites as Megacredits, dolls,
  Energy Disks and cleared monster waves.
- After a five-disk payment to Ellinger, the next visit gives the same
  result with or without a reload. This holds both when the party can
  pay again and when it has too few disks. The first step in Castleview
  after a Pyramid crossing also matches across a reload.
  Comparisons cover inventory, both sides' flags, shared quest items,
  visited maps, time and random state. Monsters reload asleep at full HP.
  Pending treasure stays outside the save.
- The [ending tests](../tests/XeenEndingTests.cpp) carry the party from
  each forced save to the next ending. They start after Lord Xeen's defeat
  and supply travel between sites, levitation, Corak and the Sleeper awards.
  The party keeps the Scepter after the [Sixth Mirror](rules/cutscenes.md#clouds-ending-entry-and-save).
  Alamar defeats the party without Corak. With Corak, the party gets the
  Cube of Power and each active member gets award 75 and 5,000,000 XP once.
- The [World altar](rules/cutscenes.md#darkside-and-world-win-entry-and-save)
  takes nothing if the party lacks the Scepter or Cube, or if its first
  member lacks any one of awards 61–64. Earlier wins and rewards survive
  the next win, Load and a step. Title replays follow the separate settings
  even when the slot records the opposite wins.

## Other risks and results

- Checks covered interrupted Events, full packs, transfers, mixed-map
  entrances and returns, Inn changes, service charges, cancellations and
  retries. Linux setup and the Windows launcher command line reached the
  first step in Vertigo with controlled input. Separate checks covered
  queued keys, clicks, controller input, English and Russian prompts and
  captions without CD speech. The intermittent setup failure did not recur
  in five consecutive native window tests.
- Of the 43 [unclassified Clouds instructions](coverage.md#clouds-event-scope),
  42 have no physical caller and one follows a terminal Pyramid transfer.
  No CD script requests HowMuch. Choose123 serves 61 Darkside sites on
  31 maps. No encounter table, placement or effective Spawn uses the
  zero-HP Darkside monster record 0.
- The complete Fedora and Windows suites each passed 426 tests on the
  same source snapshot. The maintainer loaded the party in Castleview
  after two wins, took a step and confirmed the Scepter and Cube.
  A continuous campaign from New Game through all three wins with one
  party remains unverified.
