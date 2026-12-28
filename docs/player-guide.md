# Player guide

Get the [1.5.0 release](https://github.com/carbiecarbie/MMModern/releases/tag/v1.5.0).
[Install and play](../README.md#install-and-play) covers each platform.
If you already play, [back up your saves before upgrading](#upgrading).
See [controls](controls.md) for the full keyboard and controller layouts.

## Upgrading

**Using Proton?** Follow the [Proton upgrade steps](#upgrading-on-proton)
instead of the native installation steps below.

1. Quit the game and launcher. Copy the entire
   [user folder](#where-mmmodern-keeps-its-files) somewhere safe outside
   the game and program folders. Keep every subfolder of `Saves`.
   `settings.ini` also keeps ending replays unlocked at the title.
2. Keep the old download. On Windows extract the new ZIP to an empty
   folder and open its `MMModern.bat`. On Linux make the new AppImage
   executable and open it. In Steam, point your existing native shortcut
   at the new file.
3. Use the same account and CD installation. Check the selected folder,
   language and sound. Load a familiar save, move, then use **Save As**
   in an empty slot. Restart and load the new slot to verify your progress.

### Upgrading on Proton

Close the game. Back up the entire [shortcut's profile](#with-the-windows-package-through-proton)
first. Keep the same Steam shortcut, name, target path and launch options.
Move the old program folder aside and put the contents of the newly
extracted folder at the old location. Check that the shortcut still points
directly to `mmodern.exe`. A different prefix can show an empty slot list.
Native Linux and Proton have separate profiles. Start the same shortcut
and verify your settings and progress as in step 3 above.

### Restoring a backup

**If your saves disappear**, stop before starting a new party. Check your
user folder, Steam prefix and CD data. Compare the subfolders of `Saves`
with your backup. To roll back, close the program, move the changed profile
aside, restore a copy of the backup to its original location and reopen the
previous version. Keep both copies until you've loaded the right party.

## Which game files you need

MMModern plays the English CD version of World of Xeen, not the floppy one.

- **From GOG** (*Might and Magic 4-5*): install it and keep the whole folder,
  including `WORLD`, the disc images, their `.INS` files and `MUSIC`.
- **From the original CDs:** copy the CD's `GAME` folder, which holds `XEEN.CC`,
  `DARK.CC` and `INTRO.CC`. The CD alone is not enough: put the `WORLD` folder
  of an installed English copy next to `GAME`, with its `XEEN.DAT`, `XEEN.CFG`
  and `XEEN.EXE`. Then choose the folder that contains both.
  This is enough to play. The CD speech also needs the discs' audio tracks and
  `.INS` files, which GOG's installation includes.

[Game data sources](development.md#game-data-sources) has the exact rules.

## Steam Deck

There are two ways to play on a Deck. The Linux AppImage has the setup screen
for the game folder, sound, language and controller. The Windows package also
runs through Proton, but its launcher does not, so the game folder goes into
the shortcut's launch options.

First install the English CD edition with a launcher such as Heroic or
copy the complete installation to the Deck. See
[which game files you need](#which-game-files-you-need).

### With the Linux AppImage

Download the AppImage and make it executable, as the
[README](../README.md#linux) describes. You can start it in Desktop Mode, or
add it to Steam as a non-Steam game and start it in Game Mode. Leave
Compatibility forcing off: this is the native Linux version.

Touch and the right trackpad click the setup screen's buttons, and Steam+X
opens the on-screen keyboard when you choose a folder. To play with the
Deck's controls, turn on the setup screen's **Game controller** row and use
Steam's **Gamepad** template, or keep the option off and use the
[keyboard layout](#keyboard-layout-for-the-deck) below.

### With the Windows package through Proton

Unpack the Windows zip outside the game folder. In Steam, add the unpacked
`mmodern.exe` as a non-Steam game and select Proton under **Compatibility**
in its Properties. Enter the game folder in the launch options, including
the quotes. If the game is in `/home/deck/Games/MM 4-5`, use

```text
"Z:\home\deck\Games\MM 4-5"
```

Start the shortcut from Game Mode. The launcher's **Sound setup** and
**Language** windows do not run under Proton, so the game uses the sound
devices of the installed game.

The Proton prefix is the Windows environment Steam keeps for this shortcut. In
Desktop Mode, show hidden files. In the default Steam library, open
`~/.local/share/Steam/steamapps/compatdata/`. Inside the shortcut's numbered
folder, follow `pfx/drive_c/users/steamuser/AppData/Local/MMModern/`. Identify
the profile by its log date and the game path in `logs/mmodern.log`. Check other
Steam libraries if the folder is missing.

Edit `window.ini` there while the game is closed. `aspect=square` fills the
Deck's 1280x800 screen, where the default `aspect=4:3` leaves side borders,
and `controller=on` turns on the game controller support. With the controller
on, choose Steam's **Gamepad** template; with it off, use the keyboard layout
below.

### Keyboard layout for the Deck

With the game controller option off, MMModern reads only the keyboard and
the mouse. In the shortcut's controller settings, start from the **Keyboard
(WASD) and Mouse** template and change it to this layout, which was played on
a Steam Deck:

| Deck control | Keyboard or mouse action |
| --- | --- |
| A / B / X / Y | Enter / Escape / Space / Tab (control panel) |
| D-pad and left stick | Arrow keys: forward, back, turn left and right |
| Left stick click / R1 | W (wait) / B (bash or block) |
| L4 / L5 / R4 / R5 | A (attack) / C (cast) / S (shoot) / R (rest or run) |
| Left trackpad, pressed at an edge | Up M (map), down I (info), right Q (quick reference), left F (quick fight) |
| Right trackpad or right stick / triggers | Mouse / left mouse click |
| L1 | Alt+Enter: window or fullscreen |
| Menu / View | Escape / Tab |

Click a portrait in place of F1-F6; touching the screen also clicks. Steam+X
opens the on-screen keyboard for names and number keys.

Do not bind one physical button to both a key and a controller button, or it
will act twice.

## Game controller

The original game has no controller support, so MMModern leaves it off until
you turn it on:

- Windows: tick **Play with a game controller** in the launcher.
- Linux: turn on the **Game controller** row of the setup screen.
- Proton, or by hand anywhere: set `controller=on` in `window.ini` while the
  game is closed.

A controller then plays the game, including the title, shops and typing names.
In Russian, press X to make the letter you just added a capital, as some
answers need, such as the mirrors' words. The [controller
layout](controls.md#game-controller) lists every button.

## Enhanced interface

MMModern plays with the original interface. The **Enhanced** interface adds
mouse shortcuts and changes no rule: the same saves work in both, and you can
switch whenever you like.

- While playing: open the control panel and click the **Interface** line, or press
  **Shift+F11**.
- Windows: choose it under **Interface** in the launcher.
- Linux: use the **Interface** row of the setup screen.
- By hand anywhere: set `interface=enhanced` in `window.ini` while the game is
  closed.

You can then drag items to a portrait to equip or give them, double-click to
equip or remove, and right-click to compare an item with what is equipped.
Everything but typed names and words has a button or a click: Wait, the map in
combat, the number pads and an ESC button wherever the original only takes the key.
A spell's description, also in the Guild, shows its cost and its damage or healing at
the member's level. The amount is what the spell carries: the target's resistance or
saving throw, an immunity, and the hit points it can lose or recover may lower it.
[Controls](controls.md#enhanced-interface) lists every action.

Casting opens straight on your list of spells: double-click one to cast it, or
right-click it to read what it does. The star below the view casts the last spell
again, and the mouse wheel moves long lists.

Damage appears for a second as a number: white above a monster, red on the
portrait of a party member, orange when the monster landed a critical hit. Green is
the hit points that a spell gave back. It counts blows, shots, spells, traps and dangerous
ground. A 0 means the damage was resisted completely; a miss shows nothing. To
play without them, turn off **Damage numbers** in the launcher or the Linux
setup screen, or set `damage_numbers=off` in `window.ini`.

Resting the pointer on a button of the main screen shows its name and key. Turn it
off with **Mouse hints** in the same places, or `mouse_hints=off`.

Info also lists Bless, Heroism, Holy Bonus, Power Shield and Wizard Eye while they
are active, beside the spells the original already lists there.

## Russian

MMModern can show the old-games.ru Russian fan translation (Clouds of Xeen
RUS and Darkside of Xeen RUS 1.2) over your English CD game. Put these five
files from the translation in one folder:

- `xeen.cc` from Clouds of Xeen RUS;
- `dark.cc`, `intro.cc`, `xeen.dat` and `xeen.exe` from Darkside of Xeen RUS
  1.2.

In the launcher or the Linux setup screen, open **Language**, choose Russian
and pick that folder. MMModern reads the files and never changes them. Other
versions of the translation are refused, and the game then plays in English.

Texts, pictures and the font come from the translation. Maps, rules, music
and the recorded speech come from the CD, so the speech stays English. The
keyboard follows the Russian program: letters type Cyrillic by their
position on a Russian keyboard, whatever your system layout, and Shift gives
capitals. The Russian program's own key oddities are kept, and
[controls](controls.md) lists them.

Both languages share the same slots. The English font can display symbols
in place of a Cyrillic save name. Note the slot number before switching
languages. You can still load that slot in English. If the translation
folder goes missing, MMModern falls back to English and includes the reason
in **Copy diagnostics**.

[A player confirmed the menu, difficulty selection and start of the game
in 0.17.0](https://github.com/carbiecarbie/MMModern/issues/2#issuecomment-6645187490).
Reports on later quests and endings are welcome.

## Display

The game window can be resized or maximized, and Alt+Enter switches between
the window and borderless fullscreen. The picture fills the largest 4:3 area
and leaves black borders around it, which is the shape of the original
display. MMModern remembers the window mode and size in `window.ini`.

Set `aspect=square` in that file to use square pixels instead, scaled in
whole multiples of 320x200. Set `aspect=4:3` to go back to the default.

### Picture filters

The default, **Off**, displays the sharp game picture. **VGA Monitor**
looks like a PC monitor of the time: slightly soft, with a light glow, a faint
screen texture and no dark gaps between lines. **Stylized CRT** is bolder, with
visible lines, more glow and texture, and slightly darker corners. Both need
OpenGL and work with either picture shape.

The Windows launcher calls this option **Picture filter**. In Linux setup, look
for **Filter** (**Picture filter** in 0.20.1 and earlier). During play, F11
cycles through Off, VGA Monitor and Stylized CRT. The name appears for about two
seconds and MMModern remembers your choice the next time you play. In
`window.ini` the corresponding values are `off`, `crt-vga` and `crt-phosphor`,
the names of the two older looks these replaced, so an earlier choice of either
one carries over. Any other name selects Off. If you see **CRT unavailable:
filter off**, you can keep playing with the unfiltered picture. Check
`logs/mmodern.log` for the reason. One possible cause is missing desktop
OpenGL support.

### Smooth turning

The original changes the view in one step when the party turns. With **Smooth
turning** on, the old and the new view rotate together like the corner of a
room. Only the picture changes: the game keeps its speed, and walking, monsters
and spells move as in the original. It works in both interfaces and with the
picture filters.

It is off by default. While playing, press **Alt+F11** or click **Turning** below
**Sound** in the control panel to switch between Smooth and Original. You can also
choose it in the Windows launcher or in the Linux setup screen, or set
`smooth_turning=on` in `window.ini`. The choice is kept for the next time.

## Sound

The original FM music, digital effects, shop and entrance voices and CD
speech all play. With Text off in the control panel, the NPC text that speech
replaces is hidden; where speech cannot play, the text comes back. Sound
follows the system's default output, including a change while you play. If
the output fails, the game shows one notice and goes on silently; if the
device is removed, MMModern reopens the default one.

Press **Ctrl+F11** or click **Sound** below **Interface** in the control
panel to change how the music and effects sound. The name appears briefly
over the picture. The current song continues, though a held note can sound
its attack again. Digital effects, voices and CD speech keep playing.

The order is stereo FM (Sound Blaster Pro), mono FM, MT-32, Sound Canvas
and PC Speaker. Mono uses the AdLib, Sound Blaster or Pro Audio Spectrum
you selected in setup, otherwise Sound Blaster. The switch skips devices
without ROMs. The Canvas can take a couple of seconds to start. The last
choice wins, even if you press again while it starts. **PC Speaker plays
effects only.** Switch back to hear the song at its current position.

MMModern remembers this choice in `window.ini`. Sound setup shows what is
in use and lets you edit the underlying card settings. Saving or resetting
them clears the quick choice. If a remembered device is unavailable at
startup, the card settings apply.

Use **Sound setup** in the launcher or the Linux setup screen to choose the
music and speech devices from the original installer's lists. The devices
MMModern can play come first, with Sound Blaster Pro music and Sound Blaster 16
speech recommended, as the CD installs them. The others are listed under "No
sound in MMModern yet": you can still choose one, but MMModern
shows a notice and that device plays nothing. Avoid **Covox Sound Master 2** for
speech: it also keeps the intros and endings from playing.

**Advanced** holds the original sound card settings (port, IRQ, DMA and volume).
Most players can leave them alone. The volume setting and some port choices can
affect the [balance of music and effects](rules/audio.md#card-mixer). Your
choice is saved in MMModern's own `XEEN.CFG`, and the installed `WORLD/XEEN.CFG`
is never changed. **Reset to installed** removes your choice and goes back to
the installed devices, which are Sound Blaster Pro music and Sound Blaster 16
speech in GOG's installation. Starting the game from a command prompt uses the
same choice.

Sound setup and cutscenes accept a 28-, 29- or 30-byte `XEEN.CFG`.
Version 0.20.1 and earlier expect 29 or 30 bytes. If your copy has a
28-byte file, leave it intact and use 0.21.0 or later.

For MT-32 music, put your MT-32 1.07 control ROM and MT-32 PCM ROM, under
any file names, in the `roms` folder of
[MMModern's user folder](#where-mmmodern-keeps-its-files). MMModern includes
no ROMs. For **Sound Canvas**, put the five uncompressed **SC-55 Mk I
v1.21** ROMs in that same folder. The two program chips are R15199778 and
R15209363. The three wave chips are R15209276, R15209277 and R15209281.
File names do not matter. Leave them directly in `roms/`, outside any ZIP
or subfolder. Setup reports missing ROMs. Choosing a Roland device in
setup without its ROMs leaves its music and effects silent.

## Saves

Press Tab or click the gem to open the control panel. **Save** writes
to the current slot. **Save As** lets you choose another of the ten slots
and makes it current. Use an empty slot to keep the old party intact.
You cannot save manually in combat, during a service or on some maps.

**Save As before entering a Tavern or triggering an ending.** Sign In
advances a day and saves before the Inn opens. Returning from Create
(even if you cancel), confirming Delete and leaving the Inn save again.
Each win saves automatically. The three [ending words at a mirror](rules/cutscenes.md#ending-mirror-results)
also save once, even though they grant no victory. Replaying an ending
from **Other Options** leaves your slots alone. Loading a party inside
the Inn returns to that menu, so leaving it can overwrite the loaded slot.

### Which saves work?

Version 1.5.0 uses the same format as every release since 0.16.0. Every later
1.x version will also open saves made by 0.16.0 or later, as long as the game
files are the same. A save made by a newer version may not open in an older one.

With the same game files, we loaded a save from each of the six Windows releases from 0.16.0
through 0.20.1 on both Windows and Linux, saved to a different slot and loaded
that one too. DOS and ScummVM saves cannot be loaded.

An older format appears as **Unavailable**. **Start a New Game** and **Save As** can
replace a recognized older format after confirmation. Avoid overwriting a
slot to troubleshoot it. Keep your backup and try the version that wrote it.

### If saving or loading fails

Check free space and write access to your [user folder](#where-mmmodern-keeps-its-files).
For a failed Load, check that you have the same CD data. If the game
still responds, dismiss the notice and close the panel to return to play.

- In **0.20.1 and earlier**, a long error message or loss of folder
  access during **Save As** can end the session. Keep a copy of the log
  before restarting.
- In **0.21.0 and later**, a failed **Load** from the panel leaves your
  current party in place. If the error is too long to display, a short
  notice points to `logs/mmodern.log`. If **Save As** loses access to
  the folder, restore access and try again without quitting.

[Report persistent problems](../README.md#found-a-problem). If the
launcher or Linux setup screen opens, use **Copy diagnostics**. With
Proton, look for the diagnostic lines near the start of the game's log.
A failure before the game starts can leave no new log. Include the
download name, system, launch method and exact error or last visible step.

## Where MMModern keeps its files

MMModern leaves the game files untouched. Back up the entire user folder
for your platform.

- **Windows** — `%LOCALAPPDATA%\MMModern`
- **Linux** — `~/.local/share/MMModern` by default. If `XDG_DATA_HOME` is
  an absolute path, use `$XDG_DATA_HOME/MMModern` instead.
- **Proton** — `AppData/Local/MMModern` inside the
  [Steam shortcut's prefix](#with-the-windows-package-through-proton).

| Inside it | Holds |
| --- | --- |
| `Saves/` | One subfolder for each different version of the game data, with its ten slots, `slot-0.mmsave` to `slot-9.mmsave`. Identical copies of the game share the same slots |
| `window.ini` | Quick sound choice (`music_device`), window mode and size, `aspect`, `controller`, `filter`, `smooth_turning`, and the interface: `interface`, `damage_numbers` and `mouse_hints` |
| `settings.ini` | The language choice, whether the Darkside intro was watched, and the wins |
| `XEEN.CFG` | Your **Sound setup** choice |
| `roms/` | Your MT-32 and SC-55 ROMs |
| `logs/` | `mmodern.log`, the log of the latest run, and `mmodern-previous.log`, the run before it |
| `game-folder.txt` | The game folder the launcher or setup screen remembered |

The Windows launcher and Linux setup screen offer **Open saves folder**
and **Open log folder**. A new game session normally moves the existing
log to `mmodern-previous.log`. Opening setup alone does not rotate it.

On Linux, MMModern refuses to save on a network drive (NFS, SMB, sshfs and
similar). If your home folder is on one, set `XDG_DATA_HOME` to a folder on
a local disk.

### Starting without the launcher

On Windows, open Command Prompt in the extracted program folder.
Replace `C:\Games\MM 4-5` with your game folder.

```text
mmodern.exe "C:\Games\MM 4-5"
```

On Linux, give the AppImage your game folder in the same way.

### If the AppImage doesn't open

AppImages normally use a Linux feature called FUSE, which some systems lack.
This command starts MMModern without it. Open a terminal in the download folder.

```bash
chmod +x MMModern-1.5.0-x86_64.AppImage
./MMModern-1.5.0-x86_64.AppImage --appimage-extract-and-run
```

The AppImage bundles its own FUSE library, so it does not need `libfuse2`
installed.
