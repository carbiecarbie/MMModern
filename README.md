<h1 align="center">MMModern</h1>

<p align="center">
  <img src="https://raw.githubusercontent.com/carbiecarbie/MMModern/main/docs/images/title.png" width="640" alt="The World of Xeen title screen running in MMModern">
</p>

<p align="center">
  <b>Play Might and Magic IV and V together, as World of Xeen,<br>
  on Windows, Linux and Steam Deck.</b>
</p>

<p align="center">
  <b><a href="https://github.com/carbiecarbie/MMModern/releases/download/v1.5.0/MMModern-1.5.0-windows-x64.zip">Download for Windows</a></b>
  · <b><a href="https://github.com/carbiecarbie/MMModern/releases/download/v1.5.0/MMModern-1.5.0-x86_64.AppImage">Download for Linux and Steam Deck</a></b><br>
  <a href="https://github.com/carbiecarbie/MMModern/releases/tag/v1.5.0">What's new in 1.5.0</a>
  · <a href="https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md">Player guide</a>
  · <a href="https://github.com/carbiecarbie/MMModern/blob/main/docs/controls.md">Controls</a>
</p>

Lead six adventurers out of the town of Vertigo, explore ruined castles, learn
spells at the guilds and cross between the two sides of Xeen.

MMModern is a free, open-source engine for **Clouds of Xeen** and **Darkside
of Xeen**. It aims to play like the original DOS game, with the same rules,
timing, screens, music and voices. You don't need DOSBox.

> [!IMPORTANT]
> **You need your own copy of the game.** MMModern contains no game data and
> never changes your game files. Install the English CD version first, such as
> *Might and Magic 4-5* from GOG. If you only have the original CDs, see
> [which files you need][data].

| Explore the world | Fight monsters | Buy spells at a guild |
| :---: | :---: | :---: |
| ![A ruined castle in a forest clearing][explore] | ![The party facing a ninja and two barbarians][combat] | ![A guild master with a blue parrot, selling spells][guild] |

## What you can play

- **Both worlds.** Explore Clouds and Darkside, travel between them and reach
  all three endings.
- **The original sound.** Hear the Sound Blaster music and effects, and the
  CD speech that comes with GOG's version.
- **Your progress.** Keep up to ten saved games.

An automatic player has taken one party from New Game through all three
endings. No person has confirmed a full campaign yet. See the
[known gaps][gaps] for what is still missing.

A few extras are there if you want them:

- Switch to the [Enhanced interface][enhanced] for more mouse shortcuts, hints and damage
  numbers. Press **Shift+F11** while playing to change it.
- Play with a [game controller][pad].
- Give the picture the look of an old monitor with two [monitor filters][display].
  Press **F11** while playing to switch them.
- Turn on [smooth turning][turning] to see the view rotate when the party turns. Press **Alt+F11** while playing to switch it.
- Press **Ctrl+F11** to change [sound devices][sound] during play. The MT-32 and Sound Canvas use your own ROMs.
- Play in Russian with a separate [fan translation][russian].

## Install and play

