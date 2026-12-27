# Unreal Championship 2: The Liandri Conflict, natively on PC

A static recompilation of the original Xbox game into a native Windows program, built with the
[XboxXBE-Recomp](https://github.com/TGP482/XboxXBE-Recomp) toolkit. The game's own code runs, translated to C++, with
no emulator.

> [!IMPORTANT]
> This is an unofficial fan project, not affiliated with or endorsed by Epic Games, Midway or Microsoft. It contains
> no game data: you need your own copy of the game, and the program reads everything it needs from your disc image as
> it runs. Please don't ask for game files in Issues.

## Getting started

**You need**
- Windows 10 or 11, 64-bit. On an **N** or **KN** edition, also install Microsoft's **Media Feature Pack**, which the
  game's movies need.
- A disc image (`.iso`) of your own copy of the game: the USA/Europe release, which is one disc for both regions. A
  full dump and a trimmed `.xiso.iso` both work, and so does a folder of the disc's files.

### 1. Download
Open the [latest release](https://github.com/ClydeyEXE/uc2-recomp/releases/latest) and download
**`UC2Recomp-<version>-Windows-x64.zip`** under Assets. Unzip it to a folder of its own, such as `C:\Games\uc2`.
Nothing needs installing.

### 2. Play
Double-click **`ucc2_recomp.exe`**. The first time, it asks for your game: choose the `.iso`, or the `default.xbe` in a
folder of the disc's files. It checks that this is the release it was built for, then remembers it, so later starts go
straight to the game. If the disc is another game, another release or a modified copy, it says so and asks again.

To use another copy later, start it once with the new one:
`ucc2_recomp.exe --game "D:\Games\Unreal Championship 2.iso"` (a folder works too). `--check-game` only checks the
game and exits: code 0 if it is good, 2 if no game was found, 3 if it is the wrong one.

### Build from source
To build the program yourself instead (or to change it), download **Source code (zip)** from the same release, unzip it
somewhere with about 6 GB free (plus about 9 GB if the build tools need installing), and double-click
**`Setup.cmd`**, then choose your `.iso` when it asks.

- If Git, LLVM or the Visual Studio Build Tools are missing, it asks once, then installs them.
- It then unpacks, checks, recompiles and builds the game.
- The first run takes **15-45 minutes**. Leave the window open until it says **Done**.
- If it stops with an error, fix what it says and run `Setup.cmd` again. It carries on where it stopped.

Then double-click **`Play.cmd`**, or use the desktop shortcut that setup offers to make.

## Playing

> [!TIP]
> The PC settings are in the game's own menu: **Options**, then **Recomp Settings**.

### Controls
An Xbox controller, or any controller Windows or SDL knows, works as on the console. With mouse and keyboard, the menus
take the mouse, and the button symbols in the game change to your keys:

| Action | Key |
|---|---|
| Move | W A S D |
| Look, fire, alt fire or shield | Mouse, left button, right button |
| Jump | Space |
| Dodge | A move key twice, or Space while moving |
| Pistols, energy, explosive weapon | 1, 2, 3, or the wheel |
| Change weapon, pick up a weapon | E |
| Melee | Q or mouse button 4 |
| Power menu | F or mouse button 5, twice for the lower row; then left button, Space or right button (hold it to keep the menu open) |
| Finish a stunned enemy | F, E, then the keys shown: W A S D, Space and the mouse buttons |
| Lock on | Middle button or Shift |
| First or third person | V |
| Taunt menu | T, then the wheel and T |
| Scoreboard | Hold Tab |
| Pause | Esc |

All of them can be changed in **Recomp Settings > Controls**. **F11** or **Alt+Enter** switches between a window and the
whole screen.

To set a match up with the mouse, click what you want in any order, then **Next** or **Start Match** at the bottom right. A
double click chooses and goes on.

### Recomp Settings
| Page | Settings |
|---|---|
| Display | Monitor, display mode, resolution, aspect ratio (up to 21:9), vertical sync, NVIDIA Reflex (on cards that have it), frame limit, FPS counter |
| Graphics | Presets, render resolution, brightness with a picture to set it by, field of view, anti-aliasing, texture filtering, color blind modes |
| Controls | Mouse sensitivity, invert mouse, double tap to dodge, vibration, key bindings |
| Game | Skip intros, menu animations (normal, fast or off), language |

The game comes in English, German, French, Italian and Spanish, text and speech. On Auto it follows Windows, or is in English if the disc
lacks your language. A change of language shows the next time you start the game.

With a G-Sync or FreeSync display, leave vertical sync off and set the frame limit to Match Monitor.

### The first start
The first start, and the first after some updates, prepares the graphics from your copy of the game, so the picture does
not stutter in play. It takes a few seconds, or up to a minute on a slow PC. You can close it: the next start goes on.

### Updating
Unzip the new release over the old one, or to a new folder. RecompLauncher updates the game from its own page. Your
saves are kept, and so is your choice of game.

Coming from v0.5 or older, the first start copies your saves to where this version keeps them, and takes over your
frame limit, vsync, texture filtering, FPS counter and skipped intros. The old files stay as they were, so the older
version still works. The **F1** menu is now **Options > Recomp Settings**, and the keyboard controls are new (above).

### Saves
Saves, settings and logs are kept in `%LOCALAPPDATA%\uc2-recomp`. See [Updating](#updating) if you are
coming from an older version.

To keep everything with the game instead, for a USB stick or a synced folder, put an empty file named `portable.txt`
beside `ucc2_recomp.exe`. It then goes in a `data` folder beside the exe. The first portable start copies your saves and
settings there. Delete `portable.txt` to go back; the `data` folder is not copied back. Under RecompLauncher, the
launcher's own data folder is used instead: bring saves from another install across with its Saves tab.

If the game hitches for about a quarter of a second every 9 seconds or so, check for RivaTuner Statistics Server: its
overlay hook stalls the game even with its frame limit off. Set the game's detection level to None in RivaTuner, or
close it, and use the frame limit above instead.

## Contributing
Bug reports are welcome: the [bug report form](https://github.com/ClydeyEXE/uc2-recomp/issues/new?template=bug_report.yml)
asks for your version, your GPU and the end of `game.log` in `%LOCALAPPDATA%\uc2-recomp\logs` (under
RecompLauncher, `recompdata\logs` in the game's folder). If you have started the game again since, use
`game.log.01.txt`: the 19 starts before the last are kept, `01` the newest. Please attach no game files.
Code contributions aren't taken; see [CONTRIBUTING.md](CONTRIBUTING.md). For working on the code yourself,
see [docs/BUILDING.md](docs/BUILDING.md) (the build by hand, run-time settings), [docs/DEVELOPING.md](docs/DEVELOPING.md)
(debugging tools) and [docs/HISTORY.md](docs/HISTORY.md) (past bugs and their fixes).

## Credits and license
- **[XboxXBE-Recomp](https://github.com/TGP482/XboxXBE-Recomp)** by TGP482: the toolkit this port is built on. It
  translates the game's code and supplies the runtime. Our changes to it are in `patches/xboxxbe-recomp-uc2.patch`.
- **BLACK-XBERecomp**, also by TGP482: the mouse and keyboard input, monitor and color blind code is adapted from it.
- **[SDL](https://github.com/libsdl-org/SDL)** (controllers), **[Dear ImGui](https://github.com/ocornut/imgui)** and
  **[toml++](https://github.com/marzer/tomlplusplus)**: the libraries built into the program.
  [Zydis](https://github.com/zyantific/zydis) reads the game's code when it is translated.
- **[xboxrecomp](https://github.com/sp00nznet/xboxrecomp)** by sp00nz: the toolkit behind every version up to v0.5.
  That port is still in the repository for reference (see [docs/OLD-PORT.md](docs/OLD-PORT.md)), but none of it is in
  the program you download.
- **Epic Games**, who made Unreal Championship 2, and **Midway**, who published it.

The code in this repository is MIT licensed (see [LICENSE](LICENSE)), with these exceptions:
- XboxXBE-Recomp and BLACK-XBERecomp are MIT licensed, copyright TGP482 (see
  [port/THIRD_PARTY.txt](port/THIRD_PARTY.txt)), and so are our changes to them.
- The `patches/xboxrecomp-*.patch` files, for the old port, fall under xboxrecomp's licenses: the hunks for its
  `src/apu/` files change xemu code and are LGPL-2.1-or-later, the rest MIT.
- `tools/xboxkrnl.exe.def` is CC0-1.0, © 2017 Stefan Schmidt.

The licenses of the libraries are in the download's `licenses` folder. Unreal Championship 2 and Unreal are trademarks
of Epic Games; Xbox is a trademark of Microsoft.
