/**
 * Unreal Championship 2 - Recompiled Game Entry Point
 *
 * This is the Windows executable that hosts the recompiled game code.
 * It performs the following initialization sequence:
 *
 * 1. Load the original XBE file from disk
 * 2. Initialize the Xbox memory layout (map data sections to original VAs)
 * 3. Initialize the Xbox kernel replacement layer
 * 4. Initialize the kernel bridge (thunk table in Xbox memory)
 * 5. Set up game file paths for I/O redirection
 * 6. Initialize the stack pointer
 * 7. Install VEH crash handler for diagnostics
 * 8. Call the game's original entry point (recompiled)
 *
 * Customize this file for your game:
 *   - Set YOUR_GAME_ENTRY_POINT to the XBE entry point address
 *   - Where the game is and the check of its default.xbe: src/game_disc.c
 *   - Add any CRT global pre-initialization your game needs
 *   - Customize the VEH handler for game-specific crash diagnosis
 *
 * XBE Details (fill in from xbe_parser output):
 *   Title:       Unreal Championship 2
 *   Title ID:    0x4D570021
 *   Base addr:   0x00010000
 *   Entry point: 0x0026867F
 *   Code size:   ~2768 KB (.text)
 *   Sections:    18
 *   Kernel imports: 156
 */

#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>

#include "data_dir.h"
#include "play_log.h"
#include "game_disc.h"

/* xboxrecomp runtime headers */
#include <xbox/xboxrecomp.h>

#include "version.h"            /* written by tools/version.cmake as the game builds */

/*
 * If xboxrecomp.h is not an umbrella header in your setup, include
 * the individual headers directly:
 *
 * #include "kernel.h"
 * #include "xbox_memory_layout.h"
 * #include "d3d8_xbox.h"
 * #include "dsound_xbox.h"
 * #include "xinput_xbox.h"
 */

/* ── Global register state (defined in xbox_memory_layout.c) ── */

/* RECOMP_TLS is not optional here. The runtime defines these thread-local, and
 * a plain `extern` referencing a __declspec(thread) variable does not resolve
 * to the calling thread's copy -- it resolves to the image's TLS template. The
 * host side then writes g_esp somewhere the generated code never reads, so the
 * guest starts with every register at zero and faults immediately, having
 * apparently ignored the setup that visibly ran. */
extern RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_esp;
extern RECOMP_TLS uint32_t g_ebx, g_esi, g_edi;
extern RECOMP_TLS uint32_t g_seh_ebp;
/* x87 and SSE state. Global for the same reason the volatile GPRs are: one
 * guest routine can lift to several C functions, so a value written in one
 * body is read in the next. Defined in xbox_memory_layout.c like the rest of
 * the register file. */
extern RECOMP_TLS double g_fp_stack[8];
extern RECOMP_TLS int g_fp_top;
extern RECOMP_TLS uint16_t g_fp_control_word;
extern RECOMP_TLS uint32_t g_mxcsr;
extern RECOMP_TLS int g_fp_cmp;
extern RECOMP_TLS RecompXmm g_xmm0, g_xmm1, g_xmm2, g_xmm3;
extern RECOMP_TLS RecompXmm g_xmm4, g_xmm5, g_xmm6, g_xmm7;
extern ptrdiff_t g_xbox_mem_offset;

/* ── XBE Constants ─────────────────────────────────────────── */

/*
 * TODO: Set these from your xbe_parser output.
 * Run: py -3 -m tools.xbe_parser game/default.xbe
 */
#define YOUR_GAME_ENTRY_POINT   0x0026867F  /* XBE entry point VA */

/* Under RecompLauncher (RECOMPLAUNCHER_DATA set), the log and the toolkit's
 * xbox_kernel.log go to logs\ in the launcher's data folder: it allows writes
 * only in the game's folder and that one, replaces the files beside the exe on
 * each update, and sends the newest .log in its logs folder with a crash report
 * (recomplauncher.json, #45). Either is left alone if the start already set it
 * (RECOMP_LOG, XBOX_KERNEL_LOG). The folder comes straight from the variable
 * rather than from ucc2_data_dir(), which logs the folder it chose before the
 * log is open. Returns 1 under the launcher. */
