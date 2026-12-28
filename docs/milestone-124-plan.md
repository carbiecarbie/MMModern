# Milestone 124 - Enhanced mode

**Tier A. Status: completed and accepted by the maintainer (2026-12-27).**
Implemented in `35d355f` (Part A), `cad8c90` (B), `837aa5b` (C), `b61cc0c` (D) and
`fa26f05` (E), and released in
[1.5.0](https://github.com/carbiecarbie/MMModern/releases/tag/v1.5.0).
Step 1.2 of the [road to 1.5](roadmap.md#15-enhanced). Save v26, Journey schema and content are unchanged.

## Scope

One switch gives the whole game, except typed names and words, to the mouse, without
selecting before acting, and shows the damage, the item details and the active spells. It
keeps the game's look. Original stays the default and identical, with two approved
exceptions: Shift+F11, which was a second key for the picture filter, switches the mode,
and the Control Panel has an Interface line that does the same. Rules, random draws, game
time, original art and saves are the same in both modes. The deviations are in
[original quirks](original-quirks.md); [controls](controls.md) and the
[player guide](player-guide.md) describe the mode.

## Decisions of the maintainer

| Subject | Decision |
| --- | --- |
| Switch | Enhanced comes complete; only damage numbers and mouse hints turn off separately. Also in the launcher and the Linux setup screen |
| Items | Dragged by name: the owner equips, another member receives, elsewhere cancels. A double click equips or removes, and does nothing in Miscellaneous |
| Item in the way | Swapped when only one choice exists, including weapon and shield for a two-handed weapon. With both rings or medals worn, the original message stays |
| Details | Free for any carried item, with a comparison per member, also before buying. The smith's Identify matters only in Original |
| Numbers | Damage white over monsters and red over portraits, orange for a monster's natural 20, green for points really recovered by a spell |
| Buttons | Wait, or Map and Auto in combat, and a star that repeats the ready spell, on the stone strip. ESC buttons and number pads where only keys worked |
| Casting | The window opens on the list. A click shows the cost, a double click casts, a right click describes. Wheel and scroll bar |
| Spell descriptions | Damage and healing calculated for the caster, with the cost, also in the Guild. In Enhanced only, Deadly Swarm (40), Moon Ray (cures 1 to 30) and Star Burst (Fire) say what the game does |
| Info | Two columns with the five missing effects |

The sketches contain original art and are kept outside Git.

## Technical decisions

- **Settings** are `interface`, `damage_numbers` and `mouse_hints` in `window.ini`, whose
  reader ignores unknown keys. An older version that rewrites the file returns to Original.
- **Gestures** belong to the SDL loop, only in Enhanced and only over rows the dialog
  declares. Each carries the identity of what it was made on and does nothing if that
  changed. The game does not run while the button is held, as before.
- **Item actions** use the existing owners and limits. One preparer serves the label, the
  comparison and the swap; only a complete result is published, once.
- **Comparison** uses the character and combat rules, not the smith's nominal values. Its
  window, the descriptions and the dragged name are host drawings over the game's frame.
- **Numbers** are a cosmetic list fed where a result is already published, never read by
  rules or saved. Each injury has an identity, so it counts once. They extend no hold.
- **Casting with one action** runs the original steps in order, each with its own checks,
  and stops at the first refusal or question.
- **Spell amounts** are read from the values and draw bounds that the rules themselves
  use. They are nominal, before the target's resistance and limits. Spells that depend
  only on the target show no number.
- **Corrected descriptions** replace only the wrong words when the text is drawn. If the
  expected words are not there exactly once, the text stays as it is.

## Results

- Astra reviewed the plan, its amendments and the code of each part. Every confirmed
  finding was fixed; the fixes and a few small late
  changes were not reviewed again.
- Complete suites on the final code: Windows 437/437 and Linux (WSL) 437/437.
- Tests play the same actions with the original keys and with the new gestures and
  buttons, and compare the saved games, with their time and random position.
- The first play-test found one defect, the dark top of a dragged name's tall letters,
  which was fixed; the second found none. Parts D and E answer the maintainer's requests
  after them.

## Not covered

- A real controller was not tried; its paths have automatic tests.
- Heroism, Hypnotize and Create Food have inexact original descriptions, not about
  damage, and stay. The Russian translation calls the damage of Sparks energy instead of
  electricity; it also stays unless the maintainer asks.
