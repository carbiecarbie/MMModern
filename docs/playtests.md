# Maintainer play-tests

Read this before preparing a maintainer play-test. The root `AGENTS.md` says
when a play-test is worth holding and what to settle first. This file says how
to package a play-test and how to write its guide.

Sessions run on [native Windows](#native-windows-sessions) by default. Use the
Fedora section only on a native Linux host.

## Fedora KDE sessions

Keep one private, local directory per session and a subdirectory per item
outside the checkout, build, game installation and normal player folder.
Use the actual `build-linux-rel` executable under test. From Bash, set
`REPO`, `GAME` and `SESSION` to absolute paths:

```sh
umask 077
item="$SESSION/01-travel"
mkdir -p "$item"
cmake --build "$REPO/build-linux-rel" --target mmodern_test_save
"$REPO/build-linux-rel/mmodern_test_save" m78-playtest "$GAME" "$item/start.mmsave"
# Write a self-contained launcher with the verified local paths, including spaces.
{
  echo '#!/usr/bin/env bash'
  printf 'exec bash %q %q %q %q %q\n' "$REPO/tools/run-playtest.sh" "$item" \
    "$REPO/build-linux-rel" "$GAME" "$item/start.mmsave"
} > "$item/01-travel.sh"
chmod u+x "$item/01-travel.sh"
```

Open the launcher in Dolphin and choose **Execute** if prompted. Each run
gets a new `run-*/working.mmsave`, `console.log` and `xdg/MMModern/`.
An optional `xdg-seed/MMModern/` under the item supplies initial settings,
watched-intro state and private ROMs. Use ordinary copies. Retain the
numbered launcher, seed and every run's logs. Relaunch to restore the start.
Use the helper with `--setup` in place of the preset to start the setup
screen. Omit the final argument for normal player entry with the game path.
The [preset list](development.md#developer-test-saves) gives maps and starting
positions. Prefer a strong party unless its strength is what the item tests.

For a workstation smoke test, record the session type
(`echo "$XDG_SESSION_TYPE"`), SDL video driver and renderer, output device
and sound server. Start setup with an empty isolated user folder, browse
or discover the installation and check diagnostics. Play in a window and
full screen (Alt+Enter), walk, release the key and check frame pacing.
With the controller option enabled, try the D-pad, right stick and RT on a
connected controller. Check CD speech with `ellinger-speech`; select OPL and
then MT-32 with the player's identified ROMs in the private user folder.
The preset launcher passes the seeded CFG via `--xeen-cfg` to developer entry.
Record visible and audible results independently of automated dummy-driver
tests. Mark missing devices and unobserved items pending.

## Native Windows sessions

Keep one numbered CRLF `.cmd` per item. Set the UCRT64 runtime directory on
PATH and launch `build-rel\mmodern.exe` against a private working copy of
the preset from `build-rel\mmodern_test_save.exe`. Keep absolute paths and
the per-item user directory in the private launcher. Point
`MMODERN_SETTINGS_FILE` and `MMODERN_PLAYER_DIR` at that directory, so the title
menu never shows the maintainer's own saves. For DOSBox comparisons
retain the Windows `mmodern_dos_export --dosbox` launcher and overlay tools.

## WSL sessions (Linux build)

Existing WSLg sessions can invoke the same Bash play-test helper with
`wsl.exe --exec bash <script> <item-dir> <build-dir> <game-dir> <preset>`.
Use absolute Linux paths and keep the working saves on the clone's local
ext4 filesystem. The Windows folder holds the numbered launchers and guide.
WSLg relays graphics and audio. Check native input feel and audio on a native Linux host.
For a DOS comparison transfer a copy of the preset privately to Windows.


## The guide

Before asking for a play-test, write the guide as `Guia.md` in the session
folder, next to the launchers, in the maintainer's language and for a player
rather than a programmer. In the chat, link the file and say only how long the
session takes and what it is for.

- **Opening.** Say what the session is for, how long it takes, what the tests
  already proved and what only a person can judge. Then say how to open the game
  and give a table of the keys the session uses.
- **Size.** About 10-15 items and at most about 30 minutes, in route order. A
  milestone with little left unsettled gets fewer items.
- **Each item** gives:
  - its launcher;
  - where the party starts: the map's name and number, the coordinates and
    the facing;
  - numbered actions in game terms, with the key for each when it is not a move;
  - the expected result, in bold on the step where it shows: the concrete
    text, number, sound or frame, with its evidence;
  - **What to watch**: exactly where to look or listen, what is right, and what
    the defect looked like before the fix or would look like now;
  - **Why we are testing this**: what changed or is in doubt, and why it needs a
    person instead of a test.
- **Notes.** Put a `Notas.md` beside the guide with one line per item, to fill in
  with OK, skipped or what looked wrong. Ask what was done just before a failure.
- **Rehearse it.** Play every step yourself from the same saves before handing the
  guide over, and look at the pictures: a wrong key or starting state wastes the
  session.
- **Assume the maintainer has not played that content**, Darkside included:
  say where to go and what triggers it.
- **Movement by coordinates.** Give every move as the cell to reach and the
  facing to end with, for example "walk to (9,5), facing South". M shows
  the map's name, coordinates and facing. X grows to the East and Y to
  the North.
- **Fights.** Mention any fight the route may bring, and say how to win or
  avoid it.
- **DOSBox.** Mark each DOSBox comparison and give its starting point in
  DOSBox.
- For a DOS comparison, generate the preset and run `mmodern_dos_export`
  with `--dosbox` into a separate folder for that item. Use the generated
  launcher so each run backs up the old overlay and starts from the seed.
  For an immediate re-save item, compare `pristine/WORLD` with
  `overlay/WORLD` using `--diff` and `--resave-check`; name the slots in the
  guide and explain what the check settles.
- **Answers.** The maintainer answers in `Notas.md` or in the chat, by item number
  ("3 fail: ..."). A re-test after a fix covers only the failed items and reuses the
  folder.
