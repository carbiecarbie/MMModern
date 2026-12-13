# MMModern

Play **Might and Magic IV and V** together in **World of Xeen** on
Windows, Linux or Steam Deck. MMModern is an unofficial, open-source
engine that aims to match the original DOS game.

**You need your own English World of Xeen two-CD edition.** Use the
GOG installation (*Might and Magic 4-5*) or a [complete CD copy][data].
MMModern includes no game data and leaves your files unchanged.

## Download and play

| Version | Windows | Linux |
| --- | --- | --- |
| [0.20.1 stable][release] | [ZIP][zip] | [AppImage][appimage] |
| [0.21.0 preview][preview] | [ZIP][preview-zip] | [AppImage][preview-appimage] |

Use the x64 ZIP for Windows 10 or 11 and Proton, or the x86-64 AppImage
for Linux and Steam Deck. The preview adds [save recovery fixes][saves]
and accepts 28-byte `XEEN.CFG` files.

**Updating?** Close the game and back up your [user folder][files],
including `Saves`. On Windows, open `%LOCALAPPDATA%\MMModern`.
MMModern 0.x supports one current save format and may reject older
saves. If slots are missing, check the profile and game folder before
saving. See [how to upgrade or restore a backup][upgrade].

### Windows

1. On 64-bit Windows 10 or 11, extract the entire Windows ZIP to a new
   folder outside your game installation. If you're reading this in the
   extracted folder, you're ready for step 2.
2. Double-click `MMModern.bat`. If a folder picker opens, select the
   installation folder containing `WORLD\XEEN.DAT`.
3. Check the folder in the launcher and click **Play**.

### Linux

Install the GOG game with a launcher such as Heroic or copy your full
installation to Linux. Allow the AppImage to run as a program in its
file properties and open it. Or run these commands in the download folder.
Set `v` to `0.20.1` for the stable release or `0.21.0` for the preview.

```bash
v=0.20.1
app=MMModern-$v-x86_64.AppImage
chmod +x "$app"
./"$app"
```

[If FUSE is unavailable][fuse], use the extraction option.

1. If **Choose a folder** opens, enter the installation folder containing
   `WORLD/XEEN.DAT` and select **Use this folder**.
2. Check the folder on the setup screen and select **Play**.

### Steam Deck

Use the **Linux AppImage** in Desktop Mode. For Game Mode, add it to
Steam as a non-Steam game and leave forced compatibility off. If you
prefer **Proton**, use the Windows ZIP and add `mmodern.exe` with the
game path. Follow the [Deck guide][deck] for launch options and controls.

### Your first game

If the wrong folder appears, use **Change game folder**. Choose the
complete installation. A [CD copy][data] needs both the game archives
and the installed `WORLD` files. A bare `GAME` folder is incomplete.

After the Darkside intro, open the title menu. Choose **Start a New
Game**, an empty slot, a name and a difficulty. Your party starts in
Vertigo. **Load a Saved Game** resumes a party.

**Keep a spare slot.** Use **Save As** before entering a Tavern or
triggering an ending. The game writes to the current slot when you sign in,
return from Create, delete a character, leave the Inn or trigger an
ending, even through a mirror.

## Controls

Click buttons and portraits with either mouse button. In English, use
these keys to get started.

| Keys | Action |
| --- | --- |
| Arrows · Ctrl+Left/Right | Move and turn · Strafe |
| Space · Escape | Interact or continue · Back |
| F1–F6 · C | Choose a character · Cast |
| S / R / B | Shoot / Rest / Bash while exploring |
| A / R / B | Attack / Run / Block in combat |
| M · = | Map · Toggle automap |
| Tab | Save, Save As, Load or Quit |
| Alt+Enter · F11 | Toggle fullscreen · Cycle CRT filters |

Enable **Play with a game controller** on Windows or **Game controller**
in Linux setup. The [controller layout][pad] uses Xbox button names.
The left stick moves, the right stick points and RT clicks.
See [all controls][controls] and the [player guide][guide] for Steam
Input, [display][display], [sound and MT-32][sound] and the
[Russian fan translation][russian].

## What works today

Explore Clouds of Xeen and Darkside of Xeen, travel between them and
play all three endings with the original music, effects and CD speech.
We tested successive wins and reloads with a prepared party. A full
campaign from New Game through all three endings with one party remains
unverified.

The preview keeps the same save format as 0.20.1 (v26). With matching
CD data, we resumed one save from each of the six Windows releases from
0.16.0 through 0.20.1 on both Windows and Fedora. DOS and ScummVM saves
are incompatible.