/* --check-game (the launcher's setup step) logs to check_game.txt rather than
 * the play log, so setting up again keeps the last game's log, the one a crash
 * report needs; .txt, so the launcher never takes it for the newest .log. */
static int managed_play_log;

static const char *log_name(const char *play)
{
    managed_play_log = !wcsstr(GetCommandLineW(), L"--check-game");
    return managed_play_log ? play : "check_game.txt";
}

static int launcher_logs(void)
{
    WCHAR dir[MAX_PATH], shortp[MAX_PATH];
    char log[MAX_PATH * 3], path[MAX_PATH * 3];
    BOOL lossy = FALSE;
    DWORD n = GetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", dir, MAX_PATH);

    if (!n || n >= MAX_PATH - 8)
        return 0;
    CreateDirectoryW(dir, NULL);        /* the launcher makes it; in case */
    wcscat_s(dir, MAX_PATH, L"\\logs");
    CreateDirectoryW(dir, NULL);
    /* fopen takes the ANSI code page; a folder it cannot spell gets its short name. */
    if (!WideCharToMultiByte(CP_ACP, 0, dir, -1, log, sizeof log - 32, NULL, &lossy) || lossy)
        if (!GetShortPathNameW(dir, shortp, MAX_PATH) ||
            !WideCharToMultiByte(CP_ACP, 0, shortp, -1, log, sizeof log - 32, NULL, NULL))
            return 1;
    if (!getenv("XBOX_KERNEL_LOG")) {
        _snprintf(path, sizeof path, "%s\\xbox_kernel.log", log);
        path[sizeof path - 1] = 0;
        _putenv_s("XBOX_KERNEL_LOG", path);
    }
    if (!getenv("RECOMP_LOG")) {
        _snprintf(path, sizeof path, "%s\\%s", log, log_name("play_log.log"));
        path[sizeof path - 1] = 0;
        _putenv_s("RECOMP_LOG", path);
    }
    return 1;
}

/* The settings a player's start runs with, the same as tools/play.ps1's. A
 * prebuilt exe is started bare (double-clicked, or by a launcher), and the
 * runtime's defaults are its bring-up ones: no sound, no pad, no window. So when
 * no RECOMP_ variable is set at all, these are; a start that sets any (play.ps1,
 * the scripted runs, a developer) is left exactly as it asked. RECOMP_GAME_ISO
 * only says where the game is, so it does not count. The log goes beside the
 * exe as play_log.txt, or to the data folder if that is not writable; under
 * RecompLauncher, launcher_logs() places it. */
static void player_defaults(void)
{
    static const char *const defaults[][2] = {
        { "RECOMP_EXT_VMA", "1" },      { "RECOMP_AC97_READY", "1" },  { "RECOMP_PB_EXEC", "1" },
        { "RECOMP_VBLANK", "paced" },   { "RECOMP_PB_WALK", "dma" },   { "RECOMP_GUEST_CPUS", "2" },
        { "RECOMP_HEAP_RECLAIM", "1" }, { "RECOMP_DISPATCH_GATE", "1" }, { "RECOMP_FB_WINDOW", "1" },
        { "RECOMP_USB", "1" },          { "RECOMP_KEYBOARD", "1" },    { "RECOMP_D3D_PRESENT", "1" },
    };
    WCHAR *env = GetEnvironmentStringsW(), *e, exe[MAX_PATH], *slash;
    char log[MAX_PATH * 3];
    FILE *f;
    size_t i;

    for (e = env; e && *e; e += wcslen(e) + 1)
        if (_wcsnicmp(e, L"RECOMP_", 7) == 0 && _wcsnicmp(e, L"RECOMP_GAME_ISO=", 16) != 0) {
            FreeEnvironmentStringsW(env);
            launcher_logs();
            return;
        }
    if (env)
        FreeEnvironmentStringsW(env);
    for (i = 0; i < sizeof defaults / sizeof defaults[0]; i++)
        _putenv_s(defaults[i][0], defaults[i][1]);
    if (launcher_logs())
        return;
    log[0] = 0;
    if (GetModuleFileNameW(NULL, exe, MAX_PATH) && (slash = wcsrchr(exe, L'\\'))) {
        swprintf_s(slash + 1, MAX_PATH - (slash + 1 - exe), L"%hs", log_name("play_log.txt"));
        if ((f = _wfopen(exe, L"a")) != NULL) {
            fclose(f);
            WideCharToMultiByte(CP_ACP, 0, exe, -1, log, sizeof log, NULL, NULL);
        }
    }
    if (!log[0])
        ucc2_data_path(log, sizeof log, log_name("play_log.txt"));
    if (log[0])
        _putenv_s("RECOMP_LOG", log);
}

