# Milestone 126 - Picture filters

**Tier B. Status: planned; implementation waits for the maintainer's word.** First half
of step 1.4 of the [road to 1.5](roadmap.md#15-picture). Save v26, Journey schema 9 and
content 14 are unchanged.

## Goal

Two new optional looks replace the two current CRT profiles on F11. The maintainer chose
both on 2026-12-28 from pictures of this game at 4K and Steam Deck size, beside the
unfiltered picture and the current profiles. Those pictures contain original art and
stay outside Git. Off remains the default and stays identical.

| Filter | Look | Replaces |
| --- | --- | --- |
| VGA Monitor | Soft edges, a light glow and a faint screen texture. Each of the 200 lines is drawn twice, as VGA did, so no dark gaps show | CRT VGA |
| Stylized CRT | 200 visible lines, a stronger glow and texture, slightly darker corners | CRT Phosphor |

**No curvature.** The maintainer dislikes it. A switch would crowd the menu, and a curved
picture would also need the pointer, the clicks and the host drawings to follow the curve.

## Approved values

Light is computed linearly (gamma 2.2). `lines` is the number of beams, `beam` the
Gaussian width of a line in dark and bright areas, `pitch` the phosphor groups across the
picture, `near` and `wide` the two glows.

| | lines | soft X | beam | mask | slot | pitch | near | wide | corners | black | gain |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| VGA Monitor | 400 | 0.40 | 0.27-0.40 | 0.22 | 0.04 | 900 | 0.12 | 0.020 | 0 | 0 | 1.05 |
| Stylized CRT | 200 | 0.48 | 0.22-0.38 | 0.36 | 0.12 | 560 | 0.20 | 0.07 | 0.10 | 0.0008 | 1.16 |

A phosphor group is never narrower than three output pixels. When the picture is too
small for the real pitch, the texture widens to three pixels and fades instead of
producing a coarse grid. Average light in the previews was about 1.06 and 1.20 times the
unfiltered picture.

## Tasks

1. **Effect.** Replace the one-pass shader in `SdlCrtFilter` with small glow passes at the
   game's resolution and one pass at output size. Keep one owner per renderer, lazy
   creation, reset on a lost context, and the "CRT unavailable" notice with the exact Off
   picture. The SDL renderer's state is restored after every draw.
2. **Overlays.** Damage numbers, hints, item windows, labels and the original pointer stay
   drawn after the filter, as today.
3. **Settings.** `window.ini` keeps the stored names `crt-vga` and `crt-phosphor`, so a
   player's choice moves to the matching new look and an older version still reads the
   file. Only the names shown change: F11 label, Setup, Windows launcher, Linux setup.
4. **Credits.** If no zfast_crt code remains, remove its notice from the Windows package
   and the AppImage. The new effect starts from PSModern's, by the same maintainer and
   under the same license.
5. **Documents.** Update the player guide, `original-quirks.md#dev-picture-filter`, its
   item in `scummvm-differences.md` and the README line if it no longer fits. Project
   status and history wait for closure.

## Risks

- **Steam Deck cost.** The previews took 0.1 to 1.1 ms per frame on the development PC's
  graphics card; the Deck was not measured. Measure on the weakest graphics available and
  report it. If a filter cannot hold the screen's rate, reduce the glow passes first.
- **Drivers without float targets.** Fall back to 8-bit targets or to the notice, never to
  a black picture.
- **Odd window sizes.** Check that lines and texture make no moving bands at 1080p, 1440p,
  4K, 1280x800, a free window size and the square-pixel aspect.

## Acceptance

- Off gives the same pixels as before.
- Rendered frames of town, outdoors, a covered interior, combat and a text dialog match
  the approved previews at 4K and Steam Deck size, within a small rounding tolerance.
- Text in menus and dialogs stays readable at 1280x800 with both filters.
- Existing `window.ini` files keep working; F11, Setup and both launchers agree.
- Tests cover the names, the F11 order, the fallback, the restored renderer state and the
  picture's average light.
- One independent review of the code; both complete suites pass.
- One short play-test by the maintainer: both filters in play, in a window and full screen.

## Motion

The other half of step 1.4 is a separate milestone, [M127](roadmap.md#15-picture). It
exists only for the kinds of motion the maintainer approves in trials, and nothing here
depends on it.
