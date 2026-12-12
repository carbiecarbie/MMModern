# Milestone 118 — One party from Vertigo to Castleview and back

**Tier B. Status: completed and accepted by the maintainer (2026-12-12).**
The [campaign pilot](../tests/XeenCampaignPilot.cpp) tests the existing game
with original data. Save v26, Journey schema 9 and content 14 are unchanged.

## Route

1. Start an Adventurer game from the title screen and name a slot. The six
   original level-one characters start in Vertigo (Clouds 28) at (18,4) West.
2. Walk to (15,0) South and leave town. Use the Pyramid on Clouds 23 at
   (8,10) North to reach Castleview (Darkside 29) at (25,21) North.
3. Speak to Jethro at (22,24) West. Acknowledging his message sets Darkside
   quest flag 16 and leaves the Clouds quest bank unchanged. Once exploration
   resumes, save to the same slot through the control panel.
4. Fight the goblin on the way to the Castleview Pyramid at (26,24) North.
   Return to Clouds 23 at (8,10) North and check Jethro's quest in the journal.

## Restart comparison

The test continues from the save in the same process, then repeats the return
trip in a fresh process through Load Game on the title screen. Both runs use
the same inputs at the same relative times. Loading restores monster HP and
clears wake state. The goblin starts awake in continuous play and asleep on
Load. In both cases, the party defeats it and each member earns 332 XP.

The test compares the first frame's state with the slot and compares
serialized snapshots at each quiet stop on the return trip. These cover the
party, inventory, both quest banks, map changes, time and random state.
A mismatch reports the input and location and uses the save dump to identify
the first differing field.

## Results

- `xeen_campaign_pilot` is a process test that requires original data. It uses
  dummy SDL drivers, an isolated player folder, controlled clocks and a
  fixed seed. All progress comes from player inputs. The game initializes
  the party, runs combat and Events, renders the screens and writes the slot.
- With seed 1 the pilot passed three times on each platform without retries.
  The complete Fedora and Windows suites ran sequentially on the same source
  snapshot and each passed all 425 tests.
- The two routes took 53 inputs from New Game and 16 from Load Game,
  including the same 12 return inputs over 65 BIOS ticks. The pilot covers
  one fight and one quest. It leaves long-term party development and the
  paths to the three endings untested with a single party.
- The maintainer confirmed both play-tests on 2026-12-12, including the
  Pyramid crossing, the restored quest and its journal entry back in Clouds.
