<p align="center">
  <img src="https://raw.githubusercontent.com/ClydeyEXE/uc2-recomp/main/docs/icon.png" width="160" alt="UC2 Recomp">
</p>

<h1 align="center">Unreal Championship 2: The Liandri Conflict on PC</h1>

<p align="center">
  The original Xbox game, rebuilt to run natively on Windows without an emulator.
</p>

<p align="center">
  <a href="https://github.com/ClydeyEXE/uc2-recomp/releases/latest"><img src="https://img.shields.io/github/v/release/ClydeyEXE/uc2-recomp?label=latest%20release&color=2bb8b3" alt="Latest release"></a>
  <a href="https://github.com/ClydeyEXE/uc2-recomp#play"><img src="https://img.shields.io/badge/platform-Windows-2bb8b3" alt="Platform: Windows"></a>
  <a href="https://github.com/ClydeyEXE/uc2-recomp/releases"><img src="https://img.shields.io/github/downloads/ClydeyEXE/uc2-recomp/total?label=downloads&color=2bb8b3" alt="Downloads"></a>
</p>

<p align="center">
  <b><a href="https://github.com/ClydeyEXE/uc2-recomp/releases/latest">Download</a></b> ·
  <b><a href="https://github.com/ClydeyEXE/uc2-recomp/blob/main/docs/PLAYING.md">Playing guide</a></b> ·
  <b><a href="https://github.com/ClydeyEXE/uc2-recomp/issues/17">Roadmap</a></b> ·
  <b><a href="https://github.com/ClydeyEXE/uc2-recomp/issues/new?template=bug_report.yml">Report a bug</a></b>
</p>

<p align="center">
  <a href="https://recomplauncher.com/game/uc2-recomp"><img src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" alt="Get it on RecompLauncher" height="56"></a>
</p>

> [!IMPORTANT]
> This is an unofficial fan project, not affiliated with or endorsed by Epic Games, Midway or Microsoft. It contains no
> game data, so **you need your own copy of the game**. Please don't ask for game files.

## Features
- **High frame rates**, with an adjustable limit and NVIDIA Reflex on cards that have it
- **Widescreen and ultrawide** up to 21:9, with an adjustable field of view
- **Mouse and keyboard** support, menus included, with keys you can change
- **Controller** support with vibration
- **Higher resolutions**, anti-aliasing and texture filtering
- **Color blind modes** and other settings in the game's own menus
- **Story, bot matches and split screen** (Xbox Live doesn't work)

## Play
You need Windows 10 or 11 (64-bit), a Direct3D 11 graphics card, and a disc image (`.iso`) of the USA/Europe release.

### RecompLauncher (recommended)
Install it from [its RecompLauncher page](https://recomplauncher.com/game/uc2-recomp), choose your `.iso` when asked,
and press **Play**. The launcher also keeps the game up to date.

### Manual
1. Download the Windows zip from the
   [latest release](https://github.com/ClydeyEXE/uc2-recomp/releases/latest) and unzip it to a folder of its own.
2. Run **`ucc2_recomp.exe`** and choose your `.iso` when asked.

Either way, the first start can take up to a minute while the game prepares its graphics. On an **N** or **KN**
edition of Windows, install Microsoft's **Media Feature Pack** or the movies won't play.

## Help and contributing
The [playing guide](https://github.com/ClydeyEXE/uc2-recomp/blob/main/docs/PLAYING.md) covers controls, settings, saves
and common problems. Bug reports and playtesting are welcome, but code contributions
[aren't taken](https://github.com/ClydeyEXE/uc2-recomp/blob/main/CONTRIBUTING.md). You can also
[build it from source](https://github.com/ClydeyEXE/uc2-recomp/blob/main/docs/BUILDING.md).

## Credits
The port runs the game's own code, translated to C++. It is built on
[XboxXBE-Recomp](https://github.com/TGP482/XboxXBE-Recomp) by TGP482, with parts adapted from their BLACK-XBERecomp.
Versions up to v0.5 used [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) by sp00nz. Unreal Championship 2 was made
by Epic Games and published by Midway.

The code is MIT licensed, with a few exceptions listed in
[credits and licenses](https://github.com/ClydeyEXE/uc2-recomp/blob/main/docs/CREDITS.md). Unreal Championship 2 and
Unreal are trademarks of Epic Games; Xbox is a trademark of Microsoft.