![World of Xeen title screen in MMModern][title]

## Reporting a problem

[Report a bug][bug] with your version, platform, steps, expected result
and what happened. Include the map and coordinates if you can. Use
**Copy diagnostics** in setup or in the Windows launcher after closing
the game. On Proton or if startup fails, give the error or last screen.

Check [your user folder][files] for `logs/mmodern.log`. After one more
game launch, look for `mmodern-previous.log`. An early failure may leave
no log. Review any log or affected save before sharing it publicly.
Never upload original game files or ROMs.

## Building

To build the preview, use the `v0.21.0` tag. The `main` branch may contain
newer changes. Follow the [Fedora][fedora] or [Windows UCRT64][windows]
build instructions. Both use CMake, SDL2, zlib, Vorbis/Ogg and a
[pinned ScummVM checkout][pin].
See [development][dev] for entry modes and tests.

MMModern reuses selected ScummVM code and follows DOS behavior where
the two differ. See [ScummVM differences][differences], [game rules][rules],
[project status and known gaps][status], [roadmap][roadmap] and [history][history].

[![CI on main](https://github.com/carbiecarbie/MMModern/actions/workflows/ci.yml/badge.svg?branch=main)][ci]
[![License: GPL-3.0-or-later](https://img.shields.io/github/license/carbiecarbie/MMModern)][license]

## Disclaimer and license

MMModern is independent of Ubisoft, New World Computing and the ScummVM
project. Might and Magic names and assets belong to their respective
owners. MMModern and the reused ScummVM code are licensed under
[GPL version 3 or later][license]. The Windows ZIP includes `LICENSE.txt`,
`THIRD-PARTY.txt` and the bundled library licenses in `licenses/`.

[release]: https://github.com/carbiecarbie/MMModern/releases/tag/v0.20.1
[zip]: https://github.com/carbiecarbie/MMModern/releases/download/v0.20.1/MMModern-0.20.1-windows-x64.zip
[appimage]: https://github.com/carbiecarbie/MMModern/releases/download/v0.20.1/MMModern-0.20.1-x86_64.AppImage
[preview]: https://github.com/carbiecarbie/MMModern/releases/tag/v0.21.0
[preview-zip]: https://github.com/carbiecarbie/MMModern/releases/download/v0.21.0/MMModern-0.21.0-windows-x64.zip
[preview-appimage]: https://github.com/carbiecarbie/MMModern/releases/download/v0.21.0/MMModern-0.21.0-x86_64.AppImage
[guide]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md
[upgrade]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#upgrading
[files]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#where-mmmodern-keeps-its-files
[saves]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#if-saving-or-loading-fails
[deck]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#steam-deck
[fuse]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#starting-without-the-launcher
[display]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#display
[sound]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#sound
[russian]: https://github.com/carbiecarbie/MMModern/blob/main/docs/player-guide.md#russian
[pad]: https://github.com/carbiecarbie/MMModern/blob/main/docs/controls.md#game-controller
[controls]: https://github.com/carbiecarbie/MMModern/blob/main/docs/controls.md
[title]: https://raw.githubusercontent.com/carbiecarbie/MMModern/main/docs/images/title.png
[bug]: https://github.com/carbiecarbie/MMModern/issues/new?template=bug_report.yml
[fedora]: https://github.com/carbiecarbie/MMModern/blob/main/docs/dependencies.md#native-fedora-development
[windows]: https://github.com/carbiecarbie/MMModern/blob/main/docs/dependencies.md#mmmodern-configuration-and-validation
[pin]: https://github.com/carbiecarbie/MMModern/blob/main/docs/dependencies.md#pinned-scummvm-revision
[data]: https://github.com/carbiecarbie/MMModern/blob/main/docs/development.md#game-data-sources
[dev]: https://github.com/carbiecarbie/MMModern/blob/main/docs/development.md
[differences]: https://github.com/carbiecarbie/MMModern/blob/main/docs/scummvm-differences.md
[rules]: https://github.com/carbiecarbie/MMModern/blob/main/docs/rules/README.md
[status]: https://github.com/carbiecarbie/MMModern/blob/main/docs/project-status.md
[roadmap]: https://github.com/carbiecarbie/MMModern/blob/main/docs/roadmap.md
[history]: https://github.com/carbiecarbie/MMModern/blob/main/docs/project-history.md
[ci]: https://github.com/carbiecarbie/MMModern/actions/workflows/ci.yml?query=branch%3Amain
[license]: https://github.com/carbiecarbie/MMModern/blob/main/LICENSE
