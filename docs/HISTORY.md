# Fixed so far, and how

Read this when a symptom looks familiar, or before changing the code a fix touched. GitHub Issues have what is still open.

1. **Freeze after the first flip.** The dump's registers fit the spin at `loc_00386C60` in `sub_00386B30`
   (`eax=2`, `ecx=3`, `esi=0xD`, `edi=0xA`), which waits for the semaphore to reach the fence. It is not the
   `0x400B10` loop in `sub_00386AC0`. `RECOMP_WATCH` showed the semaphore at `0x80267000` written only once, to 3, by
   D3D at init. The executor dropped releases because it had no target. `sub_00386840_enter` in `recomp_manual.c` now
   supplies the target from `device+0x30`.
2. **"Dirty disc" fatal screen.** `sub_0001A110` draws a message and calls `Sleep(0xFFFFFED8)`, so it looks like a
   hang. It was reached through `ReadFile beyond EOF` in `sub_00015D20`, because `NtReadFile` rejected a buffer at
   `0x74000008`. `bridge_va_mapped` did not know about `RECOMP_EXT_VMA` memory. This is fixed in
   `patches/xboxrecomp-extvma-buffers.patch`.
3. **Movies stuck or crawling.** XMV (`sub_002C5E0A`) times frames with the vblank count at `device+0x1DE8`, read by
   `sub_00382610`, and adds a skew at `+0xC8` that tracks real time. With no vblanks the count never moved. Tying it
   to flips (21 Hz) made the two clocks disagree, so the skew kept jumping and frames were scheduled further away.
   `RECOMP_VBLANK=paced` delivers real 60 Hz vblanks to D3D's own ISR. Do not register the count with
   `xbox_Nv2aFrameCounter` as well.
4. **Freeze on pressing Start.** The original fence wait's "GPU far behind" path spins on PGRAPH `0x400B10` and sleeps on
   the event at `device+0x1DCC` (`miniport+0x1A4`) that a GPU interrupt sets. `src/recomp_manual.c` replaces
   `sub_00386B30`: it kicks the fence if newest, then waits on the semaphore, giving up after 250 ms with GET not moving.
   It logs `[D3D] fence ...: no GPU progress` then, and the original's callback at `device+0x19FC` is not called.
5. **Pad not seen.** `main.c` never called `xbox_OhciInit`, so `RECOMP_USB` did nothing.
6. **Untranslated CRT x87 targets.** The table at `0x0040AAB8` has targets `0x002B7B7C` and `0x002B7C1E` that were
   never translated, because neighbouring functions started two bytes further in. Skipped calls left values on the
   FPU stack. `recomp_lookup_manual` now supplies both.
   This did not fix the fatal screen, whatever the commit "Supply missing CRT x87 entries to reach map loading" says.
7. **Fatal screen on Begin Match.** `RtlRaiseException` only logs and returns, so code ran on after every `throw`. Loading
   a match throws "Can't resolve package name" in normal use, and running past it ended in a garbage file name and
   `sub_00016784`'s dirty disc call. `src/recomp_manual.c` now replaces `_CxxThrowException` (`sub_002BA881`): it walks
   `fs:[0]`, reads the MSVC tables, runs destructors, then longjmps to a wrapper that runs the catch funclet and its
   continuation. `[EH]` lines log each throw.

   Limits: only C++ throws are handled. Raises through `RtlRaiseException` still return, and `__except` is not
   dispatched. Each function with a catch needs a wrapper, and each continuation an entry in `tools/add_eh_entries.py`.
   The game has 11 such functions, and all are covered, except one in an XDK section (funclet `0x374BF1`), which was not
   decoded. A throw with no site logs `NO CATCH SITE` and falls through as before.
8. **Frozen map load.** `sub_002043A0`, the wrapper for GetVisibilityTestResult, waited for a report the executor never
   writes. `src/recomp_manual.c` now reports the test done with 640x480 pixels visible, so occlusion culling never
   culls. That may cost speed.
9. **Flicker and popping.** D3D runs recorded pushbuffers by jumping into them. A non-zero `NO_OPERATION` before the jump
   (argument `<< 5` | code) traps to D3D's interrupt handler `sub_0038D600`, whose codes 12-14 write the recording's
   return jump and fixups (`sub_003863F0`). `d3d_software_method` in `recomp_manual.c` does that from the walk. Unhandled,
   each tail returned to its first caller and old commands replayed, which was also why `RECOMP_PB_WALK=dma` livelocked.
   D3D patches those `NO_OPERATION`s while GET shows the GPU has not reached them, so GET must be exact, which only the
   DMA walk gives.
