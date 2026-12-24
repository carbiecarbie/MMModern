---
name: verify
description: Checks an MMModern change by playing the real game - builds it, drives the actual window from a preset save with keys and clicks, looks at every picture, checks sound and saved state, compares with the original and reports in plain words. Use before committing a change to game code, when a task claims to be done, or when asked whether something works, looks right or matches the original.
---

# Verify MMModern

Answer one question: **does the change work in the real game, as in the
original?** Passing tests are not that answer. Do the noticing yourself: never
ask the maintainer to look for something you can find in a picture, a sound
level, a log or a save.

This does not replace the complete suites ([tools/AGENTS.md](../../../tools/AGENTS.md))
or the maintainer's acceptance. Say which of those is still pending.
Documentation-only changes need no verification.

## 1. Say what must be true

Read the task or plan and the whole diff, uncommitted files included. Write a
short list of what a player would see, hear or find saved, each line specific
enough to be wrong: "Space at the Castleview bank opens the deposit screen",
not "the bank works". Include:

- the changed behavior itself, by keyboard and by mouse when both reach it;
- one way it can go wrong: Escape, a refusal, no gold, a full pack, a dead member;
- one neighbor that shares the changed code and must **not** have changed;
- Save and Load when it touches anything that persists.

Scale it to the change: a one-line fix may need one route, a new service several.

## 2. Build and run the cheap checks

Build the affected targets plus `mmodern mmodern_test_save mmodern_save_dump`,
then run the affected tests and `ctest -L fast`, as in
[Building and testing](../../../AGENTS.md#building-and-testing) (under
`xvfb-run -a` on a machine without a display). Fix failures before playing. For
a commit that is already in, the affected tests are enough; verify it as it
stands now, and say so if later commits touched the same code.

Then see whether this machine can play. Without the original data (a cloud
session, for example) only the setup screen runs. Check what you can, and report
the rest as **not verified**. Never fill the gap by reasoning from code.

Setup shows its main page only for a recognized game folder. Without the data,
make a stand-in outside the checkout, never from original files: `GAME/XEEN.CC`,
`GAME/DARK.CC`, `GAME/INTRO.CC` and `WORLD/XEEN.DAT` with any content, plus a
28-byte `WORLD/XEEN.CFG`. Pass it to `--setup --game` and say so in the report.

## 3. Play it

[play.py](play.py) runs the real `mmodern` in an invisible X display, with a
private player folder and a copy of the save, so it never touches the
maintainer's screen, saves or settings. `--help` lists every step.

```sh
python3 .claude/skills/verify/play.py --preset m101-castleview \
  -c "save; key Up; key space; wait 2; key Escape; save"
```

- Start from the closest preset in [Developer test saves](../../../docs/development.md#developer-test-saves),
  with `--save` from an existing save, or with `--title` as a player starts.
  When no preset is close, walk there; propose a new preset rather than add one unasked.
- Keys are in [controls](../../../docs/controls.md). X spells some differently:
  `space`, `Return`, `period`, `equal`, `ctrl+Left`. Clicks use the original's
  320x200 coordinates.
- `save` works only where the game allows F9. It prints the map, position and
  every changed field, which settles gold, HP, items, flags, time and position
  better than a picture does. `expect` turns one into a pass or fail.
  The window title keeps the map the game started on: do not use it as evidence.
- To check Load, pass the run's `working.mmsave` to `--save` in a second run.
  For settings, pass the run's `xdg/MMModern`, or a folder with a prepared
  `settings.ini`, to `--player`.
- For a visual change, or to see that nothing else changed, build the previous
  revision in its own `git worktree`, play the same steps with `--build`, and use
  `--compare`. This is the strongest check: it shows the old defect beside the
  fix. Animation makes small differences: it tells you where to look, not who is
  right.

It needs `Xvfb`, `xdotool` and ImageMagick (Fedora: `xorg-x11-server-Xvfb
xdotool ImageMagick`; Ubuntu: `xvfb xdotool imagemagick`). On Windows, sync,
build and play in the [WSL clone](../../../docs/dependencies.md#linux-build-under-wsl-build-linux-rel),
keeping `--out` off `/mnt`. That does not cover Windows-only code such as the
launcher; check it on Windows or report it as not verified.

## 4. Look at the evidence

Open `sheet.png`, then open at full size every picture a claim depends on. For
each, write what is actually there **before** deciding whether it is right.
Look for:

- text cut off, overlapping, misspelled or in the wrong place;
- a "not supported yet" or refusal notice (these are drawn, not logged);
- wrong or missing sprites, portraits, buttons, colors or cursor;
- leftovers of the previous screen, or a dialog that did not close;
- `NO VISIBLE CHANGE` after an input that should do something;
- `silent` where the original plays an effect, voice or music. `sound.wav`
  shows that something played and when, not that it sounds right;
- any line under `LOG LINES TO EXPLAIN`.

A finished run means only that the game did not crash or hang.

Then compare with the original, in the order of authority the
[principles](../../../AGENTS.md#development-principles) set: DOSBox captures and
settled rules in [docs/rules](../../../docs/rules/README.md), then the pinned
ScummVM source. Check [original quirks](../../../docs/original-quirks.md) before
calling something a bug: it may be kept on purpose. With no evidence for how the
original behaves, say so.

## 5. When something is wrong

Repeat it once to be sure, keeping the shortest steps that show it. If the
change under verification caused it, fix it within the task's scope, then
repeat the failed route and the neighbor, not only the fixed step. If it was
already there, report it and leave it alone.

## 6. Report

Write to the maintainer in the language they use, for someone who has not read
the code. Lead with the verdict:

- **Works**: every claim was played and seen.
- **Broken**: what happens, what should happen, and the steps to see it.
- **Partly verified**: what works, which claims or platforms were not checked,
  and what is missing to check them.

Then one line per claim: what you did, what you saw, pass or fail. Show the one
to three pictures that prove the main result, or the defect. Name what was not
checked and why, including pending suites.

End with what needs a human, only for what
[Play-tests](../../../AGENTS.md#milestone-workflow) reserves for one: how it
sounds, how input feels, a real device, a case only DOSBox can settle. Give each
as one action and its expected result. If nothing does, say that nothing is
needed. During a milestone these go into its single session, prepared as in
[docs/playtests.md](../../../docs/playtests.md).

Never write "should work", never count a picture you did not open, and never
report a test result as if you had played it. Pictures and sound contain
original game material: keep them out of the checkout and out of Git.
