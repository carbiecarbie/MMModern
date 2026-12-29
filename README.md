# MMModern

MMModern is a free, open-source engine for **World of Xeen** (*Might and Magic IV
and V*). It runs on Windows, Linux and Steam Deck without DOSBox and aims
to match the DOS game's rules, timing, graphics and sound.

<p>
  <b><a href="https://github.com/carbiecarbie/MMModern/releases/download/v1.5.0/MMModern-1.5.0-windows-x64.zip">Download for Windows</a></b>
  · <b><a href="https://github.com/carbiecarbie/MMModern/releases/download/v1.5.0/MMModern-1.5.0-x86_64.AppImage">Download for Linux and Steam Deck</a></b><br>
  <a href="https://github.com/carbiecarbie/MMModern#install-and-play">Install and play</a>
  · <a href="https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md">Player guide</a>
  · <a href="https://github.com/carbiecarbie/MMModern/blob/main/docs/controls.md">Controls</a>
</p>

> [!IMPORTANT]
> **You need the English two-CD edition of World of Xeen**, such as GOG's
> *Might and Magic 4-5*. The floppy versions won't work. MMModern includes
> no game data and leaves your installation untouched. [Required files][data]

## What's new in 1.5

The original interface, graphics and sound are still the defaults. The
shortcuts below work during play. MMModern remembers your choices.

### [Enhanced interface][enhanced] · Shift+F11

Enhanced adds mouse shortcuts and shows damage and healing. Both interfaces
use the same rules and saves.

| Damage numbers | Drag and drop |
| :---: | :---: |
| ![A white 12 above the orc shows the damage dealt][damage] | ![Dragging a short sword onto another character's portrait displays the Give label][drag] |

- **Combat.** White numbers show damage dealt to monsters. Party portraits
  show damage in red, critical hits in orange and healing in green.
  Hide the numbers in the Windows launcher or Linux setup screen.
- **Inventory.** Drag an item onto another character's portrait to give it to
  them. Drop a weapon on its owner's portrait to equip it. Right-click
  an item to compare it with what's equipped, even at the smith before you buy.
- **Spells.** Double-click a spell to cast it. Right-click to see its cost
  and its damage or healing at the caster's level. The Guild shows the same
  details before you buy.

### [Picture filters][display] · F11

| Off | VGA Monitor | Stylized CRT |
| :---: | :---: | :---: |
| ![Portrait with sharp, unfiltered pixels][off] | ![The same portrait with soft edges and a faint glow][vga] | ![The same portrait with visible scanlines and a stronger glow][crt] |

VGA Monitor softens edges. Stylized CRT adds visible scanlines and a
stronger glow. If you used CRT VGA or CRT Phosphor, MMModern switches to
the corresponding new filter automatically.

### Sound and turning

- **Ctrl+F11** switches [sound devices][sound] without restarting the song.
  You can now use Sound Canvas with your own SC-55 ROMs. The MT-32 also
  requires its own ROMs. PC Speaker plays effects only.
- **Alt+F11** toggles [smooth turning][turning]. The view rotates when you
  turn. Walking and combat keep their original pace.

Version 1.5 also fixes a freeze when opening some chests and a crash when
leaving Darkside shops. [Full release notes][release]

## What works

*Clouds of Xeen* and *Darkside of Xeen* are playable together, including
all three endings. An automated playthrough reached them all with one very
strong party. No player has confirmed a full campaign yet. See [known gaps][gaps].

MMModern supports CD speech from the GOG edition, [game controllers][pad]
and a separate [Russian fan translation][russian].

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

## Controls

Press **Escape** to skip the intro, then **Enter** at the title screen.
Choose **Start a New Game**, pick an empty slot and name your save.
To continue, choose **Load a Saved Game**. You have ten slots.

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

1. Close the game and launcher. Copy your whole [MMModern folder][files] somewhere safe.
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

- Read [how the game's rules work][rules], the
  [quirks we kept][quirks] and [where we differ from ScummVM][differences].
- See the [project status][status], the
  [roadmap][roadmap] and the [history][history].
- Build from source on [Windows][windows], [Fedora][fedora] or
  [Ubuntu under WSL][wsl]. The [development guide][dev] covers tests and
  developer tools. For the source of this release, use the `v1.5.0` tag.

[![CI on main](https://github.com/carbiecarbie/MMModern/actions/workflows/ci.yml/badge.svg?branch=main)][ci]
[![License: GPL-3.0-or-later](https://img.shields.io/github/license/carbiecarbie/MMModern)][license]

MMModern is an unofficial fan project, independent of Ubisoft, New World
Computing and ScummVM. Might and Magic names and artwork belong to their
owners. The code is licensed under [GPL-3.0-or-later][license]. The Windows
ZIP lists the bundled libraries in `THIRD-PARTY.txt`.

[release]: https://github.com/carbiecarbie/MMModern/releases/tag/v1.5.0
[damage]: https://raw.githubusercontent.com/carbiecarbie/MMModern/main/docs/images/enhanced-damage.png
[drag]: https://raw.githubusercontent.com/carbiecarbie/MMModern/main/docs/images/enhanced-drag.png
[off]: https://raw.githubusercontent.com/carbiecarbie/MMModern/main/docs/images/filter-off.png
[vga]: https://raw.githubusercontent.com/carbiecarbie/MMModern/main/docs/images/filter-vga.png
[crt]: https://raw.githubusercontent.com/carbiecarbie/MMModern/main/docs/images/filter-crt.png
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
[roadmap]: https://github.com/carbiecarbie/MMModern/blob/main/docs/roadmap.md
[history]: https://github.com/carbiecarbie/MMModern/blob/main/docs/project-history.md
[windows]: https://github.com/carbiecarbie/MMModern/blob/main/docs/dependencies.md#mmmodern-configuration-and-validation
[fedora]: https://github.com/carbiecarbie/MMModern/blob/main/docs/dependencies.md#native-fedora-development
[wsl]: https://github.com/carbiecarbie/MMModern/blob/main/docs/dependencies.md#linux-build-under-wsl-build-linux-rel
[dev]: https://github.com/carbiecarbie/MMModern/blob/main/docs/development.md
[ci]: https://github.com/carbiecarbie/MMModern/actions/workflows/ci.yml?query=branch%3Amain
[license]: https://github.com/carbiecarbie/MMModern/blob/main/LICENSE