10. **Low frame rate.** `src/gpu_d3d11.c` draws on the GPU through `nv2a_backend.h`. The kick's PFB flush spin is gone
    (`sub_00386FA0` in `recomp_manual.c`), so the game thread no longer waits while the executor runs vertex programs.
    Those run on the raster pool with duplicate indices removed. `RECOMP_LOG` replaces PowerShell's slow stderr pipe.
    SSX3-recomp (GPL, Vulkan) was a useful reference for this toolkit's GPU path; its code was read for approach, not
    copied.
11. **Checkerboard of missing triangles.** Strips alternate winding, and culling added for the GPU path did not allow for
    it. `raster_batch_program` now swaps every other triangle's first two vertices.
12. **Arena exhausted.** Contiguous frees were ignored without `RECOMP_HEAP_RECLAIM`, so the arena ran out about two
    minutes into a match. Reusing blocks then crashed on pages the last owner had protected, so `xbox_ContiguousAllocEx`
    now resets their protection.
13. **Crashes in XPP.** `sub_00399A84`, `sub_003998CA` and the others faulted on `0xFFFFFFFF`, reached through a transfer
    descriptor that had been freed: `sub_00398505` sets a freed descriptor's link to that value. USB submits run on a game
    thread at DISPATCH and completions in a DPC on the timer thread, with nothing keeping them apart, so the free list
    and the queues raced. `RECOMP_DISPATCH_GATE=1` serializes them as the single CPU does. A scripted match crashed at
    about 3.5 minutes without it, and did not crash in four runs of 400 s or in a longer soak with it. The stray
    `[OHCI0] STALL: 21 09` before the crash in a played match did not appear in any gated run, so it looks like a symptom of the
    race, not a gap in `src/usb`.
14. **Chopped audio and a 10 ms stall per update.** `sub_002F96C7`, on every DirectSound DoWork, tests `0xFE85A018`, word 6
    of EP program memory, for `0xCCCCCC`, and otherwise takes the DSP to have crashed and resets it (`sub_002F9487`). No EP
    program runs here, so the word stayed 0: about 50 resets a second, each stopping the sequencer (SECTL XCNTMODE off) and
    stalling 10 ms. The frame thread filled that time with silent periods, so about half the output was digital zero, and
    the voices resumed where they stopped. `mcpx_apu_dsp_ack_poll` now writes the word, and a stopped sequencer produces no
    frames for up to 50 ms, as in xemu. In a 400 s capture, runs of zero with sound on both sides went from 17,020 to 3,
    click candidates from 3,993 to 2, and resets to 0. Match frame rate rose from the 40s to about 60 at the same point.
    The GP and EP memories are plain RAM (only `0xFE800000..0xFE830000` traps), so `mcpx_apu_mmio_*` never sees them.
15. **Black boxes.** UC2 draws its projected shadows into 256x256 B8 surfaces (format `0x119`, pitch 256), then multiplies
    the scene by them with blend `DST_COLOR, SRC_COLOR` and a combiner that lerps from 0.5 grey to the texture. The
    vertex-program path dropped triangles for 1 byte a pixel, so the map stayed all zero and the projector darkened its
    whole frustum. Those triangles now reach the back end, and `gpu_d3d11.c` reads a target sampled as format `0x13` from
    blue, as luminance. `tools/play.ps1 -DrawLog` found this: it logs one frame's draws each second.
16. **Black boxes on explosions.** Explosions draw sprites into a 320x240 distortion map (`0x801CD000`), then a full-screen
    pass with stage program `0xA621` reads the scene through it: `DOT_PRODUCT` then `DOT_ST`, with an alpha test on the map.
    The shader returned zero for those modes, so wherever a sprite had written alpha the pass drew black, blocky from the
    low-resolution map. A colour grading pass (`0x2621`) uses the same pair and was losing about a quarter of its light.
    The modes are implemented for stage 1 followed by stage 2. Blending can't darken here, so the clue was that hiding
    additive draws removed the box: they fed the map.