/* Recompiled entry point (generated by recomp pipeline) */
extern void xbe_entry_point(void);

/* ── VEH crash handler ─────────────────────────────────────── */

/*
 * Vectored Exception Handler for crash diagnostics.
 *
 * When the recompiled game hits an access violation, this handler prints
 * the faulting address, all Xbox register values, and a native stack trace.
 * This is your primary debugging tool during bring-up.
 *
 * Customize this for your game:
 *   - Add game-specific address checks (GPU register probes, etc.)
 *   - Add dumps of game-specific globals (heap handles, state flags)
 *   - Add SEH simulation if your game uses __try/__except
 */
/* Name the guest function a fault happened in, and recover the call chain.
 *
 * Recompiled code faults as ordinary native code, so the exception record
 * carries a host RIP and nothing else -- there is no guest program counter to
 * report, and the host address changes every build. Two things recover the
 * guest view:
 *
 *   - every generated function is a real symbol in the image (sub_005A03C0
 *     and so on), so the linker's PDB already maps host address back to guest
 *     function. dbghelp turns an anonymous RIP into that name.
 *
 *   - every lifted call pushes its guest return address onto the guest stack
 *     before jumping, so the stack still holds the chain. Scanning up from esp
 *     for values inside the code sections recovers it.
 *
 * ponytail: the stack scan is a scan, not a frame walk -- these are FPO frames
 * with no reliable ebp chain, so there is nothing to walk. It over-reports,
 * since addresses from returned-from calls linger below esp, but naming the
 * guest function is the whole question at a fault.
 *
 * Requires linking dbghelp and keeping the .pdb beside the .exe.
 */
static void print_guest_context(void *rip)
{
    /* SYMBOL_INFO is variable-length: the name is written past the struct, so
     * it must be over-allocated with MaxNameLen set to the slack. */
    char buf[sizeof(SYMBOL_INFO) + 256];
    SYMBOL_INFO *sym = (SYMBOL_INFO *)buf;
    DWORD64 disp = 0;

    memset(buf, 0, sizeof(buf));
    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
    sym->MaxNameLen = 255;
    if (SymFromAddr(GetCurrentProcess(), (DWORD64)(uintptr_t)rip, &disp, sym))
        fprintf(stderr, "  in %s+0x%llX\n",
                sym->Name, (unsigned long long)disp);

    if (g_xbox_mem_offset && g_esp) {
        const uint32_t *sp =
            (const uint32_t *)((uintptr_t)g_xbox_mem_offset + g_esp);
        int shown = 0, i;
        fprintf(stderr, "  guest stack (return addresses, innermost first):\n");
        for (i = 0; i < 256 && shown < 24; i++) {
            uint32_t v = sp[i];
            if (v > g_xbox_code_lo && v < g_xbox_code_hi) {
                fprintf(stderr, "    [esp+%-4d] 0x%08X\n", i * 4, v);
                shown++;
            }
        }
        /* When the frame is gone, say so, and fall back on what is left.
         *
         * A fault inside a block copy leaves no return address in range: the
         * copy is a host memmove and its caller's frame is further up than
         * this reaches. Worse, a copy that ran past its buffer overwrites the
         * stack itself, so the list comes out empty exactly when it is most
         * needed -- and an empty list under a promising heading reads like
         * "nothing to see" rather than "the evidence is destroyed". */
        if (!shown)
            fprintf(stderr, "    (no return addresses in range)\n");

        /* Everything below only pays for itself when the scan came back
         * empty. A crash where the chain was recovered already says what
         * happened, and burying that under another twenty lines makes the
         * common report worse to read. */
        if (!shown) {
            uint32_t k;

            /* The indirect-call history, which the stack cannot overwrite.
             * recomp_manual.c prints this too, but only from
             * recomp_icall_fail_log -- a page fault inside a block copy
             * never reaches that path, and this is the same information by
             * the route the fault actually took.
             *
             * Declared here rather than included: main.c does not pull in
             * recomp_types.h, and recomp_manual.c spells it the same way. */
            extern volatile uint32_t g_icall_trace[16];
            extern volatile uint32_t g_icall_trace_idx;

            fprintf(stderr, "  recent ICALL targets:");
            for (k = 0; k < 16; k++)
                fprintf(stderr, " %08X",
                        g_icall_trace[(g_icall_trace_idx + k) & 15]);
            fprintf(stderr, "\n");

            /* The frame unfiltered. The pointers and lengths handed to
             * whatever faulted live here and look nothing like code, so the
             * filter above drops exactly what is wanted. On the crash this
             * was written for, one of these words was the end of the mapped
             * RAM mirror -- which is what identified the fault as a copy
             * running off its buffer rather than a stray pointer. */
            for (i = 0; i < 20; i++)
                fprintf(stderr, "    raw[esp+%-4d] 0x%08X\n", i * 4, sp[i]);
        }
    }
}

