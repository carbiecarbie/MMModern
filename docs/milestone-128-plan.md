# Milestone 128 - General review for 1.5

**Tier B. Status: in progress.** The last step of the
[road to 1.5](roadmap.md#15-closing). It releases nothing: 1.5 needs the maintainer's
word. Save v26, Journey schema 9 and content 14 stay as they are.

## Goal

Check that what entered after 1.1.0 works together: Enhanced, the sound switch, the
picture filters and smooth turning, in both languages. Each was reviewed and played alone.
The review looks at where they meet, and at whether Original is still what 1.1.0 shipped.
It adds no feature. Defects it finds are fixed here.

## Checks

1. **Original unchanged.** Replay the 92 stages of the [M123](milestone-123-plan.md)
   campaign with today's code, from the same saves and seed, and compare every resulting
   save. Play the same steps in 1.1.0 and today with every option off, and compare the
   pictures. The only expected differences are the approved ones: Shift+F11, the
   Interface and Sound lines of the Control Panel and the renamed filters.
2. **Everything on at once.** Play town, outdoors, combat, casting, items, a shop, rest,
   the automap, a cutscene, Save and Load with Enhanced, a filter, smooth turning and
   sound switches together, in English and Russian, in 4:3 and square pixels, by keyboard,
   mouse and controller events. Change each option in the middle of another's work.
3. **Code where features meet.** One independent review of `v1.1.0..main`, aimed at shared
   state, input order, drawing order, timing and lifetime, not at each feature again.
4. **Saves and settings.** A 1.1.0 save opens today, and one written today with every
   option on opens in 1.1.0. `window.ini` survives both directions, a damaged value and
   every option together.
5. **Packages and documents.** The Windows ZIP and the AppImage start and offer every
   option. README, player guide, controls, deviations, notices and setup texts agree with
   the game and with each other.

## Acceptance

- Every difference in check 1 is approved or fixed.
- No defect found in checks 2 to 5 remains open without the maintainer's decision.
- Both complete suites pass on the final code, and every fix to game code is reviewed.
- One short session of the maintainer with everything on.
