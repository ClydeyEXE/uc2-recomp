# Developing

Open work is tracked in GitHub Issues, in the order of the pinned Roadmap issue. Past bugs and their fixes are in
`docs/HISTORY.md`: read it when a symptom looks familiar, or before changing code a fix touched.

The game is built from `port/`; its test scripts are in `port/tools`, and each says what it does at the top: `live.py`
drives a running game step by step, `match.sh` starts a match for it, `tour.py` opens every map, `bench.py` and `lat.py`
measure, `soundab.py` and `clicks.py` compare two builds' sound, `sounds.py` names every sound a run started (`UC_SOUNDS`), `mouse_menu.py` clicks through the menus and photographs each step, `languages.py` photographs the port's pages and match setup in several languages (`UC_LANGID=407` stands in for a German Windows; the port's own text is in `port/src/common/language.cpp`), `scenes.py` and `cutscene.py` play story scenes with the mouse
moving, `changes.py` changes maps quickly to find freezes, and `drawdiff.py` compares the draws of neighbouring frames (`UC_BURST`). **The rest of this page, up to "Making
a release", is about the port up to v0.5** (`docs/OLD-PORT.md`) and the scripts in `tools/` that drive it.

## Measuring
- Every 10 s the log has a `[FRAMES]` line: p50/p90/p99 frame times and where the walker's time went. Presenting to
  the window, a frame's time runs from one `Present` call to the next (after the frame limit's wait), what the frame
  limit paces; with vsync on, `Present` itself then waits for the vblank, so the times there are hand-overs, not what
  the display shows. "Walker CPU"
  overstates work, as the ack loop polls with short sleeps and clock reads: "other walker cpu" counts that polling
  too, so in a busy match it is mostly the walker waiting for the next kick, not work. With the loop waiting
  instead (tried 2026-11-12, not kept: it cost 7% fps), it was 2.5 ms a frame with 7 bots, against 6.4 polling.
  "d3d11" and "present" are wall times, waits included, so "other walker cpu" (the thread's CPU time less those) can
  read negative; their sum is the walker's whole CPU time a frame, which `ab.py` reports as "walker ms". The line ends
  with the lows: `1% X ms, 0.1% Y ms` is the mean frame time of the slowest 1% and 0.1% of the window's frames (at
  least one frame each), so 1000 / X is the "1% low" in fps. `ab.py` reports the median of the windows' lows, and
  `check_run.py` the worst window's.
- Every 10 s the log also has a `[FENCE]` line: how long the title's main thread waited for the walker in D3D's
  fence wait (`sub_00386B30`), by return address. `0x003809BE` is present waiting for the frame before last, and
  `0x003870B7` a Lock waiting for the GPU to finish with a resource. The wait spins, so the main thread shows as
  busy in a profile while it waits: its work a frame is the frame time less this.
- A frame over 100 ms gets a `[HITCH]` line naming where the walker and the title's main thread were. The sampler
  unwinds 10 frames, so a "game thread, inclusive" line counts every function on its sampled stacks. Builds before
  the game had `/Zi` named unnamed addresses after the nearest public, so `printf` there was `recomp_fp_round24`.
- `python -I tools/prof.py --secs 20` profiles every thread of a live run (`--lines N` lists more functions per
  thread). The game builds with `/Zi`, so its PDB names the generated code's static helpers too: each generated file
  has its own copy of `recomp_fp_round24` and the others, and they used to show as whatever public came before them
  (`sscanf`, `printf`). An address whose function has no name of its own is shown as `symbol+0xOFF?`; `dumpbin
  /disasm /range` on it says what it is. `--callers NAME` adds, for samples in a function whose name contains NAME,
  the code addresses found in the first 4 KB of the stack, by share of those samples: a scan, not an unwind, so stale
  return addresses show too, and sampling runs slower (about 40 sweeps a second).