/* The emulated APU.
 *
 * Two entry points that had no callers anywhere in the tree. apu_mmio_hook.c
 * documents apu_hook_handle_mmio as "called from VEH in main.c" and no main.c
 * called it; apu_decode_and_handle's first line is `if (!g_apu_state) return
 * false` and nothing assigned g_apu_state. So with RECOMP_AC97_READY set the
 * APU's registers were unmapped to be trapped, and every trap was then
 * declined and surfaced as an access violation on the first register
 * DirectSound touched. The VEH below now reaches apu_hook_handle_mmio
 * through the toolkit's xbox_VehMmioFault.
 *
 * Declared rather than included so this does not depend on src/apu being on
 * the include path. */
typedef struct MCPXAPUState MCPXAPUState;
extern MCPXAPUState *mcpx_apu_init_standalone(uint8_t *ram_ptr);
extern MCPXAPUState *g_apu_state;

/* RECOMP_EXC_STATS=1: every exception the process takes, counted. Each one is
 * a trip through the kernel and every vectored handler, and the APU's and the
 * AC'97 page's registers are reached that way, so a title's audio code can
 * spend real time here. The handler goes in front of the others 15 s after
 * start (they are installed during init and would see the faults first), and
 * every 10 s prints an [EXC] line: the count, then the commonest (exception
 * code, thread, host address relative to the exe, guest VA for an access
 * violation in guest memory). It counts and declines, so behaviour is
 * unchanged. tools/prof.py's names apply to the addresses. */
#define EXC_SLOTS 64
static struct { DWORD code, tid; uintptr_t rip; uint32_t va; LONG n; } s_exc[EXC_SLOTS];
static volatile LONG s_exc_total, s_exc_lock;
static ULONGLONG s_exc_t0;

