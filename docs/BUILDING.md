# Building by hand

`Setup.cmd` does all of this for you. This page is for working on the project, or for when a step of
the setup needs doing differently. Debugging tools are in `docs/DEVELOPING.md`.

## Setup
These are the steps `tools/setup.ps1` runs, by hand. Its options: `-Iso <file or folder>`, `-Yes` (ask nothing),
`-NoShortcut`, `-Regenerate` (rerun the recompiler) and `-AllowOtherDump`.

Requires Git, Python 3.12, and Visual Studio 2022 or its Build Tools with the C++ workload and "C++ CMake tools for
Windows". `assets/`, `build/` and `src/recomp/gen/` are gitignored. The XBE parser below prints the certificate's
keys, so keep its output to yourself. Turn on the pre-commit hook that keeps game data and keys out of commits:

    git submodule update --init
    git config core.hooksPath .githooks
    python -m venv build\venv
    build\venv\Scripts\python -m pip install -r requirements.txt
    tools/extract_xiso.ps1 -Iso <path to iso> -Out assets
    build\venv\Scripts\python -I tools/verify_setup.py assets

The commands below say `python`: use `build\venv\Scripts\python`, or activate the venv first.

## Recompile
Apply the local toolkit patches once, from `third_party/xboxrecomp`. The first makes the disassembler about 6x faster
and its output was byte-identical on `--text-only`. The second lets kernel calls use buffers in `RECOMP_EXT_VMA` memory.
The third holds later toolkit work, and `tools/update_patches.ps1` regenerates it:

    git apply ../../patches/xboxrecomp-decode-stream.patch
    git apply ../../patches/xboxrecomp-extvma-buffers.patch
    git apply ../../patches/xboxrecomp-gpu-backend.patch

Then run these from the same folder, with $XBE the absolute path to `assets/default.xbe`. Without
`--extra-sections`, 446 XDK call targets become stubs and boot crashes. The disassembler takes about 5 minutes.
`--exclude-manual` makes the lifter use the hooks, wrappers and hand-written functions in `src/recomp_manual.c`, and
`tools/add_eh_entries.py` adds the entry points its exception handling needs. Without them the game does not get far.
Create `<repo>/build` and `<repo>/src/recomp/gen` first if they do not exist.

    python -m tools.xbe_parser $XBE --json <repo>/assets/default_analysis.json
    python -m tools.disasm $XBE --text-only --force -v --extra-sections "XMV,D3DX,DSOUND,XNET,XONLINE,WMADEC,XACTENG,XGRPH,D3D,XPP"
    python -m tools.func_id $XBE -v
    python -m tools.abi_analysis $XBE -v
    python -I <repo>/tools/add_eh_entries.py tools/disasm/output/functions.json <repo>/build/functions_eh.json
    python -m tools.recomp $XBE --all --split 250 --game-name "Unreal Championship 2" --gen-dir <repo>/src/recomp/gen --functions <repo>/build/functions_eh.json --exclude-manual <repo>/src/recomp_manual.c

## Build and run
From a Developer prompt (vcvars64), at the repo root:

    cmake -S . -B build/game -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build/game

`tools/build.cmd` does the same from any shell. Rerun `tools.recomp` first (or `setup.ps1 -Regenerate`) after adding
or removing a hand-written function in `src/recomp_manual.c`.

`Play.cmd` (`tools/play.ps1`) sets everything, and logs to `play_log.txt`. Its options: `-Software` for the old CPU
rasteriser, `-Limit60` for flip pacing, `-Scale N` and `-Fps N` for this run only, and `-DrawLog` (see
`docs/DEVELOPING.md`). For one run, `RECOMP_RES_SCALE`, `RECOMP_RES_HEIGHT=<lines>`, `RECOMP_WIDESCREEN=1`,
`RECOMP_WIDE_VIEW=1` (with it, 16:9 widescreen), `RECOMP_FPS_LIMIT`, `RECOMP_FPS_CEILING`, `RECOMP_PRESENT_VSYNC`,
`RECOMP_PRESENT_FILTER=point`, `RECOMP_ANISOTROPY=<1-16>` and `RECOMP_SKIP_BOOT_WAITS=1` override the settings panel's file, `ucc2_video.ini` in the data folder (below).