Already playing an older version? Read [Updating](https://github.com/carbiecarbie/MMModern#updating) first.

### Windows

You need 64-bit Windows 10 or 11.

1. [Download the ZIP][zip] and extract all of it to a new folder, outside the
   game's folder. If you're reading this in the extracted folder, go to step 2.
2. Open `MMModern.bat`. Windows may show it as **MMModern**, a Windows Batch
   File. Don't open `mmodern`, the application next to it.
3. If it asks for a folder, choose the one where the game is installed. It has a
   `WORLD` folder inside.
4. Click **Play**. If it found the wrong copy of the game, use **Change game
   folder** first.

MMModern isn't digitally signed, so Windows SmartScreen may stop it the first
time. If you downloaded it from the link above, choose **More info** and then
**Run anyway**.

### Linux

You need a 64-bit PC (x86-64) with a distribution at least as new as Ubuntu
22.04. Install the game with a launcher such as Heroic, or copy the whole
installed folder from Windows.

1. [Download the AppImage][appimage] and allow it to run as a program in its
   file properties.
2. Open it. If it asks for a folder, go to the one where the game is installed
   and select **Use this folder**. It has a `WORLD` folder inside.
3. Select **Play**. If it found the wrong copy of the game, use **Change game
   folder** first.

Prefer the terminal? Run this in the download folder:

```bash
chmod +x MMModern-1.5.0-x86_64.AppImage
./MMModern-1.5.0-x86_64.AppImage
```

If nothing opens, [start it this other way][fuse].

### Steam Deck

1. Follow the Linux steps above in Desktop Mode.
2. To play in Game Mode, add the AppImage to Steam as a non-Steam game. Don't
   force a compatibility tool such as Proton on it.
3. To use the Deck's controls, tap **Game controller** on MMModern's first
   screen to turn it on, and choose Steam's **Gamepad** template.

The [Steam Deck guide][deck] also covers the keyboard layout and the Windows
version through Proton.

## Your first game

1. Watch the intro or press **Escape** to skip the story. At the title screen,
   press **Enter** to open the menu.
2. Choose **Start a New Game**. Pick an empty slot and press **Enter**, then type
   a name for the save and press **Enter** again.
3. Choose a difficulty. In **Adventurer**, your weapons hit harder. **Warrior**
   is the tougher choice.
4. Your party of six starts in the town of Vertigo. Click the buttons on the
   screen, or use these keys:

| Key | What it does |
| --- | --- |
| Up and Down | Walk forward and back, and open doors by walking into them |
| Left and Right | Turn |
| Ctrl + Left or Right | Step sideways |
| Space | Enter a building, talk or use what is in front of you. Time may pass. |
| Escape | Cancel or close |
| F1 to F6 | Open a character's sheet |
| S, C, B, R | While exploring: shoot, cast a spell, bash, rest |
| A, C, B, R | In combat: attack, cast a spell, block, run |
| M | Map |
| Tab | Save, load or quit |
| Alt + Enter | Switch between window and full screen |

To continue another day, choose **Load a Saved Game** at the title screen.

See [all the controls][controls], including the game controller and the
different letters used in Russian.

> [!TIP]
> **Keep a spare save.** Before you visit a tavern or an ending, press Tab,
> choose **Save As** and pick an empty slot. As in the original, the game saves
> over your current slot when you sign in at a tavern, open character creation
> there, delete a character, leave the inn or trigger an ending. The [player
> guide][saves] has the details.

## Updating

**Using the Windows version through Proton?** Follow the
[Proton steps][proton] instead. Your saves are in a different place.

1. Close the game and copy your whole [MMModern folder][files] somewhere safe.
   - On Windows, paste `%LOCALAPPDATA%\MMModern` into File Explorer's address
     bar to find it.
   - On Linux, it is usually `~/.local/share/MMModern`.
2. Install the new version as above, in a new folder on Windows. Point your Steam
   shortcut at the new AppImage if you have one.
3. Choose **Load a Saved Game**. Your saves should be there.

**Don't see your saves?** Stop before you start a new game or save, and
[follow these steps][restore].

Version 1.5.0 opens saves from every release since 0.16.0, and so will every
later 1.x version, as long as the game files are the same. Saves from DOS or ScummVM
don't work.

## Found a problem?

[Tell us about it on GitHub][bug]. Say which version and system you use, what
you did, what you expected and what happened. To add the technical details,
close the game and use **Copy diagnostics** on MMModern's first screen. On
Linux, open MMModern again to see it. Reports are public, so check them for
personal details, and please don't upload game files or ROMs.

## About the project

MMModern is written in C++ and reuses selected parts of [ScummVM][scummvm].
When the two disagree, it follows the DOS game. We study the original program
and compare the results with DOSBox recordings.

- **Curious?** Read [how the game's rules work][rules], the
  [quirks we kept][quirks] and [where we differ from ScummVM][differences].
- **Following along?** See the [project status][status], the
  [roadmap][roadmap] and the [history][history].
- **Building it?** Follow the steps for [Windows][windows], [Fedora][fedora] or
  [Ubuntu under WSL][wsl]. The [development guide][dev] covers tests and
  developer tools. For the source of this release, use the `v1.5.0` tag.

[![CI on main](https://github.com/carbiecarbie/MMModern/actions/workflows/ci.yml/badge.svg?branch=main)][ci]
[![License: GPL-3.0-or-later](https://img.shields.io/github/license/carbiecarbie/MMModern)][license]

MMModern is an unofficial fan project, independent of Ubisoft, New World
Computing and ScummVM. Might and Magic names and artwork belong to their
owners. The code is licensed under [GPL-3.0-or-later][license]. The Windows
ZIP lists the bundled libraries in `THIRD-PARTY.txt`.

[explore]: https://raw.githubusercontent.com/carbiecarbie/MMModern/main/docs/images/explore.png
[combat]: https://raw.githubusercontent.com/carbiecarbie/MMModern/main/docs/images/combat.png
[guild]: https://raw.githubusercontent.com/carbiecarbie/MMModern/main/docs/images/guild.png
[zip]: https://github.com/carbiecarbie/MMModern/releases/download/v1.5.0/MMModern-1.5.0-windows-x64.zip
[appimage]: https://github.com/carbiecarbie/MMModern/releases/download/v1.5.0/MMModern-1.5.0-x86_64.AppImage
[restore]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#restoring-a-backup
[proton]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#upgrading-on-proton
[saves]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#saves
[files]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#where-mmmodern-keeps-its-files
[deck]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#steam-deck
[fuse]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#if-the-appimage-doesnt-open
[sound]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#sound
[data]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#which-game-files-you-need
[turning]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#smooth-turning
[display]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#picture-filters
[russian]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#russian
[enhanced]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#enhanced-interface
[pad]: https://github.com/carbiecarbie/MMModern/blob/main/docs/controls.md#game-controller
[controls]: https://github.com/carbiecarbie/MMModern/blob/main/docs/controls.md
[bug]: https://github.com/carbiecarbie/MMModern/issues/new?template=bug_report.yml
[gaps]: https://github.com/carbiecarbie/MMModern/blob/main/docs/project-status.md#known-gaps
[scummvm]: https://www.scummvm.org/
[rules]: https://github.com/carbiecarbie/MMModern/blob/main/docs/rules/README.md
[quirks]: https://github.com/carbiecarbie/MMModern/blob/main/docs/original-quirks.md
[differences]: https://github.com/carbiecarbie/MMModern/blob/main/docs/scummvm-differences.md
[status]: https://github.com/carbiecarbie/MMModern/blob/main/docs/project-status.md
[roadmap]: https://github.com/carbiecarbie/MMModern/blob/main/docs/roadmap.md#towards-15
[history]: https://github.com/carbiecarbie/MMModern/blob/main/docs/project-history.md
[windows]: https://github.com/carbiecarbie/MMModern/blob/main/docs/dependencies.md#mmmodern-configuration-and-validation
[fedora]: https://github.com/carbiecarbie/MMModern/blob/main/docs/dependencies.md#native-fedora-development
[wsl]: https://github.com/carbiecarbie/MMModern/blob/main/docs/dependencies.md#linux-build-under-wsl-build-linux-rel
[dev]: https://github.com/carbiecarbie/MMModern/blob/main/docs/development.md
[ci]: https://github.com/carbiecarbie/MMModern/actions/workflows/ci.yml?query=branch%3Amain
[license]: https://github.com/carbiecarbie/MMModern/blob/main/LICENSE
