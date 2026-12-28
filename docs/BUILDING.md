# Building

To only play the game, download a [release](https://github.com/ClydeyEXE/uc2-recomp/releases/latest) instead: nothing
needs building.

## With Setup.cmd
Download **Source code (zip)** from the [latest release](https://github.com/ClydeyEXE/uc2-recomp/releases/latest), unzip
it somewhere with about 6 GB free (plus about 9 GB if the build tools need installing), and double-click **`Setup.cmd`**,
then choose your `.iso` when it asks.

- If Git, LLVM or the Visual Studio Build Tools are missing, it asks once, then installs them.
- It then unpacks, checks, recompiles and builds the game.
- The first run takes **15-45 minutes**. Leave the window open until it says **Done**.
- If it stops with an error, fix what it says and run `Setup.cmd` again. It carries on where it stopped.

Then double-click **`Play.cmd`**, or use the desktop shortcut that setup offers to make.

The rest of this page is for working on the project, or for when a step needs doing differently. The port up to v0.5, in
`src/`, is on [its own page](OLD-PORT.md).

## By hand
`tools/setup.ps1` runs these steps. Its options: `-Iso <file or folder>`, `-Yes` (ask nothing), `-NoShortcut` and
`-AllowOtherDump`.

1. Install Git, Visual Studio 2022 or its Build Tools with the C++ workload and "C++ CMake tools for Windows", and LLVM
   23 or later (`winget install LLVM.LLVM`). `UC2_LLVM=<bin folder>` uses an LLVM that is somewhere else.
2. Turn on the hook that keeps game data and keys out of commits (it needs Python): `git config core.hooksPath .githooks`
3. Get the toolkit, XboxXBE-Recomp, at the commit `tools/setup.ps1` pins, with this project's changes:

       git -c core.autocrlf=false clone https://github.com/TGP482/XboxXBE-Recomp port/sdk
       git -C port/sdk checkout 5584a25
       git -C port/sdk apply ../../patches/xboxxbe-recomp-uc2.patch

4. Put the disc's files in `assets` (`tools/extract_xiso.ps1 -Iso <.iso> -Out assets`), and link `port/assets` to it:
   `New-Item -ItemType Junction -Path port/assets -Target (Resolve-Path assets)`. Delete that link before deleting the
   folder it is in: some tools delete through a link.
5. `tools/build.cmd`. The log is `build/build.log`; its last line is `BUILD_EXIT=<code>`.

The build translates `default.xbe` to C++ in `port/generated`, compiles that into `ucc2_recomp.dll`, and the host into
`ucc2_recomp.exe`, both in `port/out/build/release`. CMake downloads the toolkit's libraries, at the versions
`port/sdk/cmake/XbeRecomp.cmake` names. `assets/`, `port/generated/`, `port/out/` and `port/sdk/` are never committed.

`port/build.sh` is the same build from Bash with the toolchain and libraries in one folder (`port/env.sh`).
`port/commit.sh` commits changes to `port/sdk` in its own history and rewrites the patch from them.

## What the exe does at the start
- **Data folder** (`port/src/common/data_dir.cpp`), first match wins: `RECOMPLAUNCHER_DATA`; `data` beside the exe with
  `portable.txt` there; beside the exe for a source build (`sdk_dir.txt` is there); `%LOCALAPPDATA%\uc2-recomp`. It holds
  `settings.toml`, `shaders.cache`, `logs`, `CrashDumps`, `game_path.txt` and `hdd`, whose `E` has the saves.
- **Coming from an older version**: a start with no saves in `hdd` copies `UDATA` and `TDATA` from where older versions
  kept them. A start with no `settings.toml` takes the frame limit, vsync, texture filtering, FPS counter and skipped
  intros from their `ucc2_video.ini`. Neither changes the old files.
- **The game** (`port/src/common/find_game.cpp`): `--game <folder or .iso>` (kept for later starts), the kept path, an
  `assets` folder beside the exe or above it, then a file picker. Its `default.xbe` must match the one the exe was
  built from (`tools/xbe_digests.cmake`). `--check-game` only checks: exit code 0 if it is good, 2 with no game, 3 for
  the wrong one, with RecompLauncher's setup lines on stdout.
- **Shaders** (`port/sdk/runtime/app/prepare_shaders.cpp`): with `shaders.list` beside the exe and the Direct3D 11
  renderer, all the game's shaders are compiled into `shaders.cache` before the window opens. The list has the settings
  shaders are made from; the vertex programs come from the player's own files, found by hash. It is recorded from the
  running game, so it ships in the release zip only and git refuses it. A build without it compiles each shader at its
  first draw, which stutters until `shaders.cache` has filled.
- **Version**: `git describe` at build time, with `-modified` if tracked files had changes, or for a source zip,
  `tools/version.txt`, which git fills in as it makes the zip. It is near the top of the log.

`python port/tools/first_run.py <unzipped release> <.iso>` tests all of that on a release.

## Target facts (this dump)
- Title ID 4D570021, retail keys, XDK 1.0.5849 for all linked libraries
- `default.xbe` SHA-1 1f6e3417b6a912b5d3503593fd54d9b7a92c4bd0; all 18 section digests verify
- Image base 0x10000, size 0x4696A0, entry 0x0026867F, kernel thunk table 0x0039D460
- Game code: `.text`, VA 0x11000, 2.8 MB
- XDK code in its own sections: XMV, D3DX, DSOUND, XNET, XONLINE, WMADEC, XACTENG, XGRPH, D3D, XPP
- 156 kernel imports: 133 stdcall, 5 fastcall, 18 data exports
