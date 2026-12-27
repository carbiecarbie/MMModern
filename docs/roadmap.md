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

The latest public release is [1.0.0](https://github.com/carbiecarbie/MMModern/releases/tag/v1.0.0).
The English World of Xeen CD edition runs on Windows, Linux and Steam Deck.
Players can opt into the old-games.ru Russian translation, a game controller
or either CRT profile. All three endings work. The [campaign pilot](milestone-118-plan.md)
follows a new party from Vertigo to Castleview and back. Jethro's quest
survives a restart. Separate tests carry a party through the three endings
with travel and some prerequisites supplied. [M122](milestone-122-plan.md)
takes one party through every step from the Soul Box to the World altar.
Earlier wins and rewards survive. A full campaign from New Game with one party remains unverified.

<a id="towards-10"></a>

## Release 1.0

1.0.0 closes the stabilization that began with 0.21.0. Games, editions and
platforms stayed fixed while failures that prevented starting, continuing or
finishing a game were removed.

- **Defects and quests.** [M122](milestone-122-plan.md) settled the known defects
  and tested the quest chain from the Soul Box to the World altar. The maintainer
  chose these high-risk transitions over one party's complete campaign and
  accepted that evidence (2026-12-26). The 1.0 notes name the limitation.
- **Saves.** Windows and Fedora both resumed v26 saves from all six Windows
  releases from 0.16.0 through 0.20.1 with matching CD archives. Every 1.x version
  opens saves from 0.16.0 onward and from earlier 1.x versions, with matching game
  data. A [collection of frozen saves](development.md#save-collection) checks it in
  every complete test run.
- **Steam Deck.** The maintainer accepted the checks of the 0.21.1 packages on a
  physical Deck, natively, through Proton and as an upgrade of a 0.20.1 profile
  (2026-12-26). The Deck's logs confirm the native save and reload. They do not
  show a save under Proton or the upgraded profile opened on screen.
- **Documentation.** The maintainer showed the player documentation to outside
  readers and accepted it (2026-12-26).

<a id="towards-15"></a>

## Towards 1.5

One last broad pass over the project, agreed with the maintainer on 2026-12-26.
It looks for faithful behavior that got lost, adds an optional Enhanced mode, and
improves sound and picture. This section is direction only: no milestone is
active, and each step becomes one or more milestones on the maintainer's word.
Points marked **(proposed)** are the planner's and stay open to change.

| Step | Content |
| --- | --- |
| First | [Lighter working rules](#15-rules), no release |
| 1.1 | [Fidelity sweep](#15-fidelity) |
| 1.2 | [Enhanced mode](#15-enhanced) |
| 1.3 | [Sound](#15-sound) |
| 1.4 | [Picture and motion](#15-picture) |
| 1.5 | [3D study](#15-closing) and a general review of the whole |

**For every step:**

- Original stays the default. Everything new is opt-in and recorded as an
  approved deviation.
- Rules, random draws, game time and original art stay as they are, except for
  fidelity fixes.
- New preferences live in the settings files. The original Efx, Music, Speech and
  Text choices stay in the save, and the
  [1.x save promise](../AGENTS.md#save-compatibility) holds.
- **Out of scope (proposed):** mods, other languages and editions, macOS and
  Swords of Xeen.

<a id="15-rules"></a>

### Lighter working rules

Approved by the maintainer. The first task writes them into the root, `docs/` and
`tools/` `AGENTS.md`; until then the current rules apply.

| Subject | New rule |
| --- | --- |
| Commit and push | Requested work is committed and pushed, to `main` too, once its checks pass. No separate authorization |
| Complete Windows suite | Before pushing a change to the game, build files that affect it included. A change only to tests, test tools or CI runs the affected tests and `ctest -L fast` |
| Complete Linux suite | At the end of each milestone, before a release, and for Linux-specific changes to the game. Linux-only tests run by themselves |
| Review | One Astra review before pushing a change to game code. Tier A also has its plan reviewed |
| Evidence | One line with the commit and the result. Full records (hashes, folders, counts) only for published releases |

Save compatibility, fidelity as the default, checking in the real game before
calling work done, and the maintainer's word for milestones, tags and releases
stay as they are. Known risk: a defect that shows only on Linux with original data
can wait until the milestone ends, because GitHub CI has no original data.

<a id="15-fidelity"></a>

### 1.1 - Fidelity sweep

The maintainer knows of nothing that feels wrong today. The goal is to find
**signs of something clearly wrong**, by comparing behavior. Proving the game
identical to DOS is not a goal: speed and sound varied between PCs.

1. **Original program.** Check the rules a player feels, combat first, among
   those marked "Reference only" in [the rules](rules/README.md) (almost 30 marks;
   some may be settled already). Leave the others unless a sign appears.
2. **Side by side.** Start DOSBox and MMModern from the same save
   (`mmodern_dos_export`), repeat the same steps and compare. Cover a town, a
   fight, a shop, a rest and a dungeon. A small trial first shows whether DOSBox
   can be driven automatically. DOS mixes the clock into its random draws, so
   fights are compared by their rules and ranges, not blow by blow. The exporter
   keeps [some fields at their New Game values](rules/dos-saves.md), such as the
   cells seen; those are not differences.
3. **Whole campaign.** An agent takes one party from New Game to the three
   endings, with nothing supplied. As in the [pilot](milestone-118-plan.md), it may
   use a controlled clock, a fixed seed and the game's internal state to decide,
   but all progress comes from player inputs **(proposed)**.
4. **Fixes.** Correct, with evidence, what a player would notice. Small
   differences are written down. Unprovable ones go to the maintainer in one list.

The sweep runs once and ends there. A costly investigation with a small gain is
offered to the maintainer as an accepted difference instead.

<a id="15-enhanced"></a>

### 1.2 - Enhanced mode

The interface depends on keyboard shortcuts and on selecting before acting. The
Enhanced mode keeps the look the maintainer likes, makes the whole game playable
by mouse and shows more information. A modern look would be a failure.

**Decided by the maintainer:**

- One Original/Enhanced switch. Enhanced comes complete; only the damage numbers
  and the mouse hints can be turned off separately.
- Items are dragged by name, without selecting first.
- Equipment can be compared outside a shop.
- Full details of any item a member carries are free. The smith's Identify stays
  and matters only in Original.
- The damage of each hit is visible.

**Proposed:**

- The switch is in the Windows launcher, the Linux setup screen and the game, and
  can change in the middle of a campaign. Both modes use the same save.
- Resting the pointer on a button shows its name and key in the game's font.
- Dropping an item on its owner's portrait equips it; on another portrait, gives it.
- A double click equips or removes. An item in the way is swapped automatically.
  Cursed items stay stuck and class limits still apply.
- A right click shows an item beside what is equipped, with gains and losses.
- Damage appears over the monster hit and over the portrait of the member hurt. One
  number per attack: the damage really taken, after resistances.
- Info also lists Bless, Heroism, Holy Bonus, Power Shield and Wizard Eye, which the
  original leaves out, and says when temporary effects end (05:00 or a rest).
- Wait, and Map and the automap during combat, have no button today and get one. The
  milestone starts by listing every other action the mouse cannot reach.

Keys keep working in both modes. Each new screen starts as a sketch that the
maintainer approves before programming.

<a id="15-sound"></a>

### 1.3 - Sound

Only devices that sound really different from each other are worth the work. In
this order:

1. **Quick switch during play**, by key and by an on-screen button, showing the
   device's name. It cycles through stereo FM, mono FM and MT-32 (when the ROMs are
   present), then each device added below. Similar devices stay in sound setup only.
   Find out whether the current song has to restart.
2. **Sound Canvas.** The synthesizer to use is still unknown.
3. **PC speaker.** The original driver plays effects only, no music.
4. **Wave Blaster and TAP-10, as research and last of all.** The maintainer wants a
   new attempt. The game's MIDI side is largely known
   ([device rules](rules/audio.md#other-original-sound-devices)); the sound of the
   boards, the Wave Blaster's data upload and the exact TAP-10 target are not. If it
   fails, 1.3 ships without them.

The five missing digital drivers are added only if one of these devices needs them.
Some original drivers, the PC speaker's among them, slow or freeze the
[DOS clock](rules/audio.md#clocks-and-the-bounded-mt-32-reference). The device chosen
does not change game time **(proposed)**; this needs approval as a deviation.

<a id="15-picture"></a>

### 1.4 - Picture and motion

**Filters.** The maintainer finds the two CRT profiles dated. Two new ones replace
them, still switched with F11:

- **VGA monitor:** soft, a light glow and a fine screen texture. VGA drew each of
  the 200 lines twice, so a PC monitor barely showed dark gaps between lines.
- **Stylized CRT:** more glow, curvature and atmosphere.

The starting point is the CRT effect of PSModern, which the maintainer approved,
recalibrated from a TV to a monitor. The maintainer picks the final look from
pictures of this game, side by side, before the filters are built in.

**Smoother motion.** An option, off by default, that adds pictures between the
existing ones. Original frames and game speed do not change.

| Motion | Approach | Difficulty |
| --- | --- | --- |
| Walking forward and back | Each wall, tree and monster slides and scales to its next place | Medium; floor and ceiling are the weak point |
| Turning and strafing | Both views slide together | Medium to high; the seam may show |
| Monsters and spells | In-between frames computed from two originals | High; arms and weapons may smear |

A throwaway trial comes first: a before-and-after video of a step, a turn and a
monster's attack. The maintainer approves each kind separately. Walking may ship
alone, with monsters left as in the original. In-between frames are generated on
the player's PC from their own files, since derived art cannot be distributed.

<a id="15-closing"></a>

### 1.5 - 3D study and review

The 3D view is a study only: a short demonstration and a recommendation, with no
promise of a feature. It starts from the [community experiment](https://github.com/carbiecarbie/MMModern/issues/5),
whose author stopped at floors and ceilings drawn in perspective and at sprites
that repeat. The step closes with a review of 1.1 to 1.4 working together.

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

These ideas carry no release commitment and are outside [1.5](#towards-15).

- Other platforms, including [macOS](https://github.com/carbiecarbie/MMModern/pull/3),
  and other language editions.
- Studying the community [MM3 conversion](https://github.com/hooby3dfx/mm345-conversion),
  [mod support](https://github.com/carbiecarbie/MMModern/issues/6) and tools.
  A 3D view is only [a study in 1.5](#15-closing).
- Swords of Xeen, a standalone game with its own data and rules. Support
  would need a separate game profile, DOS evidence and a Tier A save decision.
- DOS save import, support for older save formats and further test speed
  improvements.

## Review cadence

<a id="replanning-and-review-cadence"></a>

Revisit this roadmap after each milestone closes, using what play-testing showed.
Replan earlier if a milestone reveals that its scope is wrong, that whole-map
admission needs a missing foundation, or that maintainer priorities changed.
Roadmap approval does not authorize implementation; the maintainer starts each
milestone explicitly.
