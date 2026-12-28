# Milestone 128 - 3D view study

**Tier B. Status: planned.** The study half of step 1.5 of the
[road to 1.5](roadmap.md#15-closing). It changes no game code, save or option.

## Goal

Answer one question for the maintainer: is an optional 3D view, built from the player's
own art, good enough to deserve a milestone after 1.5? The result is a short playable
demonstration and a written recommendation. "No" is a valid result, and 1.5 does not
wait for a feature.

The 3D view is a different picture, not a new way of smoothing the original one. Smooth
walking in the original view stays rejected.

## What is known

- **The original is not a real perspective.** A wall one cell wide measures 168, 104, 56
  and 24 pixels at the four distances drawn. A camera that matches the first two gives
  168, 104, 75 and 59. A 3D view can keep the near walls or the far ones, not both.
- **Walls are ready for 3D.** All six indoor styles have the front wall drawn flat in each
  of those four sizes, so a distant wall need not be a shrunken near one.
- **Floors and ceilings are not.** They exist only in perspective. Cobbles carry upright
  tufts of grass and town ceilings carry beams.
- **Trees and mountains** have one complete drawing and two side pieces. The original
  shrinks the complete one for distance. It shows only four cells ahead, so the
  repetition is seldom seen.
- **Objects** can have a different picture for each of four sides. Monsters are drawn from the front only.
- **The [community experiment](https://github.com/carbiecarbie/MMModern/issues/5)** by
  darabos shows walls, turning, objects and combat working. Its video also shows floor
  tiles as visible steps, a warped distance that bends while turning, and a view across
  the whole town, which the original never gives.
- **[OpenYAMM](https://github.com/pjasicek/openyamm)** offers an alpha World of Xeen in
  full 3D on 82 new maps. A 3D view here would be of value only as the original maps and
  art seen in 3D.

## Demonstration

A separate throwaway program outside the repository, with original art read from the
player's files. It walks and turns freely on the grid, without monsters acting, combat,
Events or saves. One key changes the view in place:

1. the original picture;
2. **true 3D**: a normal camera fitted to the two nearest walls;
3. **original distances**: far cells pulled away as in the original, by distance from the
   party instead of depth on screen, so that turning does not bend them.

Another key switches between steps as in the original and continuous motion. Places: a
Vertigo street and square, an interior with a ceiling, and a road beside a forest. One
monster and one object with four sides stand in the scene.

## Tasks

1. **Walls and camera.** Both 3D views, with the drawn sizes used by distance.
2. **Floors and ceilings.** Remove the perspective from the nearest rows, join the
   mirrored halves without a seam, and raise beams and grass tufts as separate pieces.
3. **Trees and objects.** Vary the drawing and its mirroring by cell, never by moment.
   Change an object's side at 45 degrees.
4. **Distance.** Show no more cells ahead than the original, fading the last one. Seeing
   farther would reveal monsters and places early, which changes the game.
5. **Judgment.** Inspect stills and films, then one blind comparison by Astra. Fix what
   they show in at most two rounds.
6. **Recommendation.** One page: what works, what does not, and the real cost of a
   feature (clicks in the view, doors, combat effects, darkness, six indoor styles, all
   outdoor surfaces, three graphics systems, Steam Deck).

Out of scope: voxels, new or generated art, HD textures, free look, and any change to
the game. The community branch is read for ideas and credited; its code is not copied.

## Decision

The demonstration is ready for the maintainer when:

- at rest, the two nearest walls are within two pixels of the original;
- floors show no steps or seams, and walls stay straight while turning in true 3D;
- it holds 60 pictures per second at 4K on the development PC.

A criterion that still fails after the two rounds is reported as a finding. The maintainer
then tries it once and chooses:

| Choice | Consequence |
| --- | --- |
| Leave it out | The reasons go to the roadmap and the subject is closed |
| Leave it to the community | The findings are offered in the issue, after the maintainer approves the text |
| Worth building | A proposal for its own milestone after 1.5, off by default |