static LONG CALLBACK exc_stats_veh(PEXCEPTION_POINTERS ep)
{
    DWORD code = ep->ExceptionRecord->ExceptionCode, tid = GetCurrentThreadId();
    uintptr_t rip = (uintptr_t)ep->ContextRecord->Rip;
    uint32_t va = 0;
    ULONGLONG now = GetTickCount64();
    int i;

    if (code == EXCEPTION_ACCESS_VIOLATION) {
        uintptr_t f = (uintptr_t)ep->ExceptionRecord->ExceptionInformation[1];
        uintptr_t b = (uintptr_t)g_xbox_mem_offset;
        if (f >= b && f - b < 0x100000000ull)
            va = (uint32_t)(f - b);
    }
    InterlockedIncrement(&s_exc_total);
    if (InterlockedExchange(&s_exc_lock, 1))
        return EXCEPTION_CONTINUE_SEARCH;
    for (i = 0; i < EXC_SLOTS; i++) {
        if (!s_exc[i].n || (s_exc[i].code == code && s_exc[i].tid == tid && s_exc[i].rip == rip
                            && (s_exc[i].va & ~0xFFu) == (va & ~0xFFu))) {
            s_exc[i].code = code; s_exc[i].tid = tid; s_exc[i].rip = rip; s_exc[i].va = va;
            s_exc[i].n++;
            break;
        }
    }
    if (now - s_exc_t0 >= 10000) {
        uintptr_t base = (uintptr_t)GetModuleHandleW(NULL);
        fprintf(stderr, "[EXC] %.1f s: %ld exceptions", (now - s_exc_t0) / 1000.0, s_exc_total);
        for (int k = 0; k < 12; k++) {
            int best = -1;
            for (i = 0; i < EXC_SLOTS; i++)
                if (s_exc[i].n > 0 && (best < 0 || s_exc[i].n > s_exc[best].n))
                    best = i;
            if (best < 0)
                break;
            fprintf(stderr, " | %ld x %08lX tid %lu exe+0x%llX va 0x%08X", s_exc[best].n,
                    s_exc[best].code, s_exc[best].tid,
                    (unsigned long long)(s_exc[best].rip - base), s_exc[best].va);
            s_exc[best].n = -s_exc[best].n;
        }
        fprintf(stderr, "\n");
        memset(s_exc, 0, sizeof s_exc);
        InterlockedExchange(&s_exc_total, 0);
        s_exc_t0 = now;
    }
    InterlockedExchange(&s_exc_lock, 0);
    return EXCEPTION_CONTINUE_SEARCH;
}

static DWORD WINAPI exc_stats_arm(LPVOID unused)
{
    (void)unused;
    Sleep(15000);
    s_exc_t0 = GetTickCount64();
    AddVectoredExceptionHandler(1, exc_stats_veh);
    fprintf(stderr, "[EXC] counting exceptions (RECOMP_EXC_STATS)\n");
    return 0;
}

static LONG CALLBACK veh_handler(PEXCEPTION_POINTERS ep)
{
    if (ep->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) {
        uintptr_t fault_addr = ep->ExceptionRecord->ExceptionInformation[1];

        /*
         * GPU register probe at 0xFD000000 range.
         * Some games probe NV2A registers directly. On real hardware this
         * returns GPU state; here we just skip the instruction.
         * TODO: Implement mini x86-64 decoder for instruction skipping,
         * or connect to the xbox_nv2a library for proper handling.
         */
        if (fault_addr >= 0xFD000000 && fault_addr < 0xFE000000) {
            return EXCEPTION_CONTINUE_SEARCH;
        }

        /* Trapped hardware registers (APU, USB OHCI) -> their models.
         *
         * The other half of RECOMP_AC97_READY: reporting the codec ready is
         * what lets DirectSoundCreate past its first gate, and from there it
         * drives the APU directly, so the registers have to fault to be seen.
         * "Handled" means the access was decoded and the instruction stepped
         * over, so execution resumes instead of unwinding. */
        if (xbox_VehMmioFault(ep))
            return EXCEPTION_CONTINUE_EXECUTION;

        fprintf(stderr, "[CRASH] Access violation at RIP=0x%llX, fault addr=0x%llX (%s)\n",
            (unsigned long long)ep->ContextRecord->Rip,
            (unsigned long long)fault_addr,
            ep->ExceptionRecord->ExceptionInformation[0] ? "write" : "read");
        fprintf(stderr, "  Xbox regs: eax=0x%08X ecx=0x%08X edx=0x%08X esp=0x%08X\n",
            g_eax, g_ecx, g_edx, g_esp);
        fprintf(stderr, "  Xbox regs: ebx=0x%08X esi=0x%08X edi=0x%08X\n",
            g_ebx, g_esi, g_edi);
        fprintf(stderr, "  Xbox VA of fault: 0x%08X\n",
            (uint32_t)(fault_addr - (uintptr_t)g_xbox_mem_offset));
        print_guest_context((void *)ep->ContextRecord->Rip);

        /*
         * TODO: Add game-specific diagnostics here. Examples:
         *
         * Dump CRT heap handle:
         *   uint32_t heap = *(uint32_t *)((uint8_t *)g_xbox_mem_offset + HEAP_HANDLE_VA);
         *   fprintf(stderr, "  CRT heap handle: 0x%08X\n", heap);
         *
         * Dump game state:
         *   uint32_t state = *(uint32_t *)((uint8_t *)g_xbox_mem_offset + GAME_STATE_VA);
         *   fprintf(stderr, "  Game state: %u\n", state);
         */

        /* Print native stack return addresses for debugging */
        {
            uintptr_t *sp = (uintptr_t *)ep->ContextRecord->Rsp;
            fprintf(stderr, "  Native stack (first 8 return addrs):\n");
            for (int i = 0; i < 64 && sp[i]; i++) {
                if (sp[i] >= 0x140000000ULL && sp[i] < 0x150000000ULL) {
                    fprintf(stderr, "    [%d] 0x%llX\n", i, (unsigned long long)sp[i]);
                }
            }
        }
        fflush(stderr);
    }

    return EXCEPTION_CONTINUE_SEARCH;
}

