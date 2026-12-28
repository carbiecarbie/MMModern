# Milestone 126 - Picture filters

**Tier B. Status: completed and accepted by the maintainer (2026-12-28).**
Implemented in `5f062ac` and released in
[1.5.0](https://github.com/carbiecarbie/MMModern/releases/tag/v1.5.0).
The filter half of step 1.4 of the
[road to 1.5](roadmap.md#15-picture). Save v26, Journey schema 9 and
content 14 are unchanged.

## Result

Two optional looks replaced CRT VGA and CRT Phosphor on F11, in Setup and in both
launchers. The maintainer chose them from pictures of this game at 4K and Steam Deck
size. Off is still the default.

| Filter | Look | Replaces |
| --- | --- | --- |
| VGA Monitor | Soft edges, a light glow and a faint screen texture. Each of the 200 lines is drawn twice, as VGA did, so no dark gaps show | CRT VGA |
| Stylized CRT | 200 visible lines, a stronger glow and texture, slightly darker corners | CRT Phosphor |

`window.ini` keeps the stored names `crt-vga` and `crt-phosphor`, so an earlier choice
moves to the matching new look and older versions still read the file.

**No curvature.** The maintainer dislikes it, and a curved picture would also need the
pointer, the clicks and the host drawings to follow the curve.

## How it works

`SdlCrtFilter` blurs the glow at the game's resolution, then one pass at output size
draws the lines, adds the glow and lays the phosphor texture over it, in linear light.
The approved values are the two `Look` constants there. A phosphor group is never
narrower than three output pixels: in a small picture the texture fades instead of
becoming a coarse grid. The effect starts from PSModern's; no zfast_crt code remains, so
its notices left both packages.

When the filter cannot run, the picture is shown without it, with the "CRT unavailable"
notice. An OpenGL driver that cannot draw to a texture used to stop the game in the
default 4:3 picture, with or without a filter; the next renderer is now used instead.

## Verification

- The game's effect matches the approved previews (PSNR 71 to 74 dB). Average light is
  about 1.07 times the unfiltered picture for VGA Monitor and 1.20 for Stylized CRT.
- Played in the real game on Windows, in 4:3 and square pixels and without render
  targets, and on Linux with the software driver: walking, combat, the map and dialogs.
- An independent review had five findings, all fixed.
- Windows and Linux each passed 438 tests. The maintainer approved both filters.
- Cost is 0.1 to 0.43 ms per frame on the development PC's graphics card. The Steam Deck
  was not measured.
