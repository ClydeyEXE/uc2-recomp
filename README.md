# Unreal Championship 2: The Liandri Conflict on PC

The original Xbox game, rebuilt as a native Windows program. The game's own code runs, translated to C++, with no
emulator.

> [!IMPORTANT]
> This is an unofficial fan project, not affiliated with or endorsed by Epic Games, Midway or Microsoft. It contains no
> game data: **you need your own copy of the game**. Please don't ask for game files.

## Features
- **High frame rates**, with a limit you can set, and NVIDIA Reflex on cards that have it
- **Widescreen and ultrawide** up to 21:9, with an adjustable field of view
- **Mouse and keyboard** in play and in the menus, with keys you can change
- **Controllers** work as on the console, with vibration
- **A sharper picture**: higher resolutions, anti-aliasing and texture filtering
- **Settings in the game's own menus**, color blind modes included
- **The whole game**: story, matches against bots, and split screen. Xbox Live doesn't work.

## Play
**You need** Windows 10 or 11 (64-bit), a graphics card with Direct3D 11, and a disc image (`.iso`) of the USA/Europe
release.

1. Download the Windows zip from the
   [latest release](https://github.com/ClydeyEXE/uc2-recomp/releases/latest) and unzip it to a folder of its own.
2. Run **`ucc2_recomp.exe`** and choose your `.iso` when it asks.
3. Play. The first start takes up to a minute to prepare the graphics.

Or get it in [RecompLauncher](https://recomplauncher.com/game/uc2-recomp), which installs and updates it for you.

On an **N** or **KN** edition of Windows, also install Microsoft's **Media Feature Pack**, which the movies need.

## Controls
Plug in a controller, or use the mouse and keyboard. The main keys:

| Action | Key |
|---|---|
| Move, jump | W A S D, Space |
| Dodge | A move key twice |
| Fire, alt fire or shield | Left button, right button |
| Weapons | 1, 2, 3 or the wheel |
| Melee, lock on | Q, Shift |
| Power menu | F |

Change them, and everything else, in **Options > Recomp Settings**.
[All keys and settings](https://github.com/ClydeyEXE/uc2-recomp/blob/main/docs/PLAYING.md)

## Help
- [Playing guide](https://github.com/ClydeyEXE/uc2-recomp/blob/main/docs/PLAYING.md): controls, settings, saves,
  updating and common problems
- [Report a bug](https://github.com/ClydeyEXE/uc2-recomp/issues/new?template=bug_report.yml)
- [Build it from source](https://github.com/ClydeyEXE/uc2-recomp/blob/main/docs/BUILDING.md)
- [Contributing](https://github.com/ClydeyEXE/uc2-recomp/blob/main/CONTRIBUTING.md): bug reports and playtesting help;
  code contributions aren't taken

## Credits
Built on [XboxXBE-Recomp](https://github.com/TGP482/XboxXBE-Recomp) by TGP482, with parts adapted from their
BLACK-XBERecomp. Versions up to v0.5 used [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) by sp00nz. Unreal
Championship 2 was made by Epic Games and published by Midway.

MIT licensed, with a few exceptions: see
[credits and licenses](https://github.com/ClydeyEXE/uc2-recomp/blob/main/docs/CREDITS.md). Unreal Championship 2 and
Unreal are trademarks of Epic Games; Xbox is a trademark of Microsoft.