Everything the game keeps is in its data folder (`src/data_dir.c`): saves (`UDATA`, `TDATA`), the partition images
and caches the runtime makes, the settings file, and the shader caches (`vsh`, `psh`). The folder is, first match
wins: `RECOMPLAUNCHER_DATA` when RecompLauncher sets it; `data` beside the exe when a file named `portable.txt` is
there (portable mode; if that folder can't be made, the normal one is used); else `%LOCALAPPDATA%\uc2-recomp`. The
log's `[DATA] data folder:` line names it and why. The first start with the portable folder missing or empty copies
this title's saves, settings and shader caches from `%LOCALAPPDATA%\uc2-recomp` (or `\xboxrecomp`). The launcher's
folder starts empty, as RecompLauncher's rules ask (#45). Neither writes anything under `LOCALAPPDATA`. `%LOCALAPPDATA%\uc2-recomp` follows `LOCALAPPDATA`, so a run
with it set elsewhere starts from a clean profile. Builds before 0.5 used the shared
`%LOCALAPPDATA%\xboxrecomp`; when the new folder is missing, the first start copies this title's `UDATA\4d570021`,
`TDATA\4d570021`, `ucc2_video.ini`, `vsh` and `psh` from there (the log's `[DATA]` lines list them) and changes
nothing in it. `RECOMP_SAVE_DIR=<dir>` still moves just `UDATA`, `TDATA` and `TitleCache` for one run.

With vsync off the swap chain may tear (`DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING`, where Windows supports it), so a window
is not held to the display's refresh rate and a VRR display follows the game. The log's `presenting to the window` line
says whether it is on, and gives the display's refresh rate, from which the panel offers a frame limit just under it
(about 3% under: 160 at 165 Hz, 140 at 144 Hz). `RECOMP_PRESENT_TEARING=0` turns tearing off, which holds a
window to the refresh rate as before.

With vsync off, frames are held to at most 800 a second even with the frame limit off, or set higher: the game
passes the engine the real frame delta but never less than 0.0005 s (`docs/HISTORY.md`, item 21), so past 2,000 fps
game time would run faster than real time, and menus and cutscenes otherwise reach 1,000 fps and more.
`RECOMP_FPS_CEILING=<fps>` changes the ceiling for one run, and 0 removes it.

The game comes from `--game <folder or .iso>` (kept in `game_path.txt` in the data folder for later starts),
`RECOMP_GAME_ISO=<.iso or folder>` (for one run, not kept), the kept path, `assets` in the current folder, beside the exe
or two folders up from it, and last a file picker (`src/game_disc.c`). Whichever it is, its `default.xbe` must match
the one the exe was built from: the build writes that XBE's title ID and section digests into the exe
(`tools/xbe_digests.cmake`, from `assets/default.xbe`), and the game refuses another game, another release or a
modified copy with a dialog and exit code 3 (2 when there is no game). `--check-game` only checks, with no dialog,
and exits 0 when it passes. It also prints RecompLauncher's setup-step lines on stdout (`progress 0 ...`, then
`progress 1 ...` or `wrong-input game <reason>`): `recomplauncher.json` runs it as its `prepare` step, so a wrong copy
is refused with that reason on the setup screen. The log's `[GAME]` line says which copy was used and where it came from. A build with no
`assets/default.xbe` skips the check.

The first line of the log is the version: `git describe` at build time, with `-modified` if tracked files had changes,
or for a source zip, `tools/version.txt`, which git fills in as it makes the zip.

Started with no `RECOMP_` variable set at all (double-clicked, or from a launcher), the exe uses `play.ps1`'s settings
and logs to `play_log.txt` beside itself (`player_defaults` in `src/main.c`); under RecompLauncher
(`RECOMPLAUNCHER_DATA` set) the log is `logs\play_log.log` in the data folder, the folder the launcher sends with a
crash report, and the toolkit's `xbox_kernel.log` goes there too (`XBOX_KERNEL_LOG=<file>` moves it in any start;
otherwise it is written in the current folder). Both stay where a start's own `RECOMP_LOG` or `XBOX_KERNEL_LOG` puts
them, and the launcher's places apply whether or not other `RECOMP_` variables are set. Any `RECOMP_` variable other than
`RECOMP_GAME_ISO` turns that off, so the scripts and a run by hand get exactly what they set, and then these settings
are required:

- `RECOMP_EXT_VMA=1`: without it the game loops forever walking memory.
- `RECOMP_AC97_READY=1`: without it `DirectSoundCreate` fails and the game skips D3D device creation.
- `RECOMP_PB_EXEC=1`: executes the GPU pushbuffer, so frames are actually drawn.
- `RECOMP_VBLANK=paced`: delivers 60 Hz vblanks to D3D. Without it, movies never advance past their first frame.
- `RECOMP_PB_WALK=dma`: reads the pushbuffer as the GPU does. D3D patches commands based on the read position it reports.
- `RECOMP_GUEST_CPUS=2`: the game's threads share one core, as on the single-CPU console.
- `RECOMP_HEAP_RECLAIM=1`: reuses freed contiguous memory. Without it the arena runs out about two minutes into a match.
- `RECOMP_DISPATCH_GATE=1`: keeps DPCs and raised-IRQL code apart, as on the single CPU. Without it USB races and crashes.

`RECOMP_FLIP_PACING=1` holds each flip to the next vblank, capping the rate near 60 fps. `run_match.ps1` sets it, and
`play.ps1 -Limit60` does. It leaks: one GPU walk can carry several frames, and matches still reached 64-79 fps.
`edge` also makes a late frame wait for the vblank after, as D3D does, which turns a 50 fps stretch into 30.

`RECOMP_FB_DUMP=<prefix>` writes frames to BMP files for checking. `RECOMP_USB=1` attaches an emulated pad, and
`RECOMP_PAD_SCRIPT` drives it, for example `70000:start:500,100000:a:500` (time in ms, button, hold in ms).

    $env:RECOMP_EXT_VMA="1"; $env:RECOMP_AC97_READY="1"; $env:RECOMP_PB_EXEC="1"; $env:RECOMP_VBLANK="paced"; $env:RECOMP_PB_WALK="dma"; $env:RECOMP_GUEST_CPUS="2"; $env:RECOMP_HEAP_RECLAIM="1"; $env:RECOMP_DISPATCH_GATE="1"; $env:RECOMP_LOG="stderr.txt"; Start-Process build\game\ucc2_recomp.exe

## Target facts (this dump)
- Title ID 4D570021, retail keys, XDK 1.0.5849 for all linked libraries
- `default.xbe` SHA-1 1f6e3417b6a912b5d3503593fd54d9b7a92c4bd0; all 18 section digests verify
- Image base 0x10000, size 0x4696A0, entry 0x0026867F, kernel thunk table 0x0039D460
- Game code: `.text`, VA 0x11000, 2.8 MB
- XDK code in its own sections: XMV, D3DX, DSOUND, XNET, XONLINE, WMADEC, XACTENG, XGRPH, D3D, XPP
- 156 kernel imports: 133 stdcall, 5 fastcall, 18 data exports

## The new port (`port/`)
`port/` builds the game on XboxXBE-Recomp. It is what `tools/release.ps1` packs; the rest of this page is about the port in `src/`.

- `bash port/build.sh` builds `port/out/build/release/ucc2_recomp.exe` and `ucc2_recomp.dll`, the translated code. It
  needs `port/assets` (the disc's files), `port/sdk` (XboxXBE-Recomp at 5584a25 with
  `patches/xboxxbe-recomp-uc2.patch` applied) and a toolchain folder with LLVM and the SDK's libraries (`port/env.sh`).
  `Setup.cmd` does not fetch these yet.
- **Data folder** (`port/src/common/data_dir.cpp`), first match wins: `RECOMPLAUNCHER_DATA`; `data` beside the exe with
  `portable.txt` there; beside the exe for a source build (`sdk_dir.txt` is there); `%LOCALAPPDATA%\uc2-recomp`. It holds
  `settings.toml`, `shaders.cache`, `logs`, `CrashDumps`, `game_path.txt` and `hdd`, whose `E` has the saves. A start
  with no saves in `hdd` copies `UDATA` and `TDATA` from where older versions kept them.
- **The game** (`port/src/common/find_game.cpp`): `--game <folder or .iso>` (kept for later starts), the kept path, an
  `assets` folder beside the exe or above it, then a file picker. `--check-game` checks only; exit codes and output are
  as for the port in `src/`.
- `python port/tools/first_run.py <unzipped release> <.iso>` tests all of that on a release.