17. **Cutscenes hitched.** In Story Mode videos 1-8 frames a second took 25-80 ms and audio underran. The guest core
    spent half its time in `sub_002C6B80`, the XMV player's YUV 4:2:0 to BGRA converter for a 16x16 macroblock, because
    lifted MMX/SSE does every op lane by lane on thread-local register globals. It is now hand-written in
    `recomp_manual.c` with SSE2 intrinsics on locals, instruction for instruction, reading mm4-mm7 and xmm4-xmm7 from
    the guest and writing back the registers the original leaves. A harness running both bodies on 5000 random
    macroblocks (including saturating inputs and non-standard constants) matched every output byte and register, and
    it is about 12x faster (17.0 to 1.45 us a macroblock). A cutscene then held 157-159 fps with no underruns.
18. **Boot movies stalled now and then.** In about one boot in five the logo movie froze for up to a second at a time,
    `[IRQ] wait ... gate holder has reached no safe point` lines appeared and audio underran. The holder was the timer
    thread inside D3D's GPU interrupt DPC (`sub_0038CFA0`), which writes the vblank ack to PCRTC_INTR_0 and spins until
    PMC_INTR_0's PCRTC bit drops. The suspected cycle (a vblank posted to the DPC with `tick_busy` up) was wrong: logged
    while it spun, PMC_INTR_EN_0 was 0, `tick_busy` 0 and the ack written, but the vblank-ack thread that takes it was
    not running. Its stack showed it inside `SwitchToThread`, from the watch's first 2 ms. That call yields only to a
    thread ready on the same processor, and that was the timer thread, just woken to run the DPC: the watch handed it
    its core and queued behind the spin for 60-600 ms. The watch now spins on a pause for those 2 ms, which cost no more
    CPU (the yield returned at once whenever nothing else was ready). That alone left 1 boot in 15 with a 340 ms ack, the
    thread woken from its 1 ms wait into the same queue, so the thread also runs time-critical; it works for
    microseconds a vblank. With both, 15 boots in a row had no `[IRQ] wait`, no underruns, vblank gaps of 12-21 ms and
    no ack later than 7 ms, against gaps of up to 686 ms before.
19. **Distortion effects showed through walls.** The purple barrier on Sovereign, and cloaked players, were visible
    through anything in front of them. Both are distortion effects. A full-screen pass reads the scene's Z24S8 depth
    buffer (`0x80620000`) as an A8R8G8B8 texture and draws it into a half-size colour surface (`0x807FA000` on
    Sovereign, `0x8074C000` on Aqueduct); the effect's sprites then draw into the distortion map with that surface as
    their depth buffer, so walls hide them. Depth lived only in D3D11 depth buffers and colour in render targets, so
    the read found nothing and the sprites tested against an empty depth buffer. Depth buffers are now sampleable,
    and two passes carry the bytes across in the console's layout: `zeta_encode` when a draw samples a depth buffer's
    address, `zeta_decode` when a depth buffer's address was last written as colour. Visibility tests were the
    first suspect (they always answered "all visible") and now return real counts too, but did not change the glow:
    the draw log showed the glow covering a pillar in front of it, which no culling decision can do.
20. **The countdown before a match was silent.** "The match is about to begin... 3, 2, 1" plays
    `A_Gameplay.Countdown` once a second, and the game did ask XACT for it each time, but no voice started. Its wave
    is in `A_Weapon.xwb`, the one streaming wave bank: XACT fills each of a voice's two packets with an overlapped
    read. The tick fits one packet, so on the second XACT finds no data left and asks `sub_00362D65` whether anything
    is in flight before ending the stream. A packet whose read had finished but which had not gone to DirectSound
    counted as done, so the stream was ended empty and the packet dropped. On the Xbox the read is still running at
    that point; the runtime completes reads before they return. At that one call (returning to `0x00369C08`) such a
    packet now counts as in flight, and XACT hands it over the next time it services the voice. Other short sounds in
    that bank, such as `A_Weapon.SN_Raise`, were silent for the same reason.
