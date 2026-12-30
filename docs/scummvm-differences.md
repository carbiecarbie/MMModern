# MMModern and ScummVM: behavior differences

MMModern is an open-source reimplementation of the World of Xeen engine (Might
and Magic IV: Clouds of Xeen and V: Darkside of Xeen) that aims to play exactly
like the original DOS game. It builds on ScummVM: it links ScummVM's Xeen
archive and sprite code, its Nuked OPL3 core and its Common, Graphics and Image
libraries, and ScummVM's Xeen engine, the fruit of years of reverse-engineering
by its contributors, is MMModern's reference for how the game works.

Where a rule is unclear or the original seems to differ, MMModern checks the
English World of Xeen CD edition itself: by playing it in DOSBox, and by
read-only static analysis of the original program (`WORLD/XEEN.DAT`), accepted
only when calibrated against known behavior and of high confidence. This page
lists, in player terms, every place where that evidence made MMModern behave
differently from ScummVM. It is not a criticism: ScummVM supports far more
games, editions and platforms, and several items are deliberate workarounds
documented in its source. Each item links to its entry in
[original quirks](original-quirks.md), with the evidence, dates and offsets.

**Revisions.** MMModern pins ScummVM `6814ee9b` (2026-09-06). Every item was
rechecked against ScummVM master `55895ab0` on 2026-10-16, except entries
explicitly marked "pin: differs; master not rechecked". At that check, since the pin the
Xeen engine has had only a code-style edit and the Xeen data in `mm.dat` is
unchanged apart from its version number, so the earlier entries are marked
"master: differs". MMModern plays World of Xeen, Clouds and Darkside, from
the intros to every ending, apart from the
[gaps below](#what-scummvm-has-that-mmmodern-does-not-yet).

M106 established these additional DOS contracts and implements them. Pin:
differs; master not rechecked. These static findings are confirmed by a
DOSBox capture.

- **Ending mirror words.** [Preserve completion and position](original-quirks.md#sv-m106-mirror-completion), while still saving before hand-off; the pin marks Clouds/Darkside complete.
- **World ending variant.** [Always state zero for the win and mirror](original-quirks.md#sv-m106-world-state); the pin chooses from the first qualifying member's awards.
- **Ending saves.** [One save before playback, none on the Darkside score page](original-quirks.md#sv-m106-save-boundary); the pin saves on that page.
- **Darkside movie input and timing.** [No animation skipping, keyboard-only score pages](original-quirks.md#sv-m106-ending-input-timing), with original BIOS waits; the pin accepts mouse/skipping and changes some waits.
- **Darkside speaking mouths.** [EXE random draws](original-quirks.md#sv-m106-ending-mouths), rather than the pin's host-time cycle.
- **Program sprite top clipping.** [Keep the original extra source row](original-quirks.md#sv-m106-mode8-top-clip) when an unscaled mode-8 component starts above the screen; the pin clips normally.
- **Darkside ending details.** [Original frame counts, effect files and score claw](original-quirks.md#sv-m106-ending-composition), including the missing vortex sprite and the castle crash sound.
- **I do timing approximation.** [Approved unsplit sound deadline at this boundary](original-quirks.md#dev-m106-ido-boundary): MMModern's modeled visual interval is about 0.65 s longer than DOS; the pin gates on mixer/VOC completion. Pin: differs; master not rechecked.

M107 established the World ending presentation from the original program
and implements it; a DOSBox capture confirms it frame for frame. Pin:
differs; master not rechecked.

- **World ending CD animations.** [Three full-screen animations](original-quirks.md#sv-m107-cd-animations) play after the crowd scroll; the pin omits them.
- **World ending waits.** [Original stage waits, repeats, scroll merge and song-fade waits](original-quirks.md#sv-m107-stage-waits), where the pin changes several.
- **Rising Cube frames.** [All 17 frames, including the malformed last one](original-quirks.md#sv-m107-cube-frames); the pin skips it.
- **Bottom-clipped ending sprites.** [Rows above y 17 are hidden too](original-quirks.md#sv-m107-clip-top); the pin clips only the bottom.
- **Table sound.** [One more padspell before the last frames](original-quirks.md#sv-m107-table-padspell), omitted by the pin.
- **World ending texts.** [Original caption and score-page text, no final fade](original-quirks.md#sv-m107-texts).

Two additional DOS state rules were established by
[M104 Part 0](rules/evidence.md#mixed-world-of-xeen-maps-m104-part-0).
The travel owners follow these rules. Neither state persists through the
four original mixed-map FlipWorld runs. Pin: differs; master not rechecked.

- **Same-map Beacon Return.** [DOS replaces a pending side even without reloading](original-quirks.md#sv-mixed-beacon-pending-reset); the pin assigns it only when the destination needs a reload.
- **Saving after a pending side change.** [DOS selects the pending side before saving](original-quirks.md#sv-mixed-save-pending-side); the pin saves the active side without that switch. The original four flip runs leave no such pending state.
- **Pending-side Save refusal.** [MMModern refuses this unreachable save state](original-quirks.md#dev-pending-side-save) with a "not supported yet" notice, keeping the save format and the running game. The pin saves the active side; DOS promotes the pending side.
- **World flag 128.** [DOS's world flags 128-187 are the quest-flag bits](original-quirks.md#sv-world-flag-quest-alias), so Darkstone Tower's fourth head is kept as Auto Note 128; the pin stores it in an extra flag that its save drops. Pin: differs; master not rechecked.

The following Darkside presentation differences follow the DOS rules
established in M102 Part 0. Service animations and entrance scenes are implemented in Parts A/B. For
each item, pin: differs; master not rechecked.

- **Bank animation.** [The banker finishes frames 11 through 0 once](original-quirks.md#sv-darkside-bank-animation); the pin repeatedly resets that sequence and has a separate frame-bound error.
- **Guild speech.** [The parrot/skull moves during its voice](original-quirks.md#sv-darkside-guild-animation); the pin animates it when the voice is idle. Refusal frames 4/5 are valid.
- **Training speech.** [The trainer uses the speaking mouth overlay while talking](original-quirks.md#sv-darkside-training-animation); the pin reverses the speaking and idle pictures.
- **Current-clock night.** [The sky and Darkside scenes derive night from the clock](original-quirks.md#dev-current-clock-night); DOS and the pin retain a cached flag until map load or `changeTime`. This matters after an `addTime`-only boundary crossing. Kept permanently (maintainer, 2026-11-02).
- **Night entrances.** [The Tower slide and town approach retain their night art](original-quirks.md#sv-darkside-entrance-night); the pin draws day art at those points.
- **Dungeon arrival.** [The Temple of Bark entrance arrives facing East](original-quirks.md#sv-darkside-dungeon-facing); the pin faces North.
- **Entrance sequence.** [Tower retreats after refusal and speaks at two-tick intervals; Dungeon's pause cannot be skipped](original-quirks.md#sv-darkside-entrance-control). The pin reverses the retreat, shortens Tower's interval and permits a key skip; its subtitle/mixer substitutes also differ.

Other recorded differences:

- **Ali Baba's chest.** [The password does not bypass its lock](original-quirks.md#sv-ali-baba-lock); the pin skips lock-picking on Darkside map 63 object 15. Pin: differs; master not rechecked.
- **Darkside indoor edges.** [Skyroads 89..112 use surface slot 0 beyond the map edge](original-quirks.md#sv-darkside-edge-surface); the pin uses slot 6. Pin: differs; master not rechecked.
- **Mirror sound.** [A matching name plays FM effect 51 on either side](original-quirks.md#sv-darkside-mirror-sound); the pin uses 35 on Darkside and 61 on Clouds. Pin: differs; master not rechecked.
- **Unarmed melee.** [DOS clears the attack weapon selector](original-quirks.md#sv-unarmed-weapon-selector), while the pin retains the previous attacker's ID. Pin: differs; master not rechecked.
- **Combat XP overflow.** [DOS and the pin wrap combat XP at 32 bits](original-quirks.md#sv-combat-xp-overflow); MMModern fails closed (approved deviation). Pin: differs; master not rechecked.
- **Darkside Town Portal.** [The CD names towns but travels to five fixed outdoor arrivals](original-quirks.md#sv-darkside-town-portal-stride), on Darkside maps 4,19,22,6,98. The pin travels to towns 29,31,33,35,37. Pin: differs; master not rechecked.
- **Live sound switch.** [Ctrl+F11 and the Sound button](original-quirks.md#dev-live-sound) continue the song across devices, including Sound Canvas and the effects-only PC speaker. The pin selects MT-32 or AdLib at startup. Master not rechecked.
- **Sound setup.** The [owned sound CFG](original-quirks.md#dev-owned-sound-cfg) keeps the DOS installer's choices outside the game installation. ScummVM selects its MT-32 or AdLib driver through its own device configuration. Pin: differs; master not rechecked.
- **Russian text.** [Russian text and pictures over the CD edition](original-quirks.md#dev-russian-layer), with English recorded speech, from the identified World of Xeen fan translation; player-entered names are drawn literally. ScummVM plays only the Russian Clouds of Xeen as its own floppy game. MMModern's [Russian program text](original-quirks.md#ru-program-text) follows the Russian Darkside program, which does not inflect, rather than the reference's Russian plural and gender rules. Pin: differs; master not rechecked.
- **Russian keys.** [The Russian keyboard and hotkeys are the Russian Darkside program's](original-quirks.md#ru-keyboard): one ЙЦУКЕН table without a switch, Shift capitals, Ctrl symbols, strafe on х/ъ, and text entry of bytes 0x20-0xff. The pin's Russian Clouds switches layouts with F11/F12 in text entry and keeps Latin hotkeys. Pin: differs; master not rechecked.
- **Russian key defects.** [The Russian program's key defects are kept](original-quirks.md#ru-kept-key-defects): no hidden panel clocks, no W-Wait, Latin E/G/T keys that cannot be typed, and clicks that do nothing in Create's attribute exchange. The pin has none of them. Pin: differs; master not rechecked.
- **Russian Quick Fight Next.** [Clicking Next works in Russian](original-quirks.md#dev-ru-quick-fight-next) (approved deviation): the Russian program's button matches no case of its dispatch. The pin's Russian Clouds of Xeen has its own key constant there. Pin: differs; master not rechecked.
- **Russian item order.** [Russian equipment reads name, broken, cursed, then material](original-quirks.md#ru-item-order); the pin puts broken and cursed first. Pin: differs; master not rechecked.
- **Russian caption strip.** [The Russian caption strip runs with speech](original-quirks.md#ru-caption-strip), and the scenes wait for it, as in the Russian program; the pin uses its subtitle option and splits the Russian Clouds intro at periods. Pin: differs; master not rechecked.
- **Russian combat rows.** [Russian target rows are 18 pixels apart](original-quirks.md#ru-combat-rows), with their hit rows and mark; the pin keeps the CD's positions. Pin: differs; master not rechecked.
- **Picture shape.** The [square-pixel option](original-quirks.md#dev-square-picture) preserves MMModern's former integer-scaled display; both MMModern and the pin enable aspect correction by default. Pin checked; master not rechecked.
- **Picture filters.** The [optional monitor looks](original-quirks.md#dev-picture-filter)
  cycle with F11. The default is Off. The pinned
  ScummVM classic scalers use its `scaler` and `scale-factor` options.
  Pin checked in M116.
- **Smooth turning.** An [opt-in window setting](original-quirks.md#dev-smooth-turning) rotates both views when the party turns to a side (off by default). The pin changes the view in one step, as the original does. Pin: differs; master not rechecked.
- **Game controllers.** The [opt-in controller](original-quirks.md#dev-controller) sends the original game's keys and types in text entry, with a stick pointer and RT click for everything without a key (off by default; the original has no joystick support). The pin maps its A and B buttons to left and right clicks and moves the pointer with a stick. Pin: differs; master not rechecked.
- **Enhanced interface.** The [opt-in Enhanced interface](original-quirks.md#dev-enhanced) drags items between members, equips by double click and compares equipment by right click, shows damage and healing numbers, active spells and mouse hints, casts from the list of spells by double click, describes spells with their amounts and cost, and adds buttons for what only had a key (off by default; Shift+F11 or the Interface line that both interfaces show in the control panel switches it). The pin keeps the original's select-then-act items and damage splats. Pin: differs; master not rechecked.
- **NPC mode 2 artwork.** [The art remains available until the Event run ends](original-quirks.md#sv-npc-mode2-art-lifetime), so later prompts animate it and keep a pending scene step. The pin deletes the NPC dialog on return. Pin: differs; master not rechecked.
- **Play time after Load.** [The running program retains its clock mark](original-quirks.md#dos-play-time-start-mark), including time at the title or since the preceding Save. The pin restores its frame counter on Load. Pin: differs; master not rechecked.
- **Touch controls.** On Android, and elsewhere only with `touch=on`, [buttons beside the picture](original-quirks.md#dev-touch) send the original game's keys and a finger on the picture clicks there. The pin's Android port offers a mouse pointer or a gamepad. Pin: differs; master not rechecked.
- **Play time in the background.** On Android, [time while the application is in the background is left out](original-quirks.md#dev-background-play-time); elsewhere every wall-clock second counts, as in DOS. The pin counts presentation frames. Pin: differs; master not rechecked.
- **Civil clock changes.** [Play time follows unsigned DOS wall-clock arithmetic and legacy April/October DST](original-quirks.md#dos-play-time-unsigned-clock); rollback may reduce or wrap it. The pin counts presentation frames. Pin: differs; master not rechecked.
- **Hidden panel clocks.** [Elapsed time keeps the DOS formatter's truncation](original-quirks.md#dos-panel-time-truncation), including `19:1092:16` after 19 hours. Civil time keeps the padded hour and morning `a`; the pin uses normalized minutes and morning `c`. Out-of-order O/B closes the DOS panel; the pin resets its gate and stays open. Pin: differs; master not rechecked.
- **Control panel keys.** [Any key the panel does not use, or a click outside its buttons, closes it](original-quirks.md#sv-panel-default-close) as Escape does. The pin ignores them. Pin: differs; master not rechecked.
- **Xeen Slayer Sword.** [Only weapon ID 34 bypasses physical resistance](original-quirks.md#sv-slayer-sword-exact-id); the pin also admits larger IDs. After ID 34, DOS, the pin and MMModern also bypass resistance for physical spells. Pin: differs; master not rechecked.
- **Clan King quest.** [The kill hook uses MOB slot 28 on map 41](original-quirks.md#sv-clouds-death-slots), rather than the pin's slot 20 (a Tiger Mole). Pin: differs; master not rechecked.
- **Ice Troll regeneration.** [The full heal at each new combat round is Clouds-only](original-quirks.md#sv-clouds-ice-troll); the pin omits that side test. Pin: differs; master not rechecked.
- **Lake monsters quest.** [All three Water Dragons must be gone when leaving map 15](original-quirks.md#sv-lake-dragons-away); loading it clears the flag. The pin sets it on load and on save with different tests. Pin: differs; master not rechecked.
- **Drained caves.** [Flag 25 applies to maps 42, 43 and 44](original-quirks.md#sv-drained-cave-maps); the pin uses 4 instead of 44. Pin: differs; master not rechecked.
- **Completed quest objects.** [Nine quest flags hide neighbouring-map object copies on Clouds](original-quirks.md#sv-quest-done-objects). The first matching flag/map entry wins; the pin omits this table. Pin: differs; master not rechecked.
- **Monster target draws.** The [initial target draw depends on party size](original-quirks.md#sv-monster-target-count-draws): none for one combat participant, one for two to five, and one or two for six. The pin always draws once. Pin: differs; master not rechecked.
- **Dismiss lodging.** [Dismiss keeps departed characters until the next Save](original-quirks.md#sv-dismiss-deferred-lodging), which lodges them in Vertigo on Clouds. The pin removes them without that deferred lodging pass. Pin: differs; master not rechecked.
- **Saved lodging map.** The [CHR lodging map is a 16-bit word at bytes 340–341](original-quirks.md#sv-chr-lodging-layout); byte 339 is separate. The pin starts the unknown field one byte earlier and reads only byte 341 as the map. Pin: differs; master not rechecked.

M83 follows the installed digital driver and CD rules:

- **Fixed sample layout and rate.** The installed CD driver
  [ignores VOC blocks and header rates](original-quirks.md#sv-prosnd-fixed-layout).
  The pin parses them. Pin: differs; master not rechecked.
- **Approved timing approximation.** The maintainer adopted
  [unsplit driver-count timing](original-quirks.md#dev-prosnd-dma-timing),
  omitting the sub-millisecond effect of DOS allocation-dependent DMA splits.
  MMModern uses this timing for prosnd and blastsnd, with the latter extension
  approved for M94 on 2026-10-27 (count+1 duration: medium confidence).
  The pin instead follows VOC header durations.
  Pin: differs;
  master not rechecked.
- **Refused CD starts.** A request beginning in the data track plays
  nothing and starts no speech wait; the approved fallback shows its text.
  The pin's direct track playback does not generate that DOS request.
  [Evidence and decision](original-quirks.md#sv-cd-failed-start).
  M83 Part B; pin: differs; master not rechecked.
- **Darkside speech from the Clouds disc.** On Darkside maps 53-56, 73-77,
  83-88, 125-127 and 129 the original keeps the Clouds disc, so Ellinger and
  a few other Darkside speakers use its tracks; the pin plays the Darkside
  disc for those cues except Ellinger's track 31.
  [Evidence](original-quirks.md#sv-darkside-cd-disc). Pin: differs; master not rechecked.
- **Cross-file CD preroll.** Map 49 starts in the tail of track 2 and
  continues into track 3 in the installed DOSBox; the pin's direct track
  request omits that preceding-file tail.
  [Address and EOF evidence](original-quirks.md#sv-cd-cross-file-preroll).
  M83 Part B; pin: differs; master not rechecked.
- **Approved resource-read approximation.** Keep cue intervals instead of
  modelling any physical CD read interruptions and restarts, including
  continuing NPC playback. Explicit dialog dismissal still stops CD.
  [Final decision and witnesses](original-quirks.md#dev-cd-resource-read-timing).
  This is an approved approximation to DOS; full equivalence with the
  pin's resource-load lifecycle is not asserted. Master not rechecked.
- **Approved F8 omission.** The maintainer omits DOS speech replay
  (`0xd4d0 -> 0x3da87`, exploration table `0xd63c`). The pin also has no
  F8 speech binding. [Decision](original-quirks.md#dev-cd-f8-omitted).
  M83 Part B; approved DOS omission; master not rechecked.
- **Text-off portraits stay.** With Text off, an NPC's portrait stays after the
  answer until the Event ends; ScummVM removes it at once.
  [Evidence](original-quirks.md#sv-textoff-npc-window-stays). Pin: differs; master not rechecked.
- **Window sizes and centered text.** The right-hand windows end one pixel before
  the edge of the screen, the "who will" window sits lower, and centered text
  rounds to the right by a pixel.
  [Windows](original-quirks.md#sv-window-sizes),
  [text](original-quirks.md#sv-centered-text-rounding). Pin: differs; master not rechecked.
- **Compact Text-off NPC window.** DOS uses the upper-right window 40
  rather than the pin's full-screen window-40 definition.
  [Geometry evidence](original-quirks.md#sv-cd-textoff-window).
  M83 Part B; pin: differs; master not rechecked.
- **Approved text delivery fallback.** The NPC body is shown when
  speech cannot be delivered; DOS selects the title-only format without
  testing playback success. The fallback restores text only and keeps the
  ordinary Text-off polling cadence. [Decision and readers](original-quirks.md#dev-cd-text-delivery-fallback).
  Approved deviation from DOS; comparison with the pin's failure
  presentation is not established. Master not rechecked.

## The Inn

- **Scroll input polling.** DOS and MMModern poll after each acquired scroll
  step, so at least one step precedes a skip. The pin polls before each step,
  including the first. Both jump to the final image when skipped.
  [Evidence](original-quirks.md#inn-scroll-skip). Pin: differs; master not rechecked.
- **Town lists.** The Inn lists characters lodged in that town and side, in
  roster-ID order. The pin lists the whole side without the town filter.
  [Evidence](original-quirks.md#sv-inn-town-list). Pin: differs; master not rechecked.
- **Shangri-La door.** Sign In uses DOS's corrected (11,12) West exit, which
  the pin's exit lookup lacks.
  [Evidence](original-quirks.md#sv-inn-shangri-la-exit). Pin: differs; master not rechecked.
- **Save boundaries.** Sign In writes the current slot before the Inn opens;
  Delete saves its cleared record and membership, including zero members;
  every return from Create saves records and advanced rolls; Exit
  saves the edited party. The pin has none of these slot writes.
  [Evidence](original-quirks.md#sv-inn-save-boundaries). Pin: differs; master not rechecked.
- **Return to play.** Exit reloads even the same map, rebuilds monsters and
  runs the door's ordinary flagged-cell Event pass. The pin reloads only a
  different map.
  [Evidence](original-quirks.md#sv-inn-return-reload). Pin: differs; master not rechecked.

- **Delete list and page.** After Delete the list tests town alone and keeps
  the page, including an empty last page. The pin tests side and resets it.
  [Evidence](original-quirks.md#sv-inn-delete-list-page). Pin: differs; master not rechecked.
- **Cleared Beacon coordinates.** A deleted or newly created roster record has Beacon x/y zero,
  like every other CHR field. The pin leaves those coordinates untouched.
  [Evidence](original-quirks.md#sv-create-delete-beacon-clear). Pin: differs; master not rechecked.
- **Create class selection.** The arrow starts on the first eligible class;
  Left/Right move it, Enter commits, and unavailable classes use color 2.
  The committed class survives arrow movement. The pin initially highlights
  the last eligible class, uses color 0 and PageUp/PageDown.
  [Evidence](original-quirks.md#sv-create-class-selection). Pin: differs; master not rechecked.
- **Create dice bounds.** Dice bounce only strictly outside bounds computed
  from their current frame dimensions. The pin uses a fixed size and bounces
  at equality on the right and bottom.
  [Evidence](original-quirks.md#sv-create-dice-bounds). Pin: differs; master not rechecked.
- **Create current spell.** The first starting class-book slot becomes current;
  the pin chooses the last. Noncasters use 255 in both.
  [Evidence](original-quirks.md#sv-create-current-spell). Pin: differs; master not rechecked.
- **Inn song after title Load.** Loading an Inn save from the title opens it
  in silence until Exit. Sign In and panel Load into the Inn play its song.
  The pin starts the Inn song unconditionally.
  [Evidence](original-quirks.md#sv-inn-title-load-song). Pin: differs; master not rechecked.

## Combat and conditions

- **Holy Bonus adds weapon damage.** DOS applies it to melee and Shoot,
  before Adventurer's damage multiplier; the pin only displays it.
  [Evidence](original-quirks.md#sv-holy-bonus-damage). Pin: differs; master not rechecked. Rule established; implemented in M76.
- **Day-spell counters.** DOS copies current caster level's low byte into
  the Day spells' flags/counts, including Levitate; the pin uses true/1.
  [Evidence](original-quirks.md#sv-day-spell-counters). Pin: differs; master not rechecked. Rule established; implemented in M76.
- **Spell effect counter limits.** DOS stores the four combat buffs as bytes
  and Light as a wrapping word; the pin's live integers retain larger values.
  [Evidence](original-quirks.md#sv-spell-effect-widths). Pin: differs; master not rechecked. Extreme-value reachability in ordinary play unverified.
- **Clairvoyance's right statue.** The DOS hint-0 cycle uses frames 8..11;
  the pin uses 9..12.
  [Evidence](original-quirks.md#sv-clairvoyance-right-frames). Pin: differs; master not rechecked. Rule established; implemented in M76.
- **Enchant's level and empty result.** DOS uses the caster's level and
  accepts a generated enchantment with no properties; the pin uses the
  initially selected recipient's level and adds an error for an empty result.
  [Evidence](original-quirks.md#sv-enchant-caster-and-copy). Pin: differs; master not rechecked. Rule established; implemented in M76.
- **Special weapon IDs in item spells.** DOS Enchant and Item to Gold
  exclude ID exactly 34; the pin also excludes every higher ID.
  [Evidence](original-quirks.md#sv-item-spell-special-id). Pin: differs; master not rechecked. Rule established; implemented in M76.
- **Recharge on broken items.** DOS fills an eligible broken item to 63
  charges; the pin adds its normal 1..6 charges with the same cap.
  [Evidence](original-quirks.md#sv-recharge-broken). Pin: differs; master not rechecked. Rule established; implemented in M76.
- **Town Portal items in combat.** DOS continues from the refusal notice
  into its normal town dialog and can load the selected town; the pin returns.
  [Evidence](original-quirks.md#sv-town-portal-item-combat). Pin: differs; master not rechecked. Implemented in M77 Part A; M82 C2 adds the engaged notice's FX21, including cancellation. DOSBox presentation remains unobserved. Combat ends at the first attacker re-evaluation after arrival, with its ordinary minute, by the maintainer's decision.
- **Rest's cell restriction.** DOS checks cell bit `0x40`, including on
  the mainland; the pin's cell test is ineffective. MMModern reads the DOS
  attribute bit, and Super Shelter bypasses both ordinary Rest restrictions.
  [Evidence](original-quirks.md#sv-rest-cell-flag). Pin: differs; master not rechecked.
- **Suppress Disease without Disease.** DOS still applies zero-point healing,
  which can clear Unconscious at positive HP; the pin skips it. Both subtract
  3 from Disease counts of at least 4. Implemented in M75 Part A.
  [Evidence](original-quirks.md#sv-suppress-disease-zero). Pin: differs; master not rechecked.
- **Suppress Poison's refund and reduction.** DOS refunds 4 SP on cancel and
  subtracts 3 from counts of at least 4; the pin refunds 1 and subtracts 2.
  Implemented in M75 Part A.
  [Evidence](original-quirks.md#sv-suppress-poison). Pin: differs; master not rechecked.
- **Resurrection cancellation.** DOS refunds 125 SP/20 gems, including from
  its item prompt; the pin uses Raise Dead's 50 SP/10 gems. Implemented
  in M75 Part B.
  [Evidence](original-quirks.md#sv-resurrection-refund). Pin: differs; master not rechecked.
- **Revival at zero Endurance.** DOS byte arithmetic changes 0 to 255 before
  testing the minimum; the pin gives 1. Ordinary-play reachability is not
  established. Implemented in M75 Part B, including this settled edge case.
  [Evidence](original-quirks.md#sv-revival-endurance-byte). Pin: differs; master not rechecked.
- **Create Food overflow.** DOS wraps its food counter modulo 65536; the pin
  retains a wider total in memory. Implemented in M75 Part A.
  [Evidence](original-quirks.md#sv-create-food-wrap). Pin: differs; master not rechecked.
- **Poison Volley and negative hit totals.** DOS treats the final accuracy
  total as an unsigned word, so a negative total can become a hit; the pin's
  signed comparison misses. This belongs to the shared player accuracy
  helper. **Implemented** for melee and Shoot (M74 Part B) and Poison Volley
  (M74 Part C).
  [Evidence](original-quirks.md#sv-hit-total-unsigned). Pin: differs; master not rechecked.
- **Holy Word against the wrong species.** DOS enters the miss path for a
  non-undead target; the pin skips it. Neither damages the target or draws
  a damage-stage save. The call difference is confirmed; its audible result
  remains unplayed. **Implemented (M74 Part B)**; M82 includes the shared FX6 miss cue.
  [Evidence](original-quirks.md#sv-holy-word-miss). Pin: differs; master not rechecked.
  Insect Spray against anything but an insect does the same (M123).
- **Weak hits.** A hit whose strength and weapon add up to less than 1 does no
  damage in the original; ScummVM always takes at least 1 hit point.
  [Evidence](original-quirks.md#sv-weak-hit-zero). Pin: differs; master not rechecked.
- **Speed 0.** A character or monster whose Speed fell to 0 still gets a turn, the
  last of the round. In ScummVM it never acts.
  [Evidence](original-quirks.md#sv-speed-zero-acts). Pin: differs; master not rechecked.
- **Luck in saving throws.** The original doubles Luck in the save against a
  monster's special attacks, against the first half of its magical damage, and to
  recover from Confusion. ScummVM uses Luck once, so characters resist less often.
  [Evidence](original-quirks.md#sv-physical-save-double-luck). Pin: differs; master not rechecked.
- **Energy Blast damage.** DOS rolls 2–6 once per cast and multiplies by
  current caster level; the pin uses fixed twice the level. MMModern keeps
  that preparation draw even at level zero and with no target, before the
  projectile and the existing resistance/save checks.
  [Evidence](original-quirks.md#sv-energy-blast-roll). Pin: differs; master not rechecked.
- **Frostbite's initial sound call.** The pin adds FX8 before the learned
  spell's projectile; DOS makes no such initial call. The item variant
  matches. Both projectile selectors and the distinct FM launch cues are implemented;
  DOSBox listening remains unverified.
  [Evidence](original-quirks.md#sv-frostbite-initial-fx). Pin: differs; master not rechecked.
- **Incinerate from an item.** DOS uses different sound/projectile selectors
  from the learned spell, while the pin shares the learned handler. Both
  prepare 250 Fire damage. MMModern uses item projectile 2 and learned
  projectile 1, with respective FM cues 13 and 22. DOS presentation has not been played.
  [Evidence](original-quirks.md#sv-item-incinerate-selectors). Pin: differs; master not rechecked.
- **Accelerated falls and retrace timing.** DOS and MMModern scroll through
  15 accelerated images and four impact images, each at a VGA retrace. The
  pin scrolls linearly with 5 ms delays and adds a horizontal shake. Damage
  follows the animation in both. Pin: differs; master not rechecked.
  [Evidence](original-quirks.md#sv-fall-presentation).
- **Controlled monsters recover on the DOS roll.** Recovery succeeds at a roll
  at most the monster resource ID; the pin reverses the inequality. Equality
  succeeds in both. The core scans every map slot before queued shots; learned
  casts and item Use apply controls (M73 Parts A/B). Pin: differs; master not rechecked.
  [Evidence](original-quirks.md#sv-monster-recovery).
- **Terrain damage starts fresh for each character.** Lava and surface falls
  use their full starting damage for every party member in DOS. The pin
  carries earlier members' damage reductions into later members.
  [Evidence](original-quirks.md#sv-terrain-damage-start). Pin: differs; master not rechecked.
- **Darkside fall boundaries.** The original uses the direct map-minus-88
  fall only for maps 89-112 and excludes 130-132 from its special dispatch.
  MMModern keeps these bounds.
  [Evidence](original-quirks.md#sv-darkside-fall-bounds). Pin: differs; master not rechecked.
- **First save against poison and other elements.** The original's first save
  against a monster's non-physical attack (such as the poison of Vertigo's
  Slime and Doom Bug) uses Luck and level; only later saves use the element's
  resistance, which ScummVM uses for both. The original also draws one extra,
  invisible random number in that loop.
  [Evidence](original-quirks.md#sv-poison-first-save),
  [extra draw](original-quirks.md#sv-element-save-extra-draw). Master: differs.
- **Poison and disease wearing off.** Every eight hours in the original, a
  poisoned or diseased character may shake it off with a resistance roll, or
  it worsens. ScummVM runs the check only for characters who are *not*
  poisoned or diseased, so time never cures them.
  [Evidence](original-quirks.md#sv-eight-hour-poison-disease). Master: differs.
- **In Love, Insane and Drunk.** In the original, In Love raises every
  attribute, Insane raises Might and Speed but lowers Intellect, Personality
  and Accuracy, and Drunk raises Personality and Luck but lowers the rest.
  ScummVM lowers every attribute for In Love and Drunk, and Might and Speed for
  Insane. Every eight hours the original also replaces Weak with the Drunk
  count, so weakness passes unless the character is drunk; ScummVM adds Drunk
  to Weak and clears Weak on Rest, a documented workaround.
  [Evidence](original-quirks.md#sv-condition-modifiers). Master: differs.
- **Confusion, sleep and paralysis every eight hours.** The original clears
  them for every character each time eight hours pass; ScummVM leaves them to
  their gradual recovery. [Evidence](original-quirks.md#sv-eight-hour-clear).
  Pin: differs; master not rechecked.
- **Condition counters at 255.** The original keeps each condition count in a
  byte, so long-lasting Insanity, heartbreak or love wraps to zero and death
  counts stop at 255; ScummVM counts past 255 until the game is saved.
  [Evidence](original-quirks.md#sv-condition-counter-bytes). Pin: differs;
  master not rechecked.

## Monsters

- **Break Weapon** also unequips the broken weapon in the original; ScummVM
  deliberately leaves it equipped (a workaround noted in its source).
  [Evidence](original-quirks.md#sv-break-weapon). Master: differs.
- **Eradication** also unequips the victim's weapons, armor and accessories,
  which stay in the pack, broken; ScummVM keeps them equipped.
  [Evidence](original-quirks.md#sv-eradicate-items). Master: differs.
- **Monsters scripted into slots the map lacks** are written but never shown or
  used in the original; ScummVM makes them live. After the party leaves
  Vertigo, ScummVM's town gains two monsters the original never has.
  [Evidence](original-quirks.md#sv-spawn-beyond-count). Master: differs.
- **Outdoor terrain.** The original never lets a monster, flying or not, onto
  five terrain types; ScummVM compares them with the map's limit instead. This
  matters on one Clouds outdoor map.
  [Evidence](original-quirks.md#sv-outdoor-monster-terrain). Master: differs.
- **Walls.** A monster passes a wall only below the map's limit, the party's
  own rule; ScummVM also lets it through walls equal to the limit, on several
  Clouds and Darkside maps but none in Vertigo.
  [Evidence](original-quirks.md#sv-monster-wall-threshold). Master: differs.

## Items and treasure

- **Empty item categories.** Pressing an item action on an empty category does
  nothing in the original. ScummVM closes the item screen unless the category is
  Miscellaneous, and an Enchant Item, Recharge Item or Item to Gold spell is lost.
  [Evidence](original-quirks.md#sv-empty-category-stays-open). Pin: differs; master not rechecked.
- **Equipping a worn item** shows nothing in the original; ScummVM asks the player
  to remove the item to equip it.
  [Evidence](original-quirks.md#sv-equip-worn-item). Pin: differs; master not rechecked.
- **Loading leaves dormant loot in the running DOS process.** Pending loot is
  absent from DOS saves. Loading clears its currency/readiness but retains the
  current staged items, even if acquired after that save; a fresh launch starts
  empty. The pin clears all staged items on Load.
  [Evidence](original-quirks.md#sv-loot-load-process-state). Pin: differs; master
  not rechecked.
- **Event treasure and pending monster loot.** In the original, an Event reward
  delivers staged monster items too, and with monster gold pending it delivers
  them twice; MMModern keeps this original bug. The pin saves and restores
  pending treasure around Events only when the bitwise `gold & gems` is nonzero,
  so for example 5 gold and 2 gems are not saved. [Evidence](original-quirks.md#sv-event-loot-stash). Pin:
  differs; master not rechecked.
- **Unused monster drop fields.** The pin gives fields 8-21 zero chance, while
  MMModern refuses them before any draw. Field 7, used by Darkside's Doom
  Knight and Sandro, draws once and drops nothing.
  [Evidence](original-quirks.md#sv-unused-drop-fields). Pin: differs; master
  not rechecked.
- **Miscellaneous monster drops.** A monster can drop a miscellaneous item,
  such as a wand, in the original; ScummVM stages a copy of an accessory slot
  instead and loses it. [Evidence](original-quirks.md#sv-misc-monster-loot). Master: differs.
- **Who receives loot.** When no suitable member has room, the original also
  gives items to sleeping, unconscious and dead members; ScummVM skips
  disabled and dead members.
  [Evidence](original-quirks.md#sv-loot-recipients). Master: differs.
- **One kind of pack full.** If no one has room for another weapon, say, the
  original replaces the first character's last weapon with it; ScummVM
  discards the new item.
  [Evidence](original-quirks.md#sv-category-full-replace). Master: differs.
- **Generated items.** Shops, treasure and drops use the original's random
  draws, and charged items get 3 to 10 charges. ScummVM numbers categories and
  subtypes from 0, skips a draw and gives 1 to 8 charges, so different items
  appear. [Evidence](original-quirks.md#sv-makeitem-draws). Master: differs.
- **Identify** lists the classes that can use the item in the original;
  ScummVM's list tests another item and the owner's class.
  [Evidence](original-quirks.md#sv-identify-classes). Master: differs.
- **Broken and cursed weapon names** show only the prefix and base type in the
  original (Identify still shows the real properties); ScummVM keeps the
  suffix. [Evidence](original-quirks.md#sv-broken-weapon-names). Master: differs.
- **Discarding the Xeen Slayer Sword.** The original refuses to discard it
  with its own message; ScummVM lets it go. Rule established in M77 Part 0;
  implemented in M77 Part A in exploration and combat.
  [Evidence](original-quirks.md#sv-discard-xeen-slayer). Pin: differs; master not rechecked.
- **Removing a cursed Misc item.** The original's Remove ignores the Misc
  category; ScummVM shows "You cannot remove a cursed item!". Implemented in
  M122.
  [Evidence](original-quirks.md#sv-remove-misc). Pin: differs; master not rechecked.

## Magic

- **Pathfinder movement.** DOS requires two Pathfinder holders to cross outdoor
  wall types 3 and 6; the pin permits them without the skill. MMModern implements
  the DOS wall consumer and counts holders regardless of condition.
  [Evidence](original-quirks.md#sv-pathfinder-movement). Pin: differs; master not rechecked.
- **Pain** does 8 physical damage to the first monster group in the original,
  with normal resistance and save; in ScummVM it does nothing.
  [Evidence](original-quirks.md#sv-pain). Master: differs.

## Events

The DOS dispatch comparisons below specify the faithful per-input rule;
implemented coverage remains in project status. These entries were checked
against the pin; master was not rechecked.

- **Original map data.** [MMModern plays the installed Events and objects without the pin's data patches](original-quirks.md#sv-pin-data-patches): the Ellinger's Tower curtain slot, the two map-62 pit landings, the distant Clouds 24 statue and the Desert Paladin stone copies, which DOS also leaves in view after a stone is used. Pin: differs; master not rechecked.
- **Darkside object exchanges.** DOS exchanges the objects' positions; the
  pin changes a copy and leaves the map unchanged.
  [Evidence](original-quirks.md#sv-darkside-exchange-objects). MMModern exchanges
  positions through its saved object overrides; pin: differs; master not rechecked.
- **Enchanted reward records.** DOS identifies empty Misc staging slots by
  container, clears their broken/cursed flags when assigning charges, and
  treats high item codes as signed. The pin differs at these record edges.
  [Evidence](original-quirks.md#sv-darkside-enchanted-record). MMModern retains the
  DOS record writes and category split; pin: differs; master not rechecked.
- **Numbered choices.** DOS ignores Escape: the last numbered choice cancels.
  Compact Text-off NPC choices move down; the pin keeps the normal layout.
  [Evidence](original-quirks.md#sv-darkside-numeric-choice). MMModern retains the
  DOS input, layout and signed target lines; pin: differs; master not rechecked.
- **Scripted fall damage.** DOS reads past the CD's three-parameter records,
  usually taking the next record's length as damage; the pin supplies zero.
  Three end-of-resource reads take a history-dependent byte in DOS;
  MMModern uses zero there, as the pin does
  ([approved deviation](original-quirks.md#dev-fall-damage-zero)).
  [Evidence](original-quirks.md#sv-darkside-fall-damage). MMModern retains the
  in-resource reads and signed damage; pin: differs for the settled reads;
  master not rechecked.
- **Unused wall slots.** Seven Darkside Events write invisible, unsaved DOS
  slots; the pin instead indexes beyond its live-sized wall array.
  [Evidence](original-quirks.md#sv-darkside-unused-wall-slots). MMModern accepts
  allocated unused slots without visible or saved state in `XeenWorld::applyMoveWallObject`;
  pin: differs; master not rechecked.
- **Map-29 monster branches.** Four absent-monster branches end without a
  matching line in DOS because their targets are signed; the pin uses
  positive target lines. Monster 31 itself is in range.
  [Evidence](original-quirks.md#sv-darkside-mapflag-lines). MMModern ends the signed
  negative-target scan and omits its preflight branch in `XeenEventInterpreter`;
  pin: differs; master not rechecked.

- Flags and the stepped-cell bitmap are packed most-significant bit first,
  as DOS reads them; the pin uses least-significant bit first. The original
  initial data holds no set bit, so the difference is not observable today.
  [Evidence](original-quirks.md#sv-flag-bit-order).
- Either mouse button is the same coordinate-only click in the CD game.
  A 3D click normally runs manual Events without Space's Wait. The pin
  distinguishes right-click and turns a view click into Space.
  [Evidence](original-quirks.md#sv-event-coordinate-mouse).
- DOS filters F10/F11/F12/Delete and translates Ctrl combinations before
  exploration dispatch. The pin forwards host key codes and modifier bits;
  its keypad 4/6 strafing also differs from the DOS turns. MMModern now applies
  the DOS translation before dispatch; F9 Save and keypad Equals remain host aliases.
  [Evidence](original-quirks.md#sv-event-key-translation).
- A manual Event resumes with the key its dialogs or clearing left behind.
  DOS does not flush all queued keys simply because a script executed; the
  pin does. Acknowledging "Nothing here" also has no general DOS key flush.
  [Evidence](original-quirks.md#sv-event-key-continuation).
- DOS's Nothing-here tail distinguishes a record match from an instruction
  setting its executed marker. The pin marks execution before every matching
  instruction, changing aborted/unmarked paths.
  [Evidence](original-quirks.md#sv-event-tail-marker).
- DOS clears its skipped-call flag at the next admitted Event scan, so a
  fight started by a draw reruns the cell's Events only while the latest call
  was skipped. The pin never clears that flag, so after one skipped call
  every later such fight reruns them.
  [Evidence](original-quirks.md#sv-event-skip-scan-clear).

- **The Vowelless Knight.** ScummVM accepts either spelling of one riddle
  answer, a documented workaround for a data error; the original, and
  MMModern, accept only the spelling in the data.
  [Evidence](original-quirks.md#sv-vowelless-knight). Master: differs.
- **The Dragon Tower mirror.** The original mirror entry points to the wrong
  place; ScummVM corrects it, MMModern keeps it.
  [Evidence](original-quirks.md#sv-dragon-tower-mirror). Master: differs.
- **Password prompts naming a missing text** use the map's first text in the
  original, an empty text in ScummVM.
  [Evidence](original-quirks.md#sv-confirmword-text0). Master: differs.
- **Locked chests.** The original decides from the chest's picture alone;
  ScummVM also skips the lock when the chest stands at x position 20. No
  locked chest in Clouds stands there, so no Clouds chest differs in play.
  [Evidence](original-quirks.md#sv-chest-locks). Master: differs in code only.
- **Clearing an Event spot.** A script that clears the party's spot keeps
  running in the original; ScummVM stops it.
  [Evidence](original-quirks.md#sv-make-nothing-here). Master: differs.
- **Mr Wizard in combat.** The original ends the fight and then puts the
  party on Vertigo's run position facing East; the pin loads Vertigo but
  keeps the party's coordinates from the fight.
  [Evidence](original-quirks.md#sv-mr-wizard-combat). Pin: differs; master not rechecked.
- **The Sphinx sarcophagus.** Its strength test reads only temporary Might in
  the original, like every such test; ScummVM reads full Might there, a
  documented workaround. [Evidence](original-quirks.md#sv-sphinx-might). Pin: differs; master not rechecked.
- **Misc item Event tests** compare the item's material in DOS; the pin compares
  its ID. No Clouds Event uses these operands. [Evidence](original-quirks.md#sv-if-misc-material). Pin: differs; master not rechecked.

## Services

- **Rivercity Food** fills to 60 rations per active member for 50 gold in DOS;
  the pin fills to 50, with the same offer text.
  [Evidence](original-quirks.md#sv-rivercity-food). Pin: differs; master not rechecked.
- **Newcastle's Temple prices** retain the last Temple's surcharges and
  Donation price in the DOS process, even across New Game or Load; a fresh
  process starts with all five zero. The pin resets them on every visit.
  [Evidence](original-quirks.md#sv-temple-map74-carry). Pin: differs; master not rechecked.
- **Food on an untabled Clouds map** skips the offer assignments in DOS;
  the pin assigns 15 rations per member for 10 gold and text 75. No original
  Clouds Tavern uses this path, and its exact DOS text is not established.
  [Evidence](original-quirks.md#sv-untabled-food). Pin: differs in control flow; master not rechecked.
- **Tavern tips cycle through the original list.** DOS advances the map's
  index modulo 15 on Clouds; the pin divides and repeats the early tips.
  The original also selects the proper tip group for Clouds town 30.
  [Evidence](original-quirks.md#sv-tavern-tip-cycle). Pin: differs; master not rechecked.
- **Repeated Temple purchases each add a day.** Two successful Heal/Uncurse
  actions cost three days on departure in DOS; the pin charges only two.
  Very large visit totals also keep DOS's word arithmetic and signed stock
  regeneration test.
  [Evidence](original-quirks.md#sv-temple-visit-time). Pin: differs; master not rechecked.
- **Raising the dead.** The original leaves the hit-point part out of the
  Temple's Heal price below zero HP, so raising a dead character usually costs
  10 gold per level less than in ScummVM.
  [Evidence](original-quirks.md#sv-temple-negative-hp). Master: differs.
- **Attribute-material prices.** The original adds the material's attribute
  bonus; ScummVM reads another table out of range, so buying, selling and
  repairing these items cost a different amount.
  [Evidence](original-quirks.md#sv-attribute-material-price). Master: differs.
- **Bronze prices.** Bronze takes a quarter off the price; ScummVM charges only a
  quarter of it.
  [Evidence](original-quirks.md#sv-bronze-price). Pin: differs; master not rechecked.
- **Fix and Identify prompts** appear swapped in ScummVM, whose English text
  orders the two verbs unlike the CD.
  [Evidence](original-quirks.md#sv-fix-identify-order). Master: differs.
- **Huge Bank amounts** are refused in the original; ScummVM reads the entry as
  a signed number and handles them differently.
  [Evidence](original-quirks.md#sv-bank-amount-entry). Master: differs.
- **Rings at the Smith.** ScummVM turns each ring in the Smith's stock into a
  pendant when listing it, a slip for its icon; MMModern keeps the ring.
  [Evidence](original-quirks.md#sv-smith-accessory-id). Pin: differs; master not rechecked.
- **The Arena.** The original chooses five species before generating the
  monsters and writes 21st, 22nd and 23rd; the pin chooses a species per
  monster and uses `th` above nine. [Species](original-quirks.md#sv-arena-species-pool),
  [ordinals](original-quirks.md#sv-arena-ordinal). Pin: differs; master not rechecked.
- **Experience from level 12.** [Each level from 12 adds 1,024,000 to the
  threshold](original-quirks.md#sv-level-thresholds), and the sheet, Training
  and the ending score agree. The pin's level-11 and level-12 thresholds
  coincide, so its Training from 12 to 13 is free and its sheet shows 1,024,000
  less from level 13. Pin: differs; master not rechecked.

## Presentation

- **Quest Items titles.** [The Darkside title comes first when only Darkside items are held](original-quirks.md#sv-quests-darkside-title), as DOSBox play shows; the pin lists one item before it. Pin: differs; master not rechecked.
- **CD FM driver.** The maintainer chose
  INTRO.CC `promus` on pinned Nuked in OPL3 stereo on 2026-10-21. DOS uses two patches/banks per voice,
  22-byte FX definitions and its own FX dispatch/cache quirks. The pin uses
  OPL2 and blastmus data. Pin: differs; master not rechecked. No listening
  comparison is claimed.
  [Details](original-quirks.md#sv-cd-promus-fm-banks)
- **AdLib pointer cutoff.** INTRO admus's postprocess cutoff also corrupts
  three music instrument pointers; the pin keeps separate pointer and slide
  state. Pin 6814ee9b: differs; master not rechecked.
  [Details](original-quirks.md#sv-admus-pointer-cutoff)
- **AdLib attenuation selector.** INTRO admus accepts music selector 2;
  blastmus/specmus and the pin's shared AdLib driver accept 5. Pin 6814ee9b:
  differs for admus; master not rechecked.
  [Details](original-quirks.md#sv-admus-level-selector)
- **Mono voice-7 guards.** DOS tests the compatibility word differently by
  driver and handler, including blastmus's ineffective FX-patch guard. The
  pin has no equivalent guard; the original word initializes to zero.
  Pin 6814ee9b: differs for nonzero values; master not rechecked.
  [Details](original-quirks.md#sv-mono-fx-voice-guard)
- **FM timing and fade.** DOS runs approximately 72.80 Hz
  and fades on byte carry with persistent phase; the pin runs 72 Hz and tests
  an integer's sign. FX countdown skipping on music-due ticks agrees with DOS.
  Pin: differs; master not rechecked.
  [Details](original-quirks.md#sv-cd-fm-tick-fade)
- **Sound Blaster mixer.** DOS lowers the FM music on the card mixer during
  cutscene and entrance-scene speech on the installed promus/SB16 path
  (−20/−24 dB, restoring −16 dB) and sets
  the DAC 24 dB down at each program start. The pin scales music by a linear
  percentage with different values. Pin: differs; master not rechecked.
  [Details](original-quirks.md#sv-promus-pas-mixer)
- **Audio I/O timing approximation.** M94 keeps MT-32 polling/serialization
  cost in renderer timestamps, as OPL helper delays already are; its logical
  upload barrier preserves order without adding game time. DOS really
  busy-waits while BIOS time runs. This is a maintainer-approved approximation
  to DOS, not a new pin-equivalence claim; installed 3/10 stays unchanged.
  Master not rechecked.
  [Details](original-quirks.md#dev-audio-io-cost-clock)
- **Deferred audio devices.** The approved temporary restriction (2026-10-27)
  substitutes exact nullmus/nullsnd behavior, including fixed BIOS timing,
  no device waits and nullmus's mixer init, plus one notice. Original deferred
  drivers have fades, blocking, clock changes and wave/tap mixer writes.
  This replaces DOS behavior, not a pin-equivalence claim; master not rechecked.
  [Details](original-quirks.md#dev-m94-deferred-null)
- **Other-device MT-32 rules.** The rolmus profile follows the DOS resource
  upload, inclusive effect id 180, FX note-off selection and unsigned/cache-driven
  fade, rather than the pin's reset, adjusted MIDI levels and signed fade test.
  Pin 6814ee9b: differs; master not rechecked.
  [Details](original-quirks.md#sv-rolmus-protocol)
- **Rolmus fade's first cache.** The approved fixed index 8 replaces DOS's
  interrupted foreground BX. The pin also starts with channel 8 but returns
  before channels 6..0 and differs in phase and early-stop handling. Pin
  6814ee9b: differs; master not rechecked.
  [Details](original-quirks.md#dev-rolmus-fade-bx)
- **MT-32 rhythm level after a fade.** MMModern puts back the level the rhythm
  channel had before a music fade, so drums and effects are not left quiet.
  The pin, like DOS, leaves it lowered until a song or effect sets it.
  Approved deviation; pin 6814ee9b: differs; master not rechecked.
  [Details](original-quirks.md#dev-rolmus-rhythm-restore)
- **Unavailable original digital devices.** M94's approved deviation
  (2026-10-27) uses notice/title return for EXE digital 3/4/9 instead of the
  DOS disk-error exit for absent INTRO rolsnd/cansnd/covsnd. DAT 3/4 follows
  nullsnd; DAT 9 stays deferred with notice and silence. This is an approved
  deviation from DOS, not a claim
  of matching the pin's EXE behavior. Master not rechecked.
  [Details](original-quirks.md#dev-xeen-unavailable-digital)
- **CD party audio options.** DOS saves four party options;
  New Clouds defaults to Efx/Music on, Text off and Speech on. Efx off gates
  playback/status without stopping active sound. The pin uses global settings
  and stops FM FX. Pin: differs; master not rechecked.
  [Details](original-quirks.md#sv-cd-audio-party-options)
- **Song process state.** DOS keeps same-name music, handles
  pending fade/CD waits while accepting input, and restarts the loaded buffer
  when Music is enabled. Load does not replay a Music-off toggle. The pin
  ignores fade arguments and clears the current name on stop.
  Pin: differs; master not rechecked.
  [Details](original-quirks.md#sv-cd-song-process-state)
- **Mirror, Stone and monster-death sounds.** DOS confirms a mirror name
  with effect 51, uses 37 for a monster's Stone attack and requests 4 when a
  monster dies. MMModern follows those calls; the pin uses 61/35, 38 and no
  death cue respectively. [Evidence](original-quirks.md#sv-dos-fm-effects).
  Pin: differs; master not rechecked.

- [Sphinx refusal sample](original-quirks.md#sv-sphinx13-descriptor): DOS
  plays `sphinx13.voc` despite its damaged descriptor, preserving its
  2.67-second speech interval. The pin rejects its header and skips that
  interval. Pin: differs; master not rechecked.
- [Entrance speech cadence](original-quirks.md#sv-scene-speech-cadence):
  Reaper and Dwarf speech use two BIOS ticks per iteration; loops without
  explicit waits use the DOSBox-observed two retraces at 70 Hz. The pin
  uses `WAIT(1)`. DOS retreats on Reaper refusal and draws Sphinx retreat
  indices 0..8; the pin retreats on Reaper success and draws Sphinx 0..7.
  Installed DOS defaults show no captions; Effects-off captions advance
  one character per qualifying two-BIOS-tick interval, including long records. Pin: differs; master not rechecked.

- **Control panel and saves.** MMModern uses the original panel, Save As
  included, and its ten-slot chooser; ScummVM rearranges the panel and uses its
  own save dialog, shared by all its games.
  [Evidence](original-quirks.md#sv-control-panel). Master: differs.
- **Combat health colors** change at a quarter of maximum HP in the original,
  at half in ScummVM. [Evidence](original-quirks.md#sv-combat-name-colors). Master: differs.
- **Danger Sense animation** runs in phase with the Spot Secret Doors
  indicator in the original; ScummVM draws it one frame ahead. Rule
  established in M77 Part 0 and implemented in M77 Part C.
  [Evidence](original-quirks.md#sv-danger-sense-frame). Pin: differs; master not rechecked.
- **Quests and Awards scrolling** uses the Up and Down arrows (and keypad 8
  and 2) and the on-screen buttons in the original; ScummVM also accepts U
  and D in Quests and only U and D in Awards. Rule established in M77 Part 0
  and implemented in M77 Part B.
  [Evidence](original-quirks.md#sv-quest-award-scroll-keys). Pin: differs; master not rechecked.
- **Choosing a member who cannot act** brings a refusal and a new choice in the
  original; ScummVM waits silently.
  [Evidence](original-quirks.md#sv-whowill-refusal). Master: differs.
- **Reward sparkles** also mark Event gifts of gold, gems, food, SP, armor
  class and levels, and changes of sex, race or class; ScummVM sparkles for
  fewer gifts. [Evidence](original-quirks.md#sv-event-sparkles). Master: differs.
- **Speaking shopkeepers.** The Clouds Smith and trainer animate while
  speaking; ScummVM omits the Smith's animation and ties the trainer's to the
  opposite sound state.
  [Evidence](original-quirks.md#sv-service-speaking-animation). Master: differs.
- **Talking faces** move exactly as long as the CD speech lasts; ScummVM uses a
  countdown and reads the cue times differently.
  [Evidence](original-quirks.md#sv-cd-speech-timing). Master: differs.
- **Pacing.** Treasure messages, portrait damage flashes and the party's death
  keep the original's pauses and order; ScummVM's differ in length or order.
  [Treasure](original-quirks.md#sv-treasure-waits),
  [damage](original-quirks.md#sv-damage-waits),
  [death](original-quirks.md#sv-death-fire-pacing). Master: differs.
- **Spell lists** have no dead line between rows: a click between two spells
  selects one of them, while ScummVM's rows leave a one-line gap.
  [Evidence](original-quirks.md#sv-spell-row-height). Pin: differs; master not rechecked.
- **Indoor minimap edges.** The original fills the minimap's partial left
  column and top row along their whole length and keeps the party arrow on top
  of the party's own cell walls; ScummVM draws only one edge tile on each side
  and draws the arrow under those walls.
  [Evidence](original-quirks.md#sv-indoor-minimap-edges). Pin: differs; master not rechecked.
- **Scenery animation** includes its last frame, which ScummVM skips.
  [Evidence](original-quirks.md#sv-scenery-terminal-frame). Master: differs.
- **Original text and layout.** Item charge titles (without a stray glyph),
  the spell list's first row and balance, the Info screen's title and Walk on
  Water line and the Bank's wording come from the CD program; ScummVM's source
  itself notes its "Withdrawl" misspelling.
  [Charges](original-quirks.md#sv-charges-glyph),
  [spells](original-quirks.md#sv-spell-list-format),
  [Info](original-quirks.md#sv-info-title),
  [Bank](original-quirks.md#sv-bank-wording). Master: differs.

## Cutscenes

- **Clouds intro.** [Original mouth timing, animation, captions and skip rules](original-quirks.md#sv-clouds-intro-presentation) follow the calibrated EXE: 31-entry mouth tables, BIOS/retrace pacing, hardware-gated caption strip and Escape/scroll-specific skipping. Pin: differs; master not rechecked.
- **Clouds ending input.** [Animation ignores keys and clicks](original-quirks.md#sv-clouds-ending-input), shared scrolls terminate on any key and acknowledgement holds require a keyboard result. Pin: broader key/mouse cancellation; master not rechecked.
- **Clouds ending captions.** [The first king speech uses the final speech's caption](original-quirks.md#sv-clouds-ending-captions), selected through DOS's every-NUL offsets and digital-device predicate. Pin: matching subtitle groups and different waits/settings; master not rechecked.
- **Clouds ending randomness.** [The EXE's private time-mixed source and inclusive modulo](original-quirks.md#sv-clouds-ending-rng) supply presentation randomness independently of Journey. Pin: engine random helper; master not rechecked.
- **Clouds ending parade.** [The power hold draws attack frame 3](original-quirks.md#sv-clouds-ending-parade-power), after the three attack frames 0..2. Pin: keeps frame 2; master not rechecked.

The Darkside items below concern the intro played at startup and from
Other Options:

- **Darkside repeat startup.** [The short path includes JVC and saves seen before the World logo](original-quirks.md#sv-darkside-startup-seen); D clears seen first, so an early Escape leaves the full story due. MMModern stores it in `settings.ini`; the pin omits short-path JVC and stores `seen_intro` after the World logo; master not rechecked.
- **Darkside sequencing.** [BIOS/retrace holds, measured pan strides and reset points](original-quirks.md#sv-darkside-sequencing) govern the pyramid, room and terminal holds. Pin: different wait timing, pan/zoom behavior, room counter and voice/draw ordering; master not rechecked.
- **Darkside captions.** [Hardware-gated records and scene-specific strip updates](original-quirks.md#sv-darkside-captions) include the combined final record and blank pharoh9a strip. Pin: subtitle settings, different records and update timing; master not rechecked.
- **Darkside speaking variants.** [The EXE's private time-mixed random source](original-quirks.md#sv-darkside-random) selects queen, Dark Lord and wizard frames. Pin: cycles by host time; master not rechecked.
- **Darkside audio and return.** [Hardware-selected themes, mixer commands, voice buffers and fresh-title return](original-quirks.md#sv-darkside-audio-return) follow explicit EXE calls. Pin: different volume/cue timing and return sequence; master not rechecked.
- **Darkside input.** [Escape-only story cancellation and non-abortable World frames](original-quirks.md#sv-darkside-input) preserve the two keyboard-shortened boundary holds. Pin: broader key/mouse cancellation; master not rechecked.

## Rare cases

- **Castle Xeen disappears after Clouds completion.** Main-map object 85 on
  map 27 follows saved completion without the pin's Darkside-only guard;
  loading a pre-win save retains the castle. Master not rechecked.
  [Details](original-quirks.md#sv-clouds-castle-removal)

These follow the original too, but are rarely or never visible in play; all
still differ in master. Event values: award removal, Walk on Water and Wizard
Eye values, Levitate and day tests, negative HP/SP tests, TakeOrGive's third
pair, and AlterEvent operands above 127 or after a CD cue
([1](original-quirks.md#sv-award-removal),
[2](original-quirks.md#sv-script-values),
[3](original-quirks.md#sv-hp-sp-unsigned),
[4](original-quirks.md#sv-takeorgive3),
[5](original-quirks.md#sv-alter-event-operand),
[6](original-quirks.md#sv-alter-event-playcd)). Wrapping counters: skills past
255 ([skills](original-quirks.md#sv-skill-byte-wrap)), age after 255 Aging hits
([aging](original-quirks.md#sv-aging-wrap)) and a Temple Eradicated counter
above 65 ([Temple](original-quirks.md#sv-temple-eradicated-wrap)). Curse Item
against the Xeen Slayer Sword
([Curse](original-quirks.md#sv-curse-item-slayer)). A map Run threshold of 128
or more, which no installed map uses
([Run](original-quirks.md#sv-run-threshold-unsigned)), and Bash difficulty bytes
in the same range, which DOS reads as unsigned and the pin as signed
([Bash](original-quirks.md#sv-bash-difficulty-unsigned)). A failed skill, award,
condition or spell test in an Event, whose value DOS leaves uninitialized: the
pin starts from a fixed value and MMModern refuses only when the unknown value
would decide the result ([If](original-quirks.md#sv-if-uninitialized)).

In two Bash cases both programs run outside their party or map data. Pin:
differs; master not rechecked.

- **Bash with nobody able to act.** [The attempt runs without injury or Might](original-quirks.md#sv-bash-nobody-able); the pin reads outside its party array.
- **Bash at an indoor map edge.** [A passable wall with nothing beyond it is refused](original-quirks.md#sv-bash-map-edge); the pin, like DOS, moves the party off the map.

## Approved deviations

Deliberate differences from the original, approved by the maintainer and kept
apart from the fidelity differences above.

- **Title won markers and Darkside seen state in MMModern settings.** Three win booleans in
  `%LOCALAPPDATA%\MMModern\settings.ini` gate the title independently of the
  saved party. Failed publication shows a notice and keeps the previous won value;
  no score, original CFG bytes or byte-18 CPU-option overlap is written. Since
  M93 another boolean records whether the Darkside intro was seen,
  instead of the original `XEEN.CFG`.
  Master not rechecked. [Details](original-quirks.md#dev-clouds-won-store)
- **Recoverable Inn and ending save failures.** Sign In, Exit, a confirmed Delete and the
  Create return show an error and allow retry, retaining the paid day, the
  edited party, the deletion or the advanced rolls; quitting stays possible.
  The ending retries its first captured bytes and score without repeating
  the tail; the successful write resets the play-time mark.
  DOS terminates on the checked disk failures. The pin has no corresponding
  Inn forced slot writes; the ending retry is MMModern's approved policy,
  without a claim about the pin's ending I/O failure handling.
  [Details](original-quirks.md#dev-inn-save-recovery)
- **No "phantom" steps.** Releasing a movement key stops the party after the
  step in progress; the original queues up to ten repeats and keeps walking. A
  tap still moves one step. [Details](original-quirks.md#dev-no-phantom-steps)
- **Saves record changes, not whole maps** (positions, flips, an opened
  chest's picture index, cells, Events), with the same result in play.
  Saves are not compatible with the original games or ScummVM.
  [Details](original-quirks.md#dev-map-state-deltas)
- **CD speech timing** uses exactly the interval the original requests, with
  no guessed drive delay. [Details](original-quirks.md#dev-cd-speech-delay)
- **Spawn animation.** A spawned monster's first frame is chosen without
  affecting the game's random sequence.
  [Details](original-quirks.md#dev-spawn-frame-random)
- **Mirror list bounds.** The mirror accepts only the CD list's destinations;
  the original could read one entry past it.
  [Details](original-quirks.md#dev-mirror-bound)
- **One password prompt.** A Clouds prompt with only an alternate answer always
  takes the ordinary success path; in the original an uninitialized value
  could rarely pick another. [Details](original-quirks.md#dev-confirmword-alternate)
- **No "Please Wait..." box.** Maps load without the original loading box,
  as in ScummVM. [Details](original-quirks.md#dev-no-please-wait)
- **No disc-change prompt.** MMModern reads both discs without the original's
  "Press CTRL+F4" prompt, as ScummVM does.
  [Details](original-quirks.md#dev-no-disc-prompt)
- **"Oops..." while falling.** A fall shows the original "Oops..." box for
  four retraces before the scream; the pin shows it only during its instant
  load. [Details](original-quirks.md#dev-fall-oops)
- **Skipped Event window before combat.** MMModern acknowledges window 38
  and finishes the skipped Event before combat attaches. DOS and the pin draw
  before acknowledgment, allowing combat inside that unfinished call.
  [Details](original-quirks.md#dev-skipped-window-first)
- **Endless Event loops stop.** An Event that runs 1,024 instructions
  without asking the player anything stops with a notice; ScummVM, like the
  original, has no limit. Answering a prompt starts a new count, so the
  Darkside dials turn as often as the player likes. Master not rechecked.
  [Details](original-quirks.md#dev-event-dispatch-cap)
- **Refused Events are discarded.** An unsupported instruction or permanently
  failing Event picture ends the Event with a notice and discards its gameplay
  effects; ScummVM has no corresponding failure path. Master not rechecked.
  [Details](original-quirks.md#dev-event-presentation-abandon)

- **Darkside music.** [Load replays the saved song without drawing](original-quirks.md#dev-darkside-load-music), preserving gameplay RNG; the pin selects anew. The original approval is dated 2026-10-30. The maintainer approved the M106 extension on 2026-11-01: a Darkside win save keeps map 51's song in Castleview until the next arrival, whereas DOS draws from the camera row on Load. Outdoors follows DOS row 0; the pin indexes by wall kind. Pin: differs; master not rechecked.
- **Castleview text.** [The Event at `(30,20)` temporarily forces text](original-quirks.md#sv-castleview-force-text), as DOS does even with Text off. The pin has no corresponding override. Pin: differs; master not rechecked.

## What ScummVM has that MMModern does not yet

ScummVM plays the whole game today; MMModern is young. The full list of gaps is
in [project status](project-status.md#known-gaps):

- **Sound:** CD `promus` and the mono `admus`, `blastmus` and authenticated
  INTRO `specmus` OPL profiles are supported, as is MT-32 `rolmus` with the
  player's 1.07 control and PCM ROMs. Music 5/7/8/9 and digital 1/2/5/8/9 use
  the approved null-driver restriction.
- **Platforms and editions:** MMModern runs on 64-bit Windows and 64-bit x86
  Linux (the Steam Deck included) with the English World of Xeen CD, and can
  lay the old-games.ru Russian translation over it; ScummVM covers many platforms,
  editions and languages, and Swords of Xeen.

Next steps are in the [roadmap](roadmap.md).
