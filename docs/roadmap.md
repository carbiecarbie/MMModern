# MMModern - Roadmap

**[M122 — Known defects and the untested quest chain](milestone-122-plan.md)
is the latest completed and accepted milestone.** No milestone is active.
[Project status](project-status.md) describes what is playable now;
[project history](project-history.md) records each completed milestone.
Reference provenance belongs to [dependencies](dependencies.md).

The project's goal is a **faithful reimplementation** of the original games
(see [AGENTS.md](../AGENTS.md)). Original behavior stays the default.
Approved quality-of-life options are off unless the player enables them.

## Where we are

<a id="current-planning-state"></a><a id="m28---durable-bounded-encounter-completion-and-revisit"></a><a id="approved-m33-m35-arc"></a>

The latest public release is [0.21.2](https://github.com/carbiecarbie/MMModern/releases/tag/v0.21.2).
The English World of Xeen CD edition runs on Windows, Linux and Steam Deck.
Players can opt into the old-games.ru Russian translation, a game controller
or either CRT profile. All three endings work. The [campaign pilot](milestone-118-plan.md)
follows a new party from Vertigo to Castleview and back. Jethro's quest
survives a restart. Separate tests carry a party through the three endings
with travel and some prerequisites supplied. [M122](milestone-122-plan.md)
takes one party through every step from the Soul Box to the World altar.
Earlier wins and rewards survive. A full campaign from New Game with one party remains unverified.

## Towards 1.0

Keep the current games, editions and platforms fixed during stabilization.
Prioritize failures that prevent starting, continuing or finishing a game.

[M122](milestone-122-plan.md) settled the known defects and tested the quest
chain from the Soul Box to the World altar (accepted 2026-12-26). The
maintainer chose these high-risk transitions over one party's complete
campaign, so the 1.0 notes will name that limitation. Release 0.21.2 carries
its fixes.

Windows and Fedora both resumed v26 saves from all six Windows releases
from 0.16.0 through 0.20.1 with matching CD archives. The maintainer approved
the rule for 1.x (2026-12-26): every 1.x version opens saves from 0.16.0 onward
and from earlier 1.x versions, with matching game data. A [collection of frozen
saves](development.md#save-collection) checks it in every complete test run.

The maintainer accepted the checks of the 0.21.1 packages on a physical Steam
Deck, natively, through Proton and as an upgrade of a 0.20.1 profile
(2026-12-26). The Deck's logs confirm the native save and reload. They do not
show a save under Proton or the upgraded profile opened on screen. Still open
for 1.0: a documentation review by independent readers.

Release 1.0.0 after the maintainer accepts the campaign evidence, both the
Windows and Linux suites and CI pass, the distributed packages work and no known
defect blocks launching, retaining progress or finishing. Document remaining
limitations.

Development continues after 1.0. The maintainer will set the goals of a later
1.5 then, looking at visuals, quality of life and the interface.

## Completed arcs

M1-M43 built the foundations one narrow certified slice at a time; M44
removed that machinery, and since then whole maps load from the original
resources. The arcs stay here for their step numbers, which plans cite.

### Closing Vertigo and the first release (M44-M66)

<a id="near-term"></a><a id="deferred-presentation-work"></a><a id="next-milestones"></a>

M44-M64 made input, menus and presentation original, admitted the whole of
Vertigo, moved to the CD edition's data (M53) and ended with the first
public releases,
[v0.1.0 and v0.1.1](https://github.com/carbiecarbie/MMModern/releases). The
maintainer declined an opt-in faster movement option.
[M65](archive/milestone-65-plan.md) then added
[the coverage report](coverage.md), and [M66](archive/milestone-66-plan.md)
cut the complete test suite from 29 minutes to about 3.

### Finishing the game's systems (M67-M94)

<a id="next-arc-finishing-the-games-systems"></a>

This arc implemented each mechanic once instead of map by map, and release
0.10.0 delivered Clouds of Xeen from a new game to its ending.

| Step | Milestones | Result |
| --- | --- | --- |
| 1. Equipped item contributions | [M67](archive/milestone-67-plan.md) | Release v0.1.2 |
| 2. Monster abilities | [M68](archive/milestone-68-plan.md) | Release v0.1.3 |
| 3. Generic per-map state | [M69](archive/milestone-69-plan.md) | Per-map save state |
| Item generation | [M71](archive/milestone-71-plan.md) | Original makeItem draws for every source |
| 4. World Events, Clouds | [M70](archive/milestone-70-plan.md) | Darkside-only operations came with the Darkside arc |
| 5. Terrain and simple services | [M72](archive/milestone-72-plan.md) | |
| 6. Spells | [M73](milestone-73-plan.md)-[M76](milestone-76-plan.md) | All 76 Clouds spells |
| 7. Combat Equip and Use, missing screens | [M77](milestone-77-plan.md) | |
| 8. Opening areas | [M78](milestone-78-plan.md) | Every Clouds map and travel path; Mountaineer and Pathfinder as DOS |
| 9. Services of the other towns | [M79](milestone-79-plan.md) | Each town with its original values |
| 10. Entrance scenes and the Arena | [M80](milestone-80-plan.md) | Pyramid and Darkside-key entrances came with Darkside |
| 11. Monster treasure | [M81](milestone-81-plan.md) | Original drops; pending treasure in the running program |
| 12. Audio (Tier A) | [M82](milestone-82-plan.md), [M83](milestone-83-plan.md) | CD OPL3 music and effects, voices, CD speech, Text off |
| 13. Event dispatch as in DOS (Tier A) | [M84](milestone-84-plan.md), [M85](milestone-85-plan.md), [M86](milestone-86-plan.md) | Events rerun after every input; four presentation gaps |
| 14. Inn, recruiting and creation | [M87](milestone-87-plan.md), [M88](milestone-88-plan.md) | Party of one to six; Create and Delete |
| 15. Clouds scripted kills and map rules | [M89](milestone-89-plan.md) | Lord Xeen, the Scepter and the quest death hooks |
| 16. Clouds verification sweep | [M90](milestone-90-plan.md) | Megacredits to Lord Xeen confirmed; no content gap |
| 17. Cutscene presenter and Clouds intro | [M91](milestone-91-plan.md) | Read from the installed `WORLD/XEEN.EXE` |
| 18. Clouds ending and score | [M92](milestone-92-plan.md) | Clouds finishable; win kept in `settings.ini` |
| 19. Other sound devices (Tier A) | [M94](milestone-94-plan.md) | AdLib, Sound Blaster and MT-32 from `XEEN.CFG`; the rest silent with a notice |
| 20. Startup and the Darkside intro | [M93](milestone-93-plan.md) | Full story until watched, then the logos |

Step 19 left the Canvas/GS, PC speaker, Wave Blaster and TAP-10 music and
five digital drivers silent with a notice, their open questions recorded in
the [M94 plan](milestone-94-plan.md#scope). A switch between devices while
playing would be an opt-in approved deviation (maintainer, 2026-10-21).

### Release quality and the Darkside start (M95-M101)

<a id="next-arc-release-quality-and-the-darkside-start"></a>

A next-steps analysis (2026-10-28) chose to make the finished Clouds
sturdier and easier to test before Darkside began, in five steps:

1. Clouds audit: release 0.10.1 fixed its save defect, and
   [M95](milestone-95-plan.md) turned its invariants into tests.
2. DOS save investigation: picked chests stay open
   ([M96](milestone-96-plan.md), save v22), a developer tool exports DOS
   saves ([M97](milestone-97-plan.md)) and a Cartographer party marks its
   cell at every arrival ([M98](milestone-98-plan.md)). Importing DOS saves
   waits for policy decisions.
3. 4:3 picture ([M99](milestone-99-plan.md)), square pixels as an opt-in.
4. Launcher, sound setup, log and issue template
   ([M100](milestone-100-plan.md)).
5. Darkside start ([M101](milestone-101-plan.md)): both sides' state, save
   v23 and the Pyramid between the sides.

### Darkside arc

<a id="medium-term-darkside-and-world-of-xeen"></a>

A research pass (2026-10-31) compared every remaining Darkside gap with the
pinned reference. Each step started with a Part 0 of DOS program analysis,
because the reference was wrong in comparable Clouds cases (M80).

| Step | Tier | Result |
| --- | --- | --- |
| 0. Maintenance (`5e4f685`) | B | Spawn onto Darkside outdoor maps and Skyroads; outdoor wall 5 needs Mountaineer on Darkside; Ali Baba's chest lock recorded as a reference difference |
| 1. Darkside towns ([M102](milestone-102-plan.md)) | B | Every town service, and the Tower, Dungeon and Dwarf town scenes. Done 2026-10-31 |
| 2. Darkside Events ([M103](milestone-103-plan.md)) | B | Every Event instruction of the ordinary Darkside maps. Done 2026-11-01 |
| 3. Mixed World of Xeen maps ([M104](milestone-104-plan.md)) | A | Darkside maps 113-128, FlipWorld, the Darkside-key entrances and Town Portal from them. Done 2026-11-01, save v24 |
| 3a. Last mixed-map Events ([M105](milestone-105-plan.md)) | B | World flag 128 on map 116 and DisplayLarge on map 121. Done 2026-11-01 |
| 4. Darkside and World wins, Darkside ending ([M106](milestone-106-plan.md)) | A | Opcodes 57 and 58, the ending mirror words, the won states, the title replay rows and the Darkside presentation. Done 2026-11-02, save v25 |
| 5. World ending presentation ([M107](milestone-107-plan.md)) | B | The `XEEN.EXE` World ending after the win, `genesis` and the W replay. Done 2026-11-02 |

[M111](milestone-111-plan.md) (Tier A, accepted 2026-11-04) then made a
refused Event discard the whole Event
([approved deviation](original-quirks.md#dev-event-presentation-abandon))
and made physical spells after a Xeen Slayer Sword attack ignore physical
resistance, as in DOS.

### After the Darkside audit

A Darkside fidelity and integration audit (2026-11-02) ran every Darkside
Event cell twice, with saves, loads, trips away and keys pressed during
waits. It found two hangs, fixed in `a6949b7`, and stale or missing
documentation, fixed in `8e52743`. Its follow-up is done: a maintenance
round (`b75e050`: Darkside Create at level 5, a notice where a presentation
error blocked input, the Event instruction limit, the Darkside CD tracks and
the Quest Items title order), the audit invariants as tests
(M108, [plan](milestone-108-plan.md)), the Desert Paladin stone copies kept
as an original bug ([details](original-quirks.md#sv-pin-data-patches)) and
release 0.15.1 (2026-11-02).

## Later goals

GitHub CI ([M109](milestone-109-plan.md)), the Russian translation
([M110](milestone-110-plan.md)), Steam Deck and native Linux
([M112](milestone-112-plan.md)–[M114](milestone-114-plan.md)), controller
support ([M115](milestone-115-plan.md)) and the two optional CRT profiles
([M116](milestone-116-plan.md), [M117](milestone-117-plan.md)) have shipped.

These ideas are outside 1.0 and carry no release commitment.

- Other platforms, including [macOS](https://github.com/carbiecarbie/MMModern/pull/3),
  and other language editions.
- Studying the community [MM3 conversion](https://github.com/hooby3dfx/mm345-conversion),
  [mod support](https://github.com/carbiecarbie/MMModern/issues/6) and tools.
  [Real 3D rendering](https://github.com/carbiecarbie/MMModern/issues/5)
  is a separate community experiment.
- Swords of Xeen, a standalone game with its own data and rules. Support
  would need a separate game profile, DOS evidence and a Tier A save decision.
- DOS save import, support for older save formats, additional sound drivers,
  switching devices during play, optional interface changes and further
  test speed improvements.

## Review cadence

<a id="replanning-and-review-cadence"></a>

Revisit this roadmap after each milestone closes, using what play-testing showed.
Replan earlier if a milestone reveals that its scope is wrong, that whole-map
admission needs a missing foundation, or that maintainer priorities changed.
Roadmap approval does not authorize implementation; the maintainer starts each
milestone explicitly.