21. **Game clock 0.2-0.4% off real time, different every boot.** The main loop (`sub_0001A310`) times frames with
    `rdtsc` times seconds per cycle (`0x0040C590`), which `sub_00068010` calibrates at boot by counting cycles while
    `KeTickCount` moves 200 ms. The runtime wrote `KeTickCount` from `GetTickCount()`, which moves in steps of about
    15.6 ms, so the calibration came out 0.996-1.002x the emulated clock's 733 MHz rate and the level clock and match
    timer ran that much off (#20). `KeTickCount` now counts milliseconds from the performance counter
    (`patches/xboxrecomp-gpu-backend.patch`), and the calibration comes out exact. The frame rate never mattered: the
    delta is unclamped up to the level's 0.0005-0.4 s, and `tools/tick_rates.py` measured the same movement, fire and
    timers at 60, 144, 240 and no limit.
22. **Matches were louder on the left, and 3D sounds had no left/right.** The GP and EP DSPs are not run, so the
    mixdown stands in for them, and it summed even mixbins left and odd right (#5). That put bin 10, the I3DL2 reverb
    send, dry into the left ear (along with the centre bin), and the LFE bin into the right: in matches the left channel
    ran 1-6 dB louder. Bins are now mixed by what DirectSound uses them for, and bin 10 goes through a reverb with the
    game's one listener setting (I3DL2 Generic, set once at audio init). Separately, a 3D voice's first four slots are
    its HRTF submixes, which DirectSound sets to bins 6, 8, 7, 9 (front-left, back-left, front-right, back-right). The
    VP fed slot b from the filter's channel b % 2, so the front-right bin got the left ear and the right ear went to
    the muted back pair: bins 6 and 7 matched to 0.1 dB in every 10 s window. Slots 0 and 1 now take the left output
    and 2 and 3 the right.
23. **The menus crackled when the machine was busy.** Going back and forth between the main menu and Instant Action
    sometimes gave bursts of dropouts: XAudio2 underruns, up to 184 in a two-minute run, 5 s of silence in 4 s of
    sound. Nothing showed in a `RECOMP_AUDIO_WAV` capture, which holds what was rendered, not when. The APU frame
    thread fell behind its 43 ms device queue. It yielded the processor once every 32-sample frame, a yield that dates
    from when voice locks waited on the APU lock, and with every processor busy each yield cost 3-5 ms: eight frames
    to a 5.3 ms period. At normal priority its 1-3 ms pacing waits also woke 8 ms and more late. It had been like that
    before the audio work of #5; it only shows when something else loads the machine, so runs came in good and bad
    stretches. The thread now yields only while another thread waits for its lock, and runs at time-critical
    priority.
24. **Spots on DM-Ascension were much louder in one ear.** A steady 52 Hz ambient hum reaches the reverb send, and the
    reverb's feedback network decays at full length down to DC: a tone that lands on one of its modes rings on in one
    output and cancels in the other. At one spawn the right channel ran 6.3 dB above the left, the hum 14 dB above its
    dry level on the right and 22 dB above the left (#5). The reverb's input is now high-passed at 120 Hz; the hum
    comes out level and the right channel drops 6.7 dB, while the decay and level above 200 Hz are unchanged. Before
    the reverb, the send went dry into the left channel and that spot was louder still, on the left.
25. **The Stinger's firing sound cut out, or never played.** Holding the trigger, the sound stopped after about 2.4 s
    while the voice kept running, and a bot's shot could be silent from the start (#5). The game streams that loop
    (`A_Weapon.xwb` entry 165, 16-bit PCM) through a 512-byte head and two 22 KB buffers, from a heap block it has
    already freed. DirectSound names the page with `MmGetPhysicalAddress` on every packet, but the APU's byte check
    trusts only live named blocks, so the address fell through to the contiguous window's high-water case and the
    voice read the empty window: in scripted 3-5 bot matches 5-49 packets in a run were all zeros, every one resolved
    as `hiwin` with the data sitting in RAM. A page the title named as RAM that no live window page claims now
    resolves to RAM; the same matches play every stream packet with data.

## The port on XboxXBE-Recomp (`port/`, from v0.6)
26. **Grass and other ground lit up from some places (DM-Ascension).** The title queues draws after the library's
    `SetStateVB` and `LazySetState` have run, and the port read the texture settings when it later walked the queue, so
    a draw could take the next object's: in one burst, 28 of 119 frames had a wrong one. The settings are now taken when
    those two run, and it is 0 of 119, with the other draws unchanged.
27. **The coup de grace lesson could not be finished with a mouse.** The combo needs both triggers together, then again,
    then a jump, and the prompts showed one button. The prompt now shows both clicks with a "+", and the lesson
    completes with them.
28. **A source build failed on a missing header.** New files in `port/sdk` were left out of the patch, because
    `port/commit.sh` committed changed files only. Building from a clean copy with `Setup.cmd` found it: do that before
    a release.
29. **Look was upside down on a controller after the tutorial.** Its view lesson turns the setting over at each pull of a
    trigger and saves it, and a mouse button is a trigger there. Mouse look has its own setting, so nothing showed until
    a controller was picked up. Mouse buttons no longer turn it over.
30. **The hum of flag bases and torches was too strong.** The port left out DirectSound's `SetFilter`, which 15 ambient
    sounds use as a parametric equalizer to cut a band at 84-145 Hz. Its gain is stored less one in 1/8192, so -8192 takes the
    band out. The width of the band is our guess. Music and a 3-bot match are within about 2 dB of the old port's
    captures.
31. **The picture stuttered in a first match.** Each shader was compiled at its first draw: 93 in the first two maps,
    with a worst frame of 323 ms. The first start now compiles them all, 2000 in 4 s (15 s on four processor threads), and the same
    run compiles none and has a worst frame of 39 ms. Six sessions of kinds the list was not made from compiled 1.
32. **The mouse turned the view while the game held it.** Story scenes, finishing moves and leaps take the look stick away
    (`MasterHijackKey`), and mouse look was added after that check. With the lock set for 10 s, the view turned over
    100 degrees; now it stays, and nothing is left over when the lock ends. The tutorial's opening film was never affected.
33. **Clicks, crackle and dropouts.** Three causes. A sound stopped in mid-wave left a step in the output: it now fades from its last level
    (9 clicks in four runs of quick map changes, now 0). Loud moments went over full scale, up to 307 samples in a run:
    a limiter now acts there only, on at most 2% of the sound. And the output thread had normal priority, so with two processor threads the
    output ran dry 1-3 times in 30 s: now never.
34. **A map change could freeze for good.** Seen once in some 50 changes. XACT guards its lists by raising the interrupt
    level, which shuts out everything else on the console's one processor; here its timer ran at the same time on another
    thread, and one of its lists ended up pointing at itself. The level is now a lock (`kernel::SetIrql`). It also closed a
    v0.6.0 game after 6491 s (#49): the timer takes an event off its queue, the game stops that sound and frees the event, and the timer
    goes on with it. With the lock off and that moment held for 20 ms, 7-bot matches crashed there in 14 to 38 s with the
    player's call chain, or at the queue's own removal in 55 s; with the lock on, the same runs had no two threads there, no event changed in use and no crash. The freeze itself never came back on demand.
35. **Short sounds were silent: locking on, letting go, the countdown and more.** The bug of entry 20, which the new port did not
    carry the fix for, so v0.6.0 has it: a sound of one packet was dropped because reads finish before they return. 102 of
    the game's 7212 waves are that short, but they are played often: in scripted fights 394 of 832 sounds started were such, and
    none without the fix (`port/src/game/short_sounds.cpp`). `UC_SOUNDS` with `port/tools/sounds.py` lists what played.
36. **Setting a match up with a mouse was guesswork.** A click did what A does: it chose and went on at once, from the first
    weapon list to the second and from there to the match, while on the rules it went nowhere. A click now only chooses, both
    weapon lists stay open, and a button of the port's own goes on (`port/src/game/match_setup.cpp`), in Instant Action and
    the story. It shows with mouse and keyboard only. With the menus' animations off, going back to the characters left none
    chosen and accept did nothing, on a controller too, since v0.6.0: the choice now comes back.
37. **The game was always in English.** The kernel told it the console was set to English, though the disc has five languages (#51).
    It now reports the Language setting (`port/src/common/language.cpp`), read once at the start as the game does. The
    French and Italian "More Info" on the character page is longer than the English and moves further left of the Next button.
38. **Signing in to Xbox Live opened an empty page.** From Networked Combat and from the pause menu (#25); before v0.6.0 it closed
    the game. The service is gone, and the page that would sign in had nothing to show. Both now say that the game could not
    connect, in its own message box and its own words in the five languages, and go back to where you were
    (`NoSignIn` in `port/src/game/recomp_menu.cpp`). The box also closes with B, which the game's one-button boxes ignore.