- Generated functions keep the guest's integer registers (eax..edi, esp) in C locals, written back to the per-thread
  copies (`g_eax` and the others) only before calls and at returns (#32). Functions that use x87 do the same with
  its stack (`_l_fp`, top `_l_fptop`). Hand-written code and the runtime see the
  per-thread copies, which is all they ever need; a debugger stopped inside a generated function sees stale ones
  there, so look at the `_l_eax` locals instead. `RECOMP_REGISTER_LOCALS=0` in the environment of a regenerate turns
  it off. The lifter decides which registers each function can change; compiling the generated files with
  `/DRECOMP_VERIFY_REG_WRITES` (a syntax check, `/Zs`, is enough) makes the others read-only, so a missed write
  fails to compile.
- An x87 result that the next instruction stores as a float and pops (`fmul; fstp dword`) is rounded once, by the
  store (`RECOMP_FP_STORE_F`), not first to 24 bits as well; only a subnormal float result takes the long way, so the
  stored bits match the x87's. `RECOMP_FUSE_FLOAT_STORES=0` in the environment of a regenerate turns it off.
- Overlays inject into the game. With RivaTuner Statistics Server running (OSD on, no frame limit, 2026-11-12),
  `RTSSHooks64.dll` is loaded and calls NvAPI, which calls `EnumDisplayDevicesW`: every 9 s or so a frame took about
  235 ms, the walker inside `Present` (in `NtUserEnumDisplayDevices` or `NtGdiDdDDISetQueuedLimit`), which put up to
  13% of the walker's samples there and the 0.1% low at 140-240 ms. None of it is the game's own: with RTSS closed
  there were no such frames, and the corridor's 0.1% low was 9-13 ms. Close overlays before measuring.
- `RECOMP_EXC_STATS=1` counts every exception the process takes (from 15 s after start), with an `[EXC]` line every
  10 s: the total, then the commonest by code, thread, host address (`exe+0x...`) and guest address. The APU's and the
  USB controllers' registers are trapped, so each access to them is an exception, about 1 µs each before any
  handler runs: with 7 bots, 12,000-19,000 a second, most of them DirectSound's voice-processor writes on the game
  thread.
- Scripted matches are much lighter than played ones. Use a real, busy match for performance work.
- `python -I tools/drive_match.py --secs 120 --timeout 400` drives the game into a CTF-Aqueduct match by watching it:
  each press waits for the screen it expects (file opens in the log, or the game window matched against reference
  frames), and it backs out of a wrong menu and retries. It ends with `ROUTE reached match at <t> s` or
  `ROUTE failed: <state>`, then runs `check_run.py`, and exits 0 only if both pass. A run's log, route and match
  frames go in `build/runs/<name>/`. Boot waits are skipped unless `--boot-waits`; `--map` picks another CTF arena.
  - `--direct` skips the menus: `RECOMP_CMDLINE` hands the game a start URL (`CTF-Aqueduct?Game=UCGameplay.CTFGame?
    NumBots=0?GamepadID=0?...`), it presses A through the boot logos (any pad button ends them) and once on the
    "press fire" scoreboard, and the match is up about 9 s after launch. `GamepadID=0` is needed: without the title's
    Start no pad is bound to the player, who then cannot press fire, and `PlayersMustBeReady=false` does not skip that
    screen in a standalone game. It runs 4:3 with no bots unless `--bots N`, and with `RECOMP_BENCH_SPAWN=<--seed>`.
- `RECOMP_BENCH_SPAWN=<seed>` fixes where the player spawns. The script picks a start with `RatePlayerStart`, which
  adds a random term through `RandRange`, so the wrapped `FRand` and `Rand` natives (`sub_0003E890`, `sub_0003D930` in
  `src/recomp_manual.c`) return values from a private sequence for those draws. Each call reads the UFunction of the
  script function that made it from its `FFrame` and looks it up in a small cache, so it costs little; only a call
  from `RandRange` walks one frame up to see whether `RatePlayerStart` called it. That walk takes about 0.3-2 ms (its
  `VirtualQuery` checks), and stops once the spawn is rated (`[BENCH] spawn chosen, rating walk off`, seen when
  `RandRange` is next used for something else); bots' first spawns are rated in the same burst, and respawns are
  random. The functions that draw are logged once each (`[BENCH] script FRand/Rand caller`), and the rating draws
  as `[BENCH] RatePlayerStart FRand -> x`, which `drive_match.py` takes as the spawn. Seed 1 is CTF-Aqueduct's
  corridor view; 2 spawns elsewhere.
  A fixed `srand` would not do: every frame's emitters draw from the same `rand()` before the spawn.
  - A on the "press fire" scoreboard starts a 3-4 s countdown, and A is also jump. A press that lands once the
    player is in makes them jump, and they land in another pose with the camera set differently: same start, but
    scene 5.3 against `corridor.png` for the rest of the run. The driver used to press every 2.5 s, which put the
    second press right on the spawn, and a quarter to a half of runs looked like "one start further along the
    corridor". It now presses again only after 6 s, and not at all once the spawn is logged.
  - It needs reference frames in `build/route/` (`main_menu.png`, `match.png` and others), captured on this machine
    at 2x window scale. They come from the game, so they stay local; a new machine has to capture its own.
  - It reads frames from the window with PrintWindow, so the window may be covered but not minimised. That costs the
    game nothing measurable: in one match, 30 s blocks with no grabs, a grab every 5 s and a grab every 0.5 s ran
    85.0, 82.0 and 85.9 fps (each grab takes the driver about 21 ms). Do not use
    `RECOMP_FB_DUMP` (or `--dumps`/`--no-window`) on runs whose fps matters: reading every frame back costs 10-13 ms a
    frame, and a match drops from about 105 to 37 fps.
- `python -I tools/ab.py --direct --runs 3 --secs 60 --a "" --b "RECOMP_X=1"` compares two settings (or two builds,
  with `--a-exe`/`--b-exe`) over interleaved runs. An idle match's fps depends on where the player spawns (65 to 158
  fps on CTF-Aqueduct), so `--direct` boots each run straight into the match at the spawn looking down the long
  corridor (#1's heavy view, checked against `build/route/corridor.png`), with no bots. It measures only windows with
  nothing moving in view and reports medians, spread and a 95% interval. A run takes about 85 s, and runs vary
  about 1% (A/A, 85-87.5 fps), so 3 a side detects about 3%. `--bots N` adds bots for real load. Every run is 4:3
  whatever the settings panel says, as the reference frames are. Without `--direct` it goes through the menus and
  forfeits until the spawn is the corridor (about one spawn in ten since toolkit v0.17.0), several minutes a run.
- `python -I tools/tick_rates.py --rates 60,144,240,0 --runs 2` checks that the game's logic runs the same at any
  frame rate (#20). Each run boots like `ab.py --direct` with `RECOMP_FPS_LIMIT=<rate>`, plays a fixed pad sequence
  (standing jumps, a turn, running, dodges, fire) and prints a table by rate: ticks a second and the frame delta, the
  level clock against the host's, jump apex and air time, run speed, dodge speed and distance, yaw rate, shots a
  second and projectile speed. About 50 s a run. `--menu` instead holds down in Instant Action's game type list and
  counts the steps (menu key repeat). `--analyse build/runs/<name>` redoes the table.
  - It reads `RECOMP_TICK_PROBE=<file>`: a wrapper on `UGameEngine::Tick` (`sub_000C91B0`) writes a CSV line every
    tick with the delta the main loop passed, the level's `TimeSeconds`, and the local player's pawn (Location,
    Velocity, Physics), plus any `RECOMP_TICK_PROBE_FIELDS` such as `C.Rotation,W.LastFireTime,X.Location`
    (L LevelInfo, C PlayerController, P pawn, W weapon, G game, R GameReplicationInfo, X the newest projectile).
    Properties are found by name in the classes' reflection data; the layout used and each class's property list go
    to `<file>.props`. Off, the wrapper only checks a flag.
  - The main loop (`sub_0001A310`) passes `GEngine->Tick` the `rdtsc` time since the last frame, unclamped and with
    no tick-rate cap; `ULevel::Tick` (`sub_000E30D0`) scales it by `TimeDilation` and clamps it to 0.0005-0.4 s.
    Seconds per cycle (0x0040C590) is calibrated at boot against `KeTickCount` (`sub_00068010`), which the probe logs.
- `python -I tools/check_run.py <log>` says whether a run worked: maps loaded, match reached, crash, watchdog as timer
  or hang, untranslated instructions reached, menu and match fps (`settled` leaves out the window with the load),
  hitches and failed opens. It exits 0 on pass, 1 on fail; `--min-fps`, `--no-expect-match` and `--json` adjust it.
  Its tests are `python -I tools/test_check_run.py`. `[UNIMPL]` stops after 50 lines, so later addresses don't show.
- `tools/run_match.ps1` presses on a timer and can stop in a menu or enter Story Mode; prefer `drive_match.py`.

## Debugging tools
- `tools/play.ps1 -DrawLog` logs one frame's draws a second, every frame while F7 is held, and F5 steps through kinds
  of blended draw to leave out. It is the way to find out what drew a stray shape. Each draw names its depth buffer
  (`zeta`) and how many host pixels passed the depth and stencil tests (`passed`), so something that should be hidden
  and is not shows there. Logged frames wait on the GPU after every draw, so they hitch.
- `RECOMP_ZETA_COPY=0` stops carrying depth between depth buffers and colour surfaces at the same address (see
  `zeta_encode` in `src/gpu_d3d11.c`), which brings back distortion effects drawing through walls.
- `RECOMP_AUDIO_HOST=1` logs `[AUDIO-HOST]` starves, and `RECOMP_AUDIO_WAV=<file>` captures what the APU sends the
  device. The host counters cannot see holes in the sound; the capture can. The capture cannot see the device running
  dry (it holds every period rendered, however late), but each `[AUDIO-HOST] starve wav=<n> ms=<m>` line says m ms
  of silence was heard just before sample n of it.
- The APU frame thread runs at time-critical priority and yields once a frame only while another thread waits for its
  lock: under load, a thread at normal priority that yielded every frame fell behind the 43 ms device queue, and the
  menus crackled. `RECOMP_APU_PRIORITY=0` leaves it at normal priority.
- `RECOMP_APU_VOICE_LOG=1` logs every voice start as `[APU-ON]` with its time, handle, format and volume. A sound that
  logs no start was never handed to the APU, so the fault is on the game's side, not in mixing.
- The GP and EP DSPs are not run (#5). The mixdown (`mcpx_apu_dsp_frame`) mixes the 32 mixbins by what DirectSound
  uses them for:
  - Bins 0, 4, 6 and 8 go left and 1, 5, 7 and 9 go right.
  - Centre (2) and LFE (3) go to both at -3 dB.
  - Bin 10, the I3DL2 send, goes only through an I3DL2 reverb in `apu_reverb.c`, which stands in for the reverb in
    `xbox.bin`. It defaults to the Generic preset, the only one the game sets. Its input is high-passed at 120 Hz,
    so a steady low hum cannot ring one of the network's modes in one channel.
  - The FX sends (11-31) are dropped; nothing reaches them in UC2.

  Switches:
  - `RECOMP_APU_REVERB=0` turns the reverb off, and `=wet` plays it alone.
  - `RECOMP_APU_REVERB_PING=<s>` adds an impulse to the send every s seconds, so a capture holds the reverb's
    impulse response: `python -I tools/audio_check.py ir <wav>` measures RT60 and levels from it. `balance` reports
    left/right levels and clipping, and `clip` cuts A/B clips.
  - `RECOMP_APU_MIXDOWN_ALL=parity` brings back the old even-left/odd-right sum, and `=0` plays bins 0/1 only.
  - `RECOMP_APU_BIN_STATS=1` logs each bin's level every 10 s (`[APU-BIN]`), each voice's bins, volumes and HRTF state
    (`[APU-3D]`, `[APU-2D]`), and every GP command.
  - A 3D sound is two voices. A mono 2D voice sends to bin 10 and to bin 31 (the multipass bin). A 3D voice reads bin 31
    and applies the HRTF into bins 6/8/7/9 (XTLK front-left, back-left, front-right, back-right). Slots 0/1 take the
    filter's left output and 2/3 its right; `RECOMP_APU_HRTF_PAIRING=0` restores the old `b % 2` pairing.
- Visibility tests are D3D11 occlusion queries, answered a frame or so later; `RECOMP_GPU_STATS=1` counts them.
  `RECOMP_VIS_PIXELS=<n>` answers n pixels at once instead (307200, a full 640x480, was the old behaviour) and logs
  each caller as `[VIS]`. With 0, everything the game culls by these tests disappears.
- 16:9 widescreen (#9) wraps three functions in `src/recomp_manual.c`: the scene's perspective matrix
  (`sub_001379C0`), the canvas's per-frame update (`sub_00099350`, which makes a 640x480 canvas 853 wide) and the
  canvas flush (`sub_00142960`, which stretches full-width pieces, centres menus and spreads the match HUD's
  widgets by thirds). Full-screen movies are shown 4:3: CreateFile (`sub_00262187`) says the last `.xmv` opened was
  from the root `Movies` folder, or the boot code is playing one, while the decoder (`sub_00030570`) runs. The loading
  screen, from `Textures/Movies`, is stretched.
  `[WIDE]` lines log each projection once. `RECOMP_WIDE_LOG=1` logs each flush's widgets, where they sit and how
  far they moved, once a second per flush site (2: every flush but the menus'): have the owner play with it to place
  a misplaced HUD piece.
  `RECOMP_WIDE_VIEW_FLIP=<ms>` turns the wider view on and off every ms, so consecutive frames compare both at
  one spot, and `RECOMP_WIDE_ZONES=0` leaves the HUD and menus laid out from the left.
  `drive_match.py` saves frames as shown and compares only the middle 4:3 when the HUD is kept there.
- `RECOMP_LOG=<file>` writes the log straight to a file. Do not use `-RedirectStandardError`: its pipe slows the game.
- `RECOMP_GPU=sw` restores the software rasteriser, and `RECOMP_GPU_STATS=1` logs renderer counts every 5 s.
  "walks" counts pushbuffer walks, one per PUT the title kicks to (4-7 a frame in a match). A texture is hashed
  once a walk to see whether it changed, not at every draw: the title can rewrite one only after D3D's Lock has
  waited for the GPU to finish with it, so its bytes hold still within a walk.
- `RECOMP_GPU_TIMING=1` times the GPU by pass with D3D11 timestamp queries, read back several frames late so
  nothing waits. Every 10 s `[GPUTIME]` gives the mean GPU ms a frame by kind (draws, draws with a GPU vertex
  program, clears, the depth encode and decode passes, feedback and grow copies, the final blit) and by target
  (address, host size, draws), and `[GPUCALLS]` the device-context calls a frame. A pass's time runs to the next
  mark, so GPU idle time between them counts too. At scale 3 (2026-11-13) the GPU took 3.2 ms a frame in the
  corridor and 3.3-3.5 with 7 bots, nearly all of it draws; the combiner pixel shader is most of that: replaced
  by a trivial one for a test, it fell to 0.7 and 1.5 ms.
- Each draw sets only the state that changed since the last draw (`s_st` in `src/gpu_d3d11.c`): shaders, blend,
  depth and raster states, scissor, samplers, textures, and the draw constants. Code that sets state outside
  `d3d11_draw_inner` must call `state_forget()`. `RECOMP_GPU_STATE_CACHE=0` sets everything every draw.
- Pixel shaders are made per combiner setup (`psh_for` in `src/gpu_d3d11.c`): the general shader's source compiled
  with the setup's words (stage count, each stage's input/output/mapping words, the final combiner, texture modes,
  dot mapping, alpha test, cube stages) as literals, so the compiler folds the tests and keeps the combiner
  registers in registers. Colours, factors, the alpha reference and texture scales stay constants. They compile
  on the vertex programs' thread (a draw uses the general shader until its setup's is ready) and are kept in
  `%LOCALAPPDATA%\uc2-recomp\psh`; a match through the menus makes about 55 setups, about 20 ms each to compile (at most about 40).
  `[PSH]` reports setups and draws by shader every 10 s while either changes. `RECOMP_GPU_PS_SPECIAL=0` keeps the
  general shader, `RECOMP_GPU_PS_FLIP=<ms>` alternates the two (general while the count of periods is odd) for
  comparing frames, `RECOMP_GPU_PS_DUMP=1` writes each setup's HLSL to the working directory (move it under
  `build/`), and `RECOMP_GPU_VSH_SYNC=1` and `RECOMP_GPU_VSH_CACHE=0` apply to them too.
- Vertex programs run on the GPU (#2; `RECOMP_GPU_VSH=0` keeps them on the CPU): the walker hands D3D11 the
  program, its constants and the raw attribute bytes, and each program becomes a vertex shader (cached by its hash)
  that transforms, clips and culls.
  Fixed-function and screen-space batches, and programs that write constants, stay on the CPU. Shaders compile on
  a thread of their own (a program's batches stay on the CPU until its shader is ready) and are kept in
  `%LOCALAPPDATA%\uc2-recomp\vsh`, named by a hash of their source; `RECOMP_GPU_VSH_CACHE=0` keeps none and
  `RECOMP_GPU_VSH_SYNC=1` compiles on the walker. With `RECOMP_GPU_STATS=1` it logs GPU draws, batches left on the
  CPU while compiling, and shaders compiled or loaded.
  `RECOMP_GPU_VSH_FLIP=<ms>` alternates the GPU and CPU paths on the `GetTickCount64` clock (GPU while the count of
  periods is even), so frames grabbed at one spot compare them. `RECOMP_GPU_VSH_SEL=<bits>:<hex>` keeps on the GPU
  only programs whose hash has those low bits (`!` in front inverts it; 64 bits names one program), to find which
  program a difference comes from; `RECOMP_GPU_VSH_DUMP=1` writes each program's HLSL to the working directory (game
  data: move it under `build/`). `RECOMP_GPU_VSH_CHECK=1` reads every attribute back through what the GPU is handed
  and reports where it differs from the CPU path's read, and logs each program's attribute formats once.
- `RECOMP_FRAME_TRACE_ALL=1` with `RECOMP_FRAME_TRACE=<flag file>` logs every frame while the file exists, including
  each walk and jump, and `tools/frame_trace.py` summarises it. `run_match.ps1 -CaptureAt` frames are consecutive;
  report dumps are not, and `tools/sheet.py` makes a contact sheet of either.
- Dumps often catch a bare background between menu frames. That may be a fade or a frame caught mid-draw, not a hang.
  Compare several dumps, or a live window, first.
- `RECOMP_WATCHDOG_SECS=N` dumps registers, PUT/GET and the guest stack, then exits with code 3.
  `python -I tools/map_watchdog.py <log> third_party/xboxrecomp/tools/disasm/output/functions.json` maps the dump to
  function names. Stack words can be stale: only those at or above the reported esp are live.
- `RECOMP_WATCH=<va>` reports writes to a guest address. `RECOMP_FB_DUMP=<prefix>` writes frames as BMP files, and
  `RECOMP_PB_REPORT_MS=<ms>` sets how often. `RECOMP_PEEK=<va,va>` prints guest words at each report and in the
  watchdog dump, but shows `??` for `RECOMP_EXT_VMA` addresses.
- `RECOMP_UNIMPL_TRAP=1` stops at the first untranslated instruction actually reached.
- A temporary `void sub_XXXXXXXX_enter(void)` in `src/recomp_manual.c` is the quickest way to read guest state when a
  function is entered. Guest registers in a dump can identify the exact loop, so compare them with the lifted code.
- Before treating a stop as a hang, check for a deliberate one: search the log for `not mapped` and read the strings
  the code passes. The title shows a "dirty disc" screen and sleeps forever on some errors.
- Generated functions are `void sub_XXXXXXXX(void)` in `src/recomp/gen/recomp_*.c`.
- `faulthandler.dump_traceback_later` crashed the Python pipeline with an access violation, so do not sample the
  disassembler that way. Native crash logs repeat, so read the first `[CRASH]`, not the last.
- The runtime writes saves to `%LOCALAPPDATA%\uc2-recomp`, and `xbox_kernel.log` to the repo root (ignored).
- `third_party/xboxrecomp/docs/technical/xemu-debugging.md` describes comparing guest state with a working run in
  xemu. Keep xemu's files, BIOS and disc images out of this repo.

## Notes on the toolkit's output
- `func_id` category names are keyword guesses (for example 725 `game_vehicle`). Do not trust them.
- `tools/discover.py <default.xbe> build/discover` writes an earlier, independent function list. In `.text` the
  toolkit finds 10,736 functions, including 9,029 of its 9,317. Of the 288 only it found, 258 sit inside the
  toolkit's function bodies.
- Assets are cooked for Xbox and read by the game itself through the runtime's file layer.
- Vulkan was considered and set aside: D3D11 already draws on the GPU, and the remaining limits are on the CPU.

## Making a release
CI cannot build the game, so release zips are made on a machine that has built it:
1. Write `docs/release-notes/<version>.md`, commit, tag the commit (`git tag v1.2.0`) and push both.
2. If draws or shaders changed since `port/shaders.list` was made, record it again (`port/tools/setups.py`: `copy`, `record` the maps,
   `merge`, `fill`; `explore.py` adds menus, split screen, the story and other characters). A list of another layout is refused by
   the exe, and shaders it lacks are compiled in play. `coverage.py` says how much of an older `shaders.cache` it covers.
3. Build at the tag (`tools/build.cmd` or `bash port/build.sh`), so the exe reports that version.
4. `powershell -File tools/release.ps1 v1.2.0` writes `build/release/UC2Recomp-v1.2.0-Windows-x64.zip` and its
   `.sha256`. It holds the exe, its code DLL, `shaders.list`, README, LICENSE, `NOTICES.txt`, the licences, and `recomplauncher.json`
   (RecompLauncher's manifest, #45; the release refuses to go without it, and `check_release.py` checks it).
   `-Schema <file>` also validates it against a downloaded copy of the launcher's schema
   (https://recomplauncher.com/schema/recomplauncher.json; needs `python -m pip install jsonschema`). Before zipping, `tools/check_release.py` refuses any file holding a certificate key from your
   `assets/default.xbe`, any copy of a file from `assets/`, a program holding a stretch of the XBE, and any other binary; it needs `assets/` as setup
   left it.
5. Unzip it outside the repo and run `python port/tools/first_run.py <folder> <.iso>`, then play a match from it.
6. `-Upload` makes a draft GitHub release for the tag with both files and the notes. Look it over, then publish it.
