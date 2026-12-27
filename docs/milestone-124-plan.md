# Milestone 124 plan - Enhanced mode

**Tier A. Status: design and sketches approved by the maintainer on 2026-12-27;
implementation not authorized.** Step 1.2 of the [road to 1.5](roadmap.md#15-enhanced). Everything
below comes from reading the code at `b5c9ed4`; nothing was built or run.

Tier A because drag, double click and right click change the shared SDL input
loop, which also decides when the game's own passes run, as in
[M115](milestone-115-plan.md), so the plan gets an independent review before any
implementation. Save v26, Journey schema and content stay: nothing here is game
state.

## Goal

With one switch, the whole game except typed names and words can be played with
the mouse, without selecting before acting, and the player sees the damage, the
item details and the active spells. It keeps the game's current look. Original
stays the default and does not change by one pixel, key, tick or random draw.

## Decided by the maintainer

1. One Original/Enhanced switch. Enhanced comes complete; only the damage numbers
   and the mouse hints turn off separately.
2. Items are dragged by name, without selecting first.
3. Equipment can be compared outside a shop.
4. Full details of any carried item are free. The smith's Identify stays and
   matters only in Original.
5. The damage of each hit is visible.
6. Keys keep working in both modes and both use the same save. Preferences live in
   the settings files. Rules, random draws, game time and original art stay.
7. Sketches are approved before programming (done). One play-test at the end.

## Approved design decisions

Approved with the sketches on 2026-12-27. The sketches contain original art, so they
are kept outside Git.

| # | Subject | Decision |
| --- | --- | --- |
| 1 | Switching while playing | Shift+F11 in either mode, plus an Interface line in the Control Panel shown only in Enhanced, so the Original panel stays identical. Also in the launcher and the Linux setup screen |
| 2 | Item gestures | Drop on the owner equips, on another member gives; double click equips or removes; dropping elsewhere cancels. In Miscellaneous a double click does nothing, so no charge is spent by accident |
| 3 | An item in the way | Swap by itself when only one choice exists, including a two-handed weapon that displaces weapon and shield. With both rings or medals worn, keep the original message, because the game cannot know which to remove |
| 4 | Right click on an item | Details and comparison in one window; with it open, a portrait compares against that member. Also on the smith's wares before buying |
| 5 | Damage numbers | White over the monster, red over the portrait, about one second. Melee, shots, spells, traps and terrain; 0 when resisted completely, nothing on a miss; no healing numbers |
| 6 | Missing buttons | On the free stone strip above the arrows: Wait while exploring, Map and Auto in combat |
| 7 | Prompts with only a keyboard way out | An ESC button in each, a small number pad for Bank, Town Portal and Teleport, and a click that advances the story skip and score pages. Names, save names and Event words stay typed |
| 8 | Info | Two columns with the five missing effects and the line "Spells last until 5:00a or a rest" |

Smaller choices taken with the plan: hints appear after half a second; with a
controller, RT held drags and X in the Items window is the right click. Outside
item rows the right button keeps acting like the left one.

## What the mouse cannot reach today

Checked in the input tables and [controls](controls.md).

| Place | Keyboard only | Enhanced |
| --- | --- | --- |
| Exploration | Wait (W, and the Wait of Space) | Button |
| Combat | Map (M), automap (=) | Buttons |
| Spell or item "On who?", Who will, element choice, Lloyd's Beacon | Cancel | ESC button |
| Bank amount, Town Portal, Teleport | Digits, erase, confirm | Number pad |
| Intro and story skip, score and World opening pages | Escape or any key | Click |
| Names, save names, Event words and mirrors | Typing | Stays typed |
| Service failure and upgrade notices | Enter, Escape | Click |

Reachable another way, so left alone: Quests paging (Up and Down have buttons),
the smith's R, and duplicate Enter, Space and letter shortcuts. Host keys
(Alt+Enter, F11, Ctrl+Q), F9 and the hidden panel clocks are not player actions of
the interface. The Russian program has no key for Wait or the combat Map; the
buttons give it both.

## Design

1. **Settings.** `interface=original|enhanced`, `damage_numbers=on|off` and
   `mouse_hints=on|off` in `window.ini`, whose reader ignores unknown keys.
   `settings.ini` is refused as a whole when it has an unknown key, so an older
   version would lose the wins and the language. The defaults are `original`, `on`
   and `on`; the last two matter only in Enhanced. An older version that rewrites
   `window.ini` drops the keys, which returns to Original.
2. **Switching** takes effect at the next input boundary. It cancels a drag, closes
   the comparison and clears numbers and hints; it makes no gameplay pass.
3. **Gestures** belong to the SDL loop, active only in Enhanced and only over item
   rows the dialog declares. A press that moves more than a few pixels becomes a
   drag; otherwise it is today's click. Escape, the other button, focus loss or a
   dialog change cancels it. The loop counts double clicks itself (same row, time
   limit), so the mouse and the controller follow one path. The first click still
   acts at once, so nothing waits to find out whether a second one comes.
4. **The game does not run while the button is held**, as today: no idle, time or
   random draw. The dragged name, the lit portrait and the hint are host overlays
   drawn like the cursor and the F11 label, outside the game's frame. The label
   (Equip, Give or the reason it cannot) comes from a query that changes nothing.
5. **Item actions** use the existing owners. A gesture arms the same selection
   certificate as today and calls the same equip, remove and transfer functions, in
   combat through the combat inventory change. Cursed, class, full-pack, combat and
   Inn refusals and their messages stay. Miscellaneous items are given, never
   equipped.
6. **The automatic swap** is prepared whole and published once: every displaced item
   is checked first (cursed, limits), and one refusal leaves everything as it was.
   `xeenSetEquipment` reports only the first conflict, so the preparation repeats
   until none is left. No partial swap can be saved.
7. **Comparison** reuses the values behind the smith's details, split from their
   text. Broken and cursed items show what they really contribute. Opening it spends
   no gold and no time. Class letters show who can use the item.
8. **Damage numbers** are a separate cosmetic list (value, place, start), fed where
   the result is already published, never read back by rules and never saved. The
   original splat cannot carry them: it ignores spells, purely elemental hits and
   kills. They expire on the presentation clock and extend no hold, so Quick Fight
   keeps its pace; a newer number on the same target replaces the older one. One
   number per attack is the damage applied after resistances, even above the
   target's remaining hit points.
9. **Buttons and hints.** The new buttons are drawn by the project in the stone
   style, with no original art copied, and send the existing Wait, Map and automap
   actions through the usual queue. ESC buttons reuse the resource the other
   dialogs draw. A hint shows the selected language's key, or only the name when
   that program has none.
10. **Text.** New words need English and Russian strings that fit the shorter Russian
    panel. The Russian ones are ours and are recorded as such.
11. **Info** reads the same party values as today. Its closing line states the normal
    [dawn and rest reset](rules/time-and-conditions.md#dawn-and-temporary-effects);
    Light can also run out earlier, so its remaining count stays visible.

## Parts

- **A - switch and items.** Settings, launcher, setup screen, Shift+F11, panel line;
  gestures; swap; details and comparison.
- **B - combat damage.** The list, its sources and the drawing over monsters and
  portraits.
- **C - missing buttons and information.** Wait, Map and Auto; ESC buttons; number
  pad; clicks in story and score pages; hints; Info.

The switch comes first because every other piece depends on it. Each part is
reviewed and passes the Windows suite before it is pushed. No part is released
alone: Enhanced comes complete.

## Risks

| Risk | Guard |
| --- | --- |
| The input loop changes Original | Gestures sit behind the switch; the existing input, scheduling and frame tests pass unchanged |
| A drag delivers a stale or duplicated action | Certificate checked at the drop; tests for dialog change, focus loss, second button and queued keys |
| A swap loses or duplicates an item | One prepared change; tests over every pair of slots, cursed items and full packs |
| Numbers slow or alter combat | Same seed and inputs in both modes end in the same state, clock and random position |
| Too much on a 320x200 screen | Sketches first; overlays never cover text being read |

If a part needs a save change, a new random draw or different game timing, stop
and amend this plan first.

## Tests

- **Unit:** settings round trip, missing and unknown keys; gesture recognition;
  every drop result; swap; comparison values against the smith's; number sources
  and expiry; hit areas of each new button, in English and Russian.
- **Guard:** the same recorded input in both modes gives identical saves, clock and
  random position. Original frames keep their digests.
- **Original data, end to end:** drag, give, swap and compare in and out of combat; a
  fight with melee, shot, spell and monster damage; every ESC button and number pad;
  a save made in Enhanced opened in Original and back.
- The complete Windows and Linux suites at the end; the `verify` skill before each
  part is called done.

## Play-test

One session after Part C, prepared as in [play-tests](playtests.md), with a
`Guia.md` that says for each item what to watch and why. Only what tests cannot
settle: whether drag and double click feel right with the mouse and the controller,
whether numbers are readable at the pace of a fight, whether hints help or annoy,
and whether the new pieces look like part of the game.

## Acceptance

- With `interface=original`, or no setting, nothing changes.
- In Enhanced, every row of the inventory above marked Button, ESC button, Number
  pad or Click works by mouse, and every key still works.
- Items are equipped, removed, given, swapped and compared without selecting first,
  under the original restrictions.
- Each hit shows the damage really applied, without changing the fight.
- Saves pass between the modes and stay format 26.
- Approved deviations are recorded in [original quirks](original-quirks.md) and
  [ScummVM differences](scummvm-differences.md); [controls](controls.md) and the
  [player guide](player-guide.md) describe the mode.
- Both suites pass and the maintainer accepts the play-test.

## Out of scope

Sound switch (1.3), picture and motion (1.4), new art or fonts, a larger resolution,
remapping, sorting or a shared inventory, selling by drag, on-screen letters, rule
or balance changes, and any change to the save.