/* ── WinMain ───────────────────────────────────────────────── */

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                   LPSTR lpCmdLine, int nCmdShow)
{
    void *xbe_data = NULL;
    size_t xbe_size = 0;
    const char *game_dir = NULL;

    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;

    player_defaults();

    /* RECOMP_LOG=<file>: the log goes straight to a file. Redirecting through
     * PowerShell puts a slowly drained pipe under every line. */
    open_play_log(managed_play_log);

    /* Unbuffered output for immediate visibility during debugging */
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    printf("=== Unreal Championship 2 - Static Recompilation ===\n");
    /* First in the log, so a bug report says which build it came from. */
    fprintf(stderr, "uc2-recomp %s\n", UCC2_VERSION);
    /* The data folder before anything reads from it: its first use copies the
     * old shared folder's data across (data_dir.c). */
    ucc2_data_dir();
    /* Keep the display and the PC awake while the game runs: pad input does not
     * reset Windows' idle timer, so a player on a controller would otherwise have
     * the display turn off mid-match, and once it is off each Present blocks for
     * about 200 ms (the game drops to about 4 fps). Held until the process ends. */
    SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
    printf("Loading XBE...\n");

    /* Install VEH handler (first handler in chain) */
    /* Load symbols up front rather than from inside the handler: at fault
     * time the process is already in a bad way, and SymInitialize
     * allocates. Failure is not fatal -- the handler prints no name. */
    SymSetOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_UNDNAME);
    SymInitialize(GetCurrentProcess(), NULL, TRUE);
    AddVectoredExceptionHandler(1, veh_handler);
    if (getenv("RECOMP_EXC_STATS"))
        CloseHandle(CreateThread(NULL, 0, exc_stats_arm, NULL, 0, NULL));

    /* Step 1: Find the game (--game, the kept choice, assets\, or a picker),
     * check its default.xbe is the one this exe was built from, and load it. */
    {
        int rc = ucc2_game_load(&xbe_data, &xbe_size, &game_dir);
        if (rc)
            return rc < 0 ? 0 : rc;     /* -1: --check-game, and the check passed */
    }
    printf("XBE loaded: %zu bytes\n", xbe_size);

    /* Step 2: Initialize Xbox memory layout */
    printf("Initializing Xbox memory layout...\n");
    if (!xbox_MemoryLayoutInit(xbe_data, xbe_size)) {
        MessageBoxA(NULL, "Failed to initialize Xbox memory layout.\n"
                    "The required virtual address range may be unavailable.",
                    "Recomp", MB_ICONERROR);
        free(xbe_data);
        return 1;
    }

    g_xbox_mem_offset = xbox_GetMemoryOffset();
    printf("Xbox memory mapped. Offset: 0x%llX\n", (unsigned long long)g_xbox_mem_offset);

    /* Bring up the emulated APU.
     *
     * Gated on the same variable that unmaps its registers, because the two
     * halves are useless apart: a trap with no model declines every access,
     * and a model nothing traps into never sees a register. The APU walks
     * Xbox physical RAM to find voice buffers, so it gets the guest RAM
     * base. */
    if (getenv("RECOMP_AC97_READY")) {
        g_apu_state = mcpx_apu_init_standalone((uint8_t *)xbox_GetMemoryBase());
        fprintf(stderr, "[BOOT] emulated APU %s\n",
                g_apu_state ? "up" : "FAILED to initialise");
    }

    /* The USB host controllers, so the title's XAPI can find a pad. Does nothing
     * unless RECOMP_USB is set. The VEH above reaches them through
     * xbox_VehMmioFault. Declared rather than included, like the APU above. */
    {
        extern void xbox_OhciInit(void);
        xbox_OhciInit();
    }

    /* Draw on the GPU instead of the software rasteriser. */
    {
        extern void gpu_d3d11_register(void);
        extern void recomp_manual_gpu_init(void);
        gpu_d3d11_register();
        recomp_manual_gpu_init();
    }

    /* Step 3: Initialize Xbox kernel */
    printf("Initializing Xbox kernel replacement...\n");
    xbox_kernel_init();

    /* Step 4: Set game directory for file I/O path translation */
    {
        extern void xbox_path_init(const char *game_dir, const char *save_dir);
        xbox_path_init(game_dir, ucc2_data_dir_utf8());
    }

    /* Step 5: Initialize kernel bridge (thunk table in Xbox memory) */
    printf("Initializing kernel bridge...\n");
    xbox_kernel_bridge_init();

    /* Step 6: Initialize stack */
    g_esp = XBOX_STACK_TOP;

    /*
     * TODO: Pre-initialize CRT globals if needed.
     *
     * Many Xbox games use the MSVC CRT. The CRT's __heap_init sets up a
     * heap descriptor at a game-specific address. You may need to
     * pre-initialize __active_heap to avoid small-block heap issues:
     *
     *   uint32_t *active_heap = (uint32_t *)((uint8_t *)g_xbox_mem_offset + ACTIVE_HEAP_VA);
     *   *active_heap = 1;  // 1 = system heap (HeapAlloc), avoids SBH init
     *
     * Find ACTIVE_HEAP_VA by searching the disassembly for __heap_init
     * or by looking for the CRT's __active_heap global in the data section.
     */

    printf("\n=== Initialization complete ===\n");
    printf("Entry point: 0x%08X\n", YOUR_GAME_ENTRY_POINT);
    printf("ESP: 0x%08X\n", g_esp);

    /* Build the flat dispatch table before the guest runs.
     *
     * Without this recomp_lookup falls back to a binary search over the
     * whole function table -- roughly log2(n) branches on *every*
     * indirect call, which for a 45,000-function C++ title is about 16
     * every time the game goes through a vtable. Half-Life 2 spent most
     * of its static initialisation inside recomp_lookup for exactly this
     * reason, and it read as a hang.
     *
     * Optional by design: if the allocation fails the search still works,
     * so a failure is worth one line and not a fatal error. */
    if (!recomp_dispatch_init())
        fprintf(stderr, "[BOOT] flat dispatch unavailable; "
                        "indirect calls will use the binary search\n");

    /* Arm the hang watchdog. Does nothing unless RECOMP_WATCHDOG_SECS is set,
     * and must be called from this thread -- the guest registers it samples are
     * thread-local, so it has to be handed the copies belonging to the thread
     * that runs guest code.
     *
     * Not optional boilerplate: without this call RECOMP_WATCHDOG_SECS is
     * silently inert, and the one diagnostic that tells a hang from slowness
     * does nothing while appearing to be set. */
    xbox_WatchdogStart();

    /* Step 7: Call the recompiled entry point */
    printf("\nStarting game...\n");
    fflush(stdout);

    xbe_entry_point();

    printf("\nGame returned. Cleaning up...\n");

    /* Cleanup */
    xbox_kernel_shutdown();
    xbox_MemoryLayoutShutdown();
    free(xbe_data);

    return 0;
}

/* Console entry point (for debugging -- lets you see printf output) */
int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return WinMain(GetModuleHandle(NULL), NULL, GetCommandLineA(), SW_SHOW);
}
