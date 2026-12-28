# Milestone 124 plan - Enhanced mode

**Tier A. Status: design and sketches approved by the maintainer on 2026-12-27.
Parts A, B and C implemented and play-tested the same day; one defect fixed. Part D,
asked for after the play-test, approved with its sketches, reviewed and implemented the
same day; play-tested without defects. Part E, asked for after that, approved with its
sketches, reviewed and implemented the same day. Play-test of Part E and acceptance
pending.** Step 1.2 of the [road to 1.5](roadmap.md#15-enhanced). The
design of Parts A to C comes from reading the code at `b5c9ed4`, before anything was
built.

Tier A because drag, double click and right click change the shared SDL input
loop, which also decides when the game's own passes run, as in
[M115](milestone-115-plan.md), so the plan gets an independent review before any
implementation. Save v26, Journey schema and content stay: nothing here is game
state.

## Goal

With one switch, the whole game except typed names and words can be played with
the mouse, without selecting before acting, and the player sees the damage, the
item details and the active spells. It keeps the game's current look. Original
stays the default and does not change by one pixel, key, tick or random draw, with
one approved exception: Shift+F11, which today does the same as F11 (next picture
filter), switches the mode. Plain F11 keeps the filter. Part E adds a second one, a
button that turns Enhanced on.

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
| 1 | Switching while playing | Shift+F11 in either mode, plus an Interface line in the Control Panel, since Part E in both modes. Also in the launcher and the Linux setup screen |
| 2 | Item gestures | Drop on the owner equips, on another member gives; double click equips or removes; dropping elsewhere cancels. In Miscellaneous a double click does nothing, so no charge is spent by accident |
| 3 | An item in the way | Swap by itself when only one choice exists, including a two-handed weapon that displaces weapon and shield. With both rings or medals worn, keep the original message, because the game cannot know which to remove |
| 4 | Right click on an item | Details and comparison in one window; with it open, a portrait compares against that member. Also on the smith's wares before buying |
| 5 | Damage numbers | White over the monster, red over the portrait, about one second. Melee, shots, spells, traps and terrain; 0 when resisted completely, nothing on a miss. The first design had no healing numbers; Part D adds them |
| 6 | Missing buttons | On the free stone strip above the arrows: Wait while exploring, Map and Auto in combat |
| 7 | Prompts with only a keyboard way out | An ESC button in each, a small number pad for Bank, Town Portal and Teleport, and a click that advances the story skip and score pages. Names, save names and Event words stay typed |
| 8 | Info | Two columns with the five missing effects and the line "Spells last until 5:00a or a rest" |

Smaller choices taken with the plan: hints appear after half a second; with a
controller, RT held drags and X in the Items window is the right click. Outside
item and spell rows the right button keeps acting like the left one. A placement that no
approved sketch shows gets one, approved by the maintainer, before it is coded.

### Part D, asked for after the play-test

The maintainer asked for these on 2026-12-27 and approved sketches 19 to 22 the same day.

| # | Subject | Decision |
| --- | --- | --- |
| 9 | Healing | A green number over the portrait with the points really recovered by a spell, cast or from an item: 5 when 5 were missing and the spell heals 15. Nothing when none were recovered. Temples, fountains and rest show none |
| 10 | Critical hit | An orange number, instead of red, when the party takes a monster's natural 20. The party's own natural 20 only helps it hit, so its numbers stay white |
| 11 | Casting | The spell window opens on the list with the current spell marked. One click shows a spell's name and cost, a double click casts it, and a right click or Info shows the game's own description |
| 12 | Repeat | A star button on the stone strip casts the ready spell again with one click |
| 13 | Scrolling | The mouse wheel, and a scroll bar whose box can be held and dragged |

### Part E, asked for after the second play-test

The maintainer asked for these on 2026-12-27 and approved sketches 23 to 26 the same day,
with the button in the Control Panel and the cost also in the Guild.

| # | Subject | Decision |
| --- | --- | --- |
| 14 | Spell damage | The description of a spell shows its damage or healing already calculated for the caster, and in the Guild also the cost, for the member who would buy it |
| 15 | Wrong descriptions | In Enhanced, three original descriptions say what the game really does. Original keeps its text |
| 16 | A button for Enhanced | Original gets a button that turns Enhanced on, so that Shift+F11 is not the only way while playing. The second approved exception to Original staying identical. It is in the Control Panel, so the main screen of Original stays identical |

## What the mouse cannot reach today

Checked in the input tables and [controls](controls.md).

| Place | Keyboard only | Enhanced |
| --- | --- | --- |
| Exploration | Wait (W) | Button |
| Combat | Map (M), automap (=) | Buttons |
| Spell or item "On who?", Who will, element choice, Lloyd's Beacon | Cancel | ESC button |
| Other Options, difficulty, a new game whose save failed | Cancel (in the last, any click retries) | ESC button |
| Title menu | Escape hides the menu and shows the title picture | Click outside its buttons |
| Bank amount, Town Portal, Teleport, the Battle Master's level and count | Digits, erase, confirm, cancel | Number pad |
| Attribute exchange in Create, Russian program | The second attribute: its buttons send Latin letters that the program does not accept | The click chooses the attribute |
| Intro and story skip, score and World opening pages | Escape or any key | Click |
| Service failure notices | Enter, Escape | Click |
| Temple upgrade notice | Escape only | Click; it also ends by itself at the next pass |
| Names, save names, Event words and mirrors | Typing, with its Enter and Escape | Stays on the keyboard |

Reachable another way, so left alone: Quests paging (Up and Down have buttons),
the smith's R, and duplicate Enter, Space and letter shortcuts. Space joins two
actions in one input, interacting and then waiting; the mouse has both, as a click on
the view and the Wait button, but as two inputs, so the combination stays a keyboard
shortcut. Host keys
(Alt+Enter, F11, Ctrl+Q), F9 and the hidden panel clocks are not player actions of
the interface. The Russian program has no key for Wait or the combat Map; the
buttons give it both.

## Design

1. **Settings.** `interface=original|enhanced`, `damage_numbers=on|off` and
   `mouse_hints=on|off` in `window.ini`, whose reader ignores unknown keys.
   `settings.ini` is refused as a whole when it has an unknown key, so an older
   version would lose the wins and the language. The defaults are `original`, `on`
   and `on`; the last two matter only in Enhanced. An older version that rewrites
   `window.ini` drops the keys, which returns to Original. `WindowPlacement`'s
   equality includes the three fields, or a change to one of them is never written.
   The launcher reads them again when the game ends, as it does with the filter.
2. **Switching** takes effect at the next input boundary. It cancels a drag, closes
   the comparison and clears numbers and hints; it makes no gameplay pass. The loop
   tests Shift+F11 (either Shift) before F11 and retains it across a context change,
   like F11; its repeats do nothing.
3. **Gestures** belong to the SDL loop, active only in Enhanced and only over item
   rows the dialog declares. There the press is held back instead of queued. On
   release it becomes a click, delivered then as today's is, or, when the pointer
   moved more than a few pixels, a drop. Nothing waits to find out whether a second
   click comes. A second click on the same row within the time limit replaces the
   ordinary click, which would unselect the row. The loop counts the clicks itself,
   so mouse and controller follow one path. A gesture carries the list's context,
   owner, category, slot and item record; if any changed, it does nothing. Escape,
   the other button, focus loss, a dialog change or a controller disconnection
   cancels it.
4. **Controller.** Today RT's release repeats the coordinates of its press, and a
   disconnection sends an ordinary release. During a drag the release uses the
   pointer's current position, and a disconnection cancels. X is the right click only
   over declared item rows and keeps typing in Russian text entry.
5. **The game does not run while the button is held**, as today: no idle, time or
   random draw. The dragged name, the lit portrait and the hint are host overlays
   drawn like the cursor and the F11 label, outside the game's frame. The label
   (Equip, Give or the reason it cannot) comes from a query that changes nothing.
6. **Item actions** use the existing owners. A gesture arms the same selection
   certificate as today and calls the same equip, remove and transfer functions, in
   combat through one `changeInventory` call. It is allowed exactly where the keys
   are: the sheet's Items and the combat U window keep their different limits,
   portraits map to members through `dialogMember` after someone runs, and the
   transfer limits that live in `XeenInventoryFlow` apply. Cursed, class, full-pack,
   combat and Inn refusals and their messages stay. Miscellaneous items are given,
   never equipped.
7. **The automatic swap** has one preparer, used by the label, the comparison and the
   action. It works on a private copy, because `xeenSetEquipment` writes on each
   success and reports only the first conflict: it removes each item in the way,
   equips the new one, and stops at the first refusal. Only a complete result is
   published, once. A two-handed weapon with a cursed shield therefore leaves the old
   weapon worn. The original medal that sits in a ring place counts as a ring, as
   today.
8. **Details and comparison.** The details are the smith's own values, without the
   purchase: no gold, no mark on the item. The gains and losses are not computed from
   them, because the smith shows nominal values (it omits the resistance of material
   36 and ignores broken and cursed). They come from the character and combat rules
   applied to the current equipment and to the preparer's result, so a two-handed
   weapon also shows the lost shield. With both rings or medals worn, the item is
   compared with each one. Class letters show who can use the item.
9. **The comparison window** is modal and drawn by the host. A portrait changes the
   member; Escape, a right click or a click elsewhere closes it, and nothing reaches
   the dialog below. That dialog keeps its normal passes: at a Darkside service the
   animation goes on drawing random numbers, exactly as while the player looks at the
   shop's own list. The window adds no pass, charge, game minute or draw.
10. **Damage numbers** are a separate cosmetic list, fed where the result is already
    published, never read back by rules and never saved. The unit is one number per
    resolved attack and victim: the damage applied after resistances, even above the
    target's remaining hit points. A member's melee attack with several blows is one
    number, because the rules add the blows before resistance.
    - Each injury is identified by its operation, source, victim and index in that
      operation, kept when it is published again (before and after the hit points
      change, or in the accumulated list of a monster's sequence), so it counts once.
      The attack number alone is not enough: a monster's natural 20 can hurt the same
      victim twice in one attack. Those two add up in one number; a later attack on
      the same victim replaces it.
    - Monster shots, in exploration and in combat, publish each injury with only its
      source and victim; the amounts come later, together. The amount and identity
      travel with the individual publication, or the numbers would replace each other
      before any is drawn.
    - `HitZeroDamage` alone does not mean 0: it also covers a cast without a target,
      sleep and control spells and a spell with no effect on that species. The 0
      appears only for damage that reached the target and was resisted completely.
      The candidates keep that distinction for the presentation; nothing is computed
      or drawn again.
    - Terrain damage differs per member, but `XeenTerrainArrivalCandidate` drops each
      member's amount. It keeps them until the arrival is published. Trap and event
      injuries are published one member at a time, and each number goes with its own.
    - The place over a monster comes from its drawn position, for all twelve slots a
      spell can reach, and is taken before a dead monster leaves the scene. The
      original splat cannot carry this: it has three rows, ignores spells and purely
      elemental hits, and is cleared when the monster dies.
    - Numbers expire on the presentation clock and extend no hold, so Quick Fight
      keeps its pace. They hide while a window covers their place, and one not seen
      yet starts its second when that window closes (rest on lava ends in one). A
      member's number follows the member to another portrait, and the numbers of
      monsters side by side are stacked.
    - Event damage shows with the original splat, before the Event ends. If the Event
      is then refused, what was not drawn yet is dropped.
11. **Buttons.** Drawn by the project in the stone style, with no original art copied,
    they send the existing Wait, Map and automap actions through the usual queue. In
    320x200 coordinates the free strip is y 137..147, x 233..311: Wait at 234..310;
    Map at 234..271 and Auto at 273..310 (y 138..147). ESC buttons reuse the resource
    the other dialogs draw; "On who?" becomes {228,106,319,146} with the button at
    (288,109). The element window has no room in its row of four, so it grows to the
    right. The Bank's pad is {142,46,226,136}. In Town Portal it would cover the town
    names, so it needs another place; Teleport's gets its own sketch, and the Battle
    Master's stands in the same place. A pad key sends what its keyboard key sends,
    including a travel cancel, which costs the spell. The strip belongs to the main
    screen: the Inn and the endings do not show it.
12. **Clicks in pages** need more than `anyClick`, which only acknowledges, and
    cutscenes ignore the mouse. A click sends the key that the page accepts at that
    moment: Escape where only Escape skips, an ordinary key in keyboard, hold and
    scroll segments, Enter in service notices, and nothing in segments that ignore
    input.
13. **Hints** show the selected language's key, or only the name when that program has
    none.
14. **Text.** New words need English and Russian strings that fit the shorter Russian
    panel. The Russian ones are ours and are recorded as such.
15. **Info** reads the same party values as today. Its closing line states the normal
    [dawn and rest reset](rules/time-and-conditions.md#dawn-and-temporary-effects);
    Light can also run out earlier, so its remaining count stays visible.

16. **Healing numbers** (Part D) use the list of item 10 with a kind of their own. The
    amount is `after - before` hit points of each effect a spell publishes, when
    positive, taken where the effect is applied: a cast in exploration, the same spell
    from an item, combat, and Moon Ray, which publishes one member at a time. It does not
    follow the healing splat, which stays as it is: Divine Intervention heals without
    one, and a cure on a healthy member shows one and recovers nothing. A refunded or
    failed cast publishes no effect. A later number on the same member replaces it, as
    today.
17. **Critical numbers** (Part D). `XeenCombatResult::critical` covers a whole attack,
    which can hurt several members, so each injury records whether it came from the 20:
    in `XeenEnemyAttackCandidate` it is the one followed by the ordinary hit roll. When
    both injuries of an attack land on one member their sum is orange. Monster shots
    copy the same mark. No draw, damage or message changes.
18. **Casting with fewer clicks** (Part D), in exploration and in combat. Clicks today
    and proposed, before the click on a target, which some spells need in both:

    | Action | Today | Enhanced |
    | --- | --- | --- |
    | Cast a visible spell other than the ready one | 5 | 3 (open, double click) |
    | The same, two pages down | 7 | 3 and the wheel |
    | Cast the ready spell again | 2 | 1 (star) |

    - The Original window has two states: Cast (C casts, N opens the list, Escape closes)
      and the list (digits select a row, S or Enter makes it ready and returns to Cast,
      Escape returns). Enhanced stays on the list, drawn with the Cast panel beside it,
      and passes through the Cast state only inside an action:

      | Key or click | Enhanced |
      | --- | --- |
      | Row, digit | Marks the spell; the panel shows its name and cost |
      | S, Enter, Select | Makes the marked spell ready; the list stays |
      | C, Cast | Makes the marked spell ready, if one is marked, and casts the ready one |
      | Double click on a row | The same for that row |
      | N | Top of the list, nothing marked. C, N, digit, S, C casts as today |
      | I, Info, right click on a row | The description of that spell |
      | F1 to F6, portrait | Exploring: that member's list, with their ready spell marked |
      | Escape, Exit, ESC | Closes the window |

    - One action, authorized by the frame it was made on, runs the existing steps in
      order, each with its own checks: the projectile and Jump preflights, the retained
      spell names and the reservation. In combat each step takes its own `CastResponse`
      from a renewed ticket, as the confirmation of a Quick Fight cast already does.
      The star uses manual casting, never Quick Fight, which gives up the turn when it is
      refused.
    - After each step the next one runs only if the window is in the state that step
      should leave: the phase, the spell remembered and no refusal, because a refusal in
      combat still reports an advanced step. Anything else ends the action there, with
      the message of the original and nothing paid beyond that step. So does the first
      window that asks something: a travel destination, before payment, or a target,
      an element or an item, after it. Its own answers and cancels stay as they are.
    - Closing a refusal goes back to the list with the ready spell marked.
    - The list opens where the ready spell is visible. The third button, New, has no use
      there and becomes Info (I).
    - The description comes from the game's `spldesc.bin`, today shown only by a
      Guild. Its window is modal and drawn by the host, as the item details.
    - The star, at 296..310 of the strip, is C and then C in one input: the last caster's
      ready spell while exploring, the acting member's in combat. Wait narrows to
      234..294, Map to 234..263 and Auto to 265..294. Its hint names the spell, and the
      caster while exploring.
    - A double click names the member and the spell of the row, and the star those it
      showed when it was pressed. If either changed before it is their turn, by a scroll,
      another caster, an earlier queued command or a new turn, nothing happens.
    - The Russian program has one key table for Cast and another for the list. This
      window accepts both, and the main screen's key for Info.
19. **Scrolling** (Part D) covers the spell list and the Guild's, which is the same
    window. The box stands in the original track between the arrows, sized by the number
    of spells and absent when all fit; the track beside it still pages. A held button
    stops the game's own passes, and these lists queue nothing, so the drag is a preview:
    the window draws the list at the new row over the frame, and the game knows nothing
    of it. The release sends one action with the list's identity and its first row.
    Escape, focus loss and a change of dialog give the drag up. One wheel step moves
    three rows; steps that arrive together make one action, at the next moment the list
    takes a key. In Original, and outside these lists, the wheel does nothing, as today.

20. **Spell amounts** (Part E). A line above the cost, in the description window and, in
    Enhanced, in the Guild's Spell Info: `Damage 60-120`, `Heals 60-360`, or one number
    when nothing is drawn. The Guild gets the cost line too, which only the spell window
    has today, in Spell Info and in the question before a purchase. There it is a picture
    over the original window, so the Guild's own input, frame and messages do not change.
    The picture grows upwards when a long description needs the room. The level is the
    caster's `currentLevel()`, permanent plus temporary, and in the Guild the selected
    member's. Nothing else changes a spell's amount in the original: not attributes,
    items or Heroism.
    - The amounts come from the rules that deal them, not from a second table: the
      fixed values and draw bounds of `XeenSpellDamagePreparation`, of the special
      dispatch in `XeenSpellDamageCandidate` and of the healing spells are read by both.
      Asking for them draws nothing.
    - The value is the nominal one, before the target: resistance, a saving throw,
      physical immunity and the member's maximum still apply. The guide says so, not the window.
    - Finger of Death shows its limit, 50. Poison Volley shows 10, the damage of one
      arrow; the missile weapon of each member can add to it. Moon Ray shows both lines.
      Mass Distortion, Holy Word, Divine Intervention and Raise Dead depend on the target
      and their text says how, so they show no number, like every spell that neither hurts
      nor heals.
21. **Corrected descriptions** (Part E). All 76 were compared with the
    [magic rules](rules/magic.md). Three give a wrong amount or type of damage or healing:

    | Spell | Original text | The game |
    | --- | --- | --- |
    | Deadly Swarm | 25 points | 40 |
    | Moon Ray | cures 30 points | 1 to 30, drawn for each member |
    | Star Burst | Physical | Fire |

    Only the wrong words are replaced, when the text is drawn, in English and Russian.
    The original sentence is not copied into the code; if the expected words are not
    there exactly once, the text stays as it is. Heroism, Hypnotize and Create Food are
    also inexact, but not about damage; they stay unless the maintainer asks. The
    Russian translation also calls the damage of Sparks energy instead of electricity;
    that waits for the maintainer too.
22. **The button in Original** (Part E). In the panel, the Interface line of decision 1
    also appears in Original, with the word Original, in the taller Enhanced panel.
    Whether the line is there and which interface it names are separate, so that
    Shift+F11 with the panel open still redraws it. The line keeps no letter key, and
    every other key and button of the panel acts as today. Tests that compare the Original panel are updated for this change alone.

## Parts

- **A - switch and items.** Settings, launcher, setup screen, Shift+F11, panel line;
  gestures; swap; details and comparison.
- **B - combat damage.** The list, its sources and the drawing over monsters and
  portraits.
- **C - missing buttons and information.** First, sketches of the placements the
  approved ones do not show: element choice, Town Portal, Teleport, Other Options,
  difficulty and the failed save. Then every row of the inventory above, hints and
  Info.
- **D - healing, critical hits and casting.** This amendment gets its own independent
  review before it is programmed, because the wheel and the scroll bar change the
  shared input loop.
- **E - spell amounts and the button in Original.** Independent review of this
  amendment before it is programmed.

The switch comes first because every other piece depends on it. Each part is
reviewed, passes the Windows suite and records its own approved deviations before it
is pushed. Part A also passes the complete Linux suite, because it changes the Linux
setup screen. No part is released alone: Enhanced comes complete.

## Risks

| Risk | Guard |
| --- | --- |
| The input loop changes Original | Gestures sit behind the switch; the existing input, scheduling and frame tests pass unchanged, except the one that expects Shift+F11 to change the filter and, since Part E, the panel's |
| A drag delivers a stale or duplicated action | Certificate checked at the drop; tests for dialog change, focus loss, second button, queued keys and controller disconnection |
| A swap loses or duplicates an item | One prepared change; tests over every pair of slots, cursed items, full packs and a refusal after the first removal |
| A number is wrong, doubled or invented | Identity per injury; tests per source for hit, miss, full resistance, no target and control spells, a critical that hurts twice and two shooters on one member |
| Numbers slow or alter combat | Same seed and inputs in both modes end in the same state, clock and random position |
| A double click casts by accident and spends spell points | Only over a spell row, twice within the time limit on the same row; tests compare every result with the equivalent keys, including refusals |
| Too much on a 320x200 screen | Sketches first; overlays never cover text being read |

If a part needs a save change, a new random draw or different game timing, stop
and amend this plan first.

## Tests

- **Unit:** settings round trip, missing and unknown keys, each new key changed alone;
  launcher reread; paging of the Linux setup screen; Shift+F11 with both Shifts,
  repeat and context change; gesture recognition, including click followed at once by
  a member key; every drop result; RT drag and disconnection; swap; the details
  against the smith's and, separately, the gains and losses against the character and
  combat rules (material 36, broken, cursed, two displaced items, two rings); number
  sources, identity and expiry; hit areas of each new button, in English and Russian.
- **Guard:** the same recorded input, limited to what means the same in both modes, and
  the same controlled clock give identical saves, time and random position. The new
  gestures are compared with the equivalent keys in Original. A comparison opened at a
  Darkside smith ends like the same visit with presses that do nothing, at the same
  instants and with the same sound state, because a held button stops the animation.
  Original frames keep their digests.
- **Original data, end to end:** drag, give, swap and compare in and out of combat; a
  fight with melee, several attacks, shot, spell, control spell, full resistance, miss,
  kill and monster damage; terrain damage that differs per member; a trap on two
  members in separate runs; every ESC button and number pad; the Russian program's
  attribute exchange, Wait and Map; a save made in Enhanced opened in Original and
  back.
- **Part D, numbers:** healing from each source, partly and fully recovered, on several
  members and with none recovered, from negative hit points, and Divine Intervention and
  Raise Dead; a natural 20 that hurts once, twice and one of several members, in melee
  and shots.
- **Part D, casting:** double click, Info and the star against their keys, in and out of
  combat: too few points or gems, no ready spell, a noncaster, an empty row, a spell
  forbidden in combat, a failed preparation, each kind of target and window and its
  cancel, with the turn, points and random position left by each. A scroll, F1 to F6, a
  queued command, a new turn and Shift+F11 between the clicks or before the star.
- **Part D, scrolling:** the wheel and the drag at both ends of long and short lists, in
  the spell window and a Guild, with Escape, a dialog change, focus loss and the
  controller, and with the clock and random position unchanged by a drag; the wheel in
  Original.
- **Part E:** for all 76 spells, the shown bounds against the smallest and largest result
  of the real rule at several levels, with temporary level; no draw used; the three
  corrections and the longest windows in both languages, in the spell window and the
  Guild; Original texts unchanged; the lines as text; Spell Info,
  the purchase question and a refusal in a Guild visit with two casters of different
  levels and a switch of interface; the button in both directions, with the rest of the
  panel unchanged. The controller's trigger is the same click, which has its own tests.
- Rendered frames of every new control, inspected in both languages.
- The complete Windows and Linux suites at the end; the `verify` skill before each
  part is called done.

## Play-test

One session after Part C, and a short one after each of Parts D and E for what they
add, prepared as in [play-tests](playtests.md), with a `Guia.md` that says for each item what to watch and why. Only what tests cannot
settle: whether drag and double click feel right with the mouse and the controller,
whether numbers are readable at the pace of a fight, whether hints help or annoy,
and whether the new pieces look like part of the game.

## Acceptance

- With `interface=original`, or no setting, nothing changes except Shift+F11 and the
  button of Part E.
- In Enhanced, every row of the inventory above works by mouse, except the one that
  stays on the keyboard, and every key still works.
- Items are equipped, removed, given, swapped and compared without selecting first,
  under the original restrictions.
- Each resolved attack shows the damage really applied to each victim, once, without
  changing the fight.
- A ready spell is cast again with one click and a visible one with three, before the
  target; healing and critical numbers show what was really recovered and received.
- A spell's description shows the amounts and cost that its caster would really get,
  before the target, also in the Guild, and Enhanced can be turned on with the mouse
  while playing in Original.
- Saves pass between the modes and stay format 26.
- Approved deviations are recorded in [original quirks](original-quirks.md) and
  [ScummVM differences](scummvm-differences.md); [controls](controls.md) and the
  [player guide](player-guide.md) describe the mode.
- Both suites pass and the maintainer accepts the play-test.

## Out of scope

Sound switch (1.3), picture and motion (1.4), new art or fonts, a larger resolution,
remapping, sorting or a shared inventory, selling by drag, on-screen letters, rule
or balance changes, and any change to the save.
