# Milestone 120 — Save compatibility

**Tier A. Status: completed and accepted by the maintainer (2026-12-12).**
The [current reader](../src/formats/xeen/XeenSaveFormat.h) keeps save
v26, Journey schema 9 and content 14. The 0.x policy of
a single format applied then; the [rule for 1.x](../AGENTS.md#save-compatibility)
replaced it on 2026-12-26. See the [player guide](player-guide.md#saves) for backups,
slot replacement and recovery.

## Saves from published releases

The envelope records only the format. To establish the origin, we used
the [published Windows ZIP](https://github.com/carbiecarbie/MMModern/releases)
for each release below. Each run linked the tag commit, package and
executable hashes, language, host and CD archive fingerprints to the
original file's SHA-256.

| Release | Tag commit | Published desktop builds |
| --- | --- | --- |
| 0.16.0 | `5701a95c7424` | Windows |
| 0.17.0 | `be8837e1a41f` | Windows |
| 0.18.0 | `1687c4f35406` | Windows, Linux |
| 0.19.0 | `c83ff6d2e281` | Windows, Linux |
| 0.20.0 | `ea83935d0fe8` | Windows, Linux |
| 0.20.1 | `d53ab01445fb` | Windows, Linux |

In each release we started a new party, walked one step west in Vertigo
and saved through the panel. We reloaded a copy in that release and
turned north at (17,4). Both current readers repeated the turn, used Save As and
resumed the new slot in a fresh process. All 12 reads passed, including
a Cyrillic slot name in CP866. Earlier formats, imports from DOS or
ScummVM and loading new saves in older releases remain outside scope.

## Current saves in both directions

Each native build started with named slots. The [restart test](../tests/XeenSaveCompatibility.cpp)
used the panel or the game's automatic write. The [offline comparison](../tools/save_compatibility.py)
checked each of the 12 peer reads against the producer's own restart
from those exact bytes.

- With 12 Energy Disks supplied, Ellinger took five per visit and
  advanced Kalindra's restoration one stage at a time. The keyed tower
  entrance preserved the key and the FlipWorld exit returned the party to
  Clouds. Both continuations matched uninterrupted play.
- With an inactive character supplied, Delete saved the changed roster
  inside the Inn. Load opened the menu without another day or fee. Exit
  saved the active party at the tavern door before the return pass.
- The [M119 prerequisites](milestone-119-plan.md#progression-and-saves)
  supplied travel, levitation, Corak and the Sleeper awards. The three
  automatic saves kept earlier wins, the Scepter and the Cube as earned.
  Alamar granted award 75 and 5,000,000 XP once per active member.

## What the comparison checks

The [dump](../tests/XeenSaveDump.cpp) checks canonical encoding. Raw
restore disallows capture during preflight and reproduces the original
bytes after publication. The test then compares the first frame, the
[entry pass](rules/world-events.md#event-dispatch) and subsequent actions
using controlled clocks and a fixed seed for cosmetic monster animation.
The saved gameplay RNG remains independent.

Arrival can mark the Cartographer's cell. At the first Castleview arrival
after Alamar, the local Event grants the orb and disables its four records.
Two NPC animation draws occur before the dialogue ends. Monster positions
and lifecycle persist. HP and activation are rebuilt on arrival, and
pending treasure stays outside the file.

## Recovery and validation

A long diagnostic could overflow the original message window and end the
session. The panel and Inn now keep technical details in the log when a
short notice is needed. If the directory becomes inaccessible during
Save As, the panel protects the affected slots and allows a retry.

Tests cover malformed files, mismatched archives, replacement during
revalidation, a decodable song outside the eligible music rows, disk full,
short writes and cleanup failures. Before replacement, failure preserves
the old bytes or an empty slot. A failure reported after replacement
leaves the complete new file. Retries preserve progress and rewards.

Independent plan and implementation reviews passed. The unchanged
[M113 audit](dependencies.md#offline-m113-save-audit) matched 24 cross-reads,
with five exact F9 restarts and seven expected refusals in each direction.
The complete Fedora and Windows suites each passed 427 tests. The
maintainer verified recovery from a failed panel Load in Vertigo and
resumed the party from another slot.
