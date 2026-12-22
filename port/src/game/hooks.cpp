// UC2 hooks for the comparison: a fixed spawn and no boot logo waits, as the current port has them
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdlib>
#include <cstring>

#include "common/options.h"
#include "xdk/hle.h"
using namespace kernel;

static bool Readable(uint32_t va, uint32_t len) {
    MEMORY_BASIC_INFORMATION mi;
    if (va < 0x10000 || va >= 0xF0000000u) return false;
    const uint8_t* p = g_base + va;
    if (!VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT || (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    return p + len <= static_cast<uint8_t*>(mi.BaseAddress) + mi.RegionSize;
}
static uint32_t Rd(uint32_t va) { return Readable(va, 4) ? R32(va) : 0; }
static const char* Name(uint32_t obj) {
    uint32_t names = Rd(0x440560), index = Rd(obj + 0x24), entry = index < Rd(0x440564) ? Rd(names + 4 * index) : 0;
    return Readable(entry, 0x40) ? static_cast<const char*>(HostPtr(entry + 0xC)) : "?";
}
static uint32_t g_seed = [] { const char* e = std::getenv("UC_SPAWN"); return e ? uint32_t(std::strtoul(e, nullptr, 0)) : 0u; }();
static uint32_t Next() { g_seed = g_seed * 1103515245u + 12345u; return g_seed >> 16 & 0x7FFF; }
static ULONGLONG g_hit = 0;
static bool g_over = false;
// the draw is RatePlayerStart's, directly or through RandRange
static bool Rating(uint32_t frame) {
    if (!g_seed || g_over) return false;
    const char* n = Name(Rd(frame + 4));
    bool hit = !std::strcmp(n, "RatePlayerStart");
    if (!hit && !std::strcmp(n, "RandRange")) {
        uint32_t vt = Rd(frame);
        for (uint32_t off = 8; off < 0x200 && !hit; off += 4) {
            uint32_t q = Rd(frame + off);
            if (q > frame + off && q - frame < 0x4000 && Rd(q) == vt) {
                hit = !std::strcmp(Name(Rd(q + 4)), "RatePlayerStart");
                break;
            }
        }
    }
    ULONGLONG now = GetTickCount64();
    if (hit) {
        if (!g_hit) LOGI("bench: spawn rating");
        g_hit = now;
    } else if (g_hit && now - g_hit > 2000) {
        g_over = true;
        LOGI("bench: spawn chosen");
    }
    return hit;
}

X86_EXTERN_FUNC(__imp__sub_0003E890);
X86_FUNC(sub_0003E890) {  // FRand(frame, result)
    uint32_t frame = R32(ctx.esp + 4), result = R32(ctx.esp + 8);
    __imp__sub_0003E890(ctx, base);
    if (Rating(frame)) {
        float f = float(Next()) / 32767.0f;
        std::memcpy(HostPtr(result), &f, 4);
    }
}
X86_EXTERN_FUNC(__imp__sub_0003D930);
X86_FUNC(sub_0003D930) {  // Rand(frame, result)
    uint32_t esp = ctx.esp, frame = R32(esp + 4), result = R32(esp + 8);
    __imp__sub_0003D930(ctx, base);
    int32_t max = int32_t(R32(esp - 4));
    if (max > 0 && Rating(frame)) W32(result, Next() % uint32_t(max));
}
X86_EXTERN_FUNC(__imp__sub_00266885);
X86_FUNC(sub_00266885) {  // Sleep(ms): the boot logos' two
    static const bool script = std::getenv("UC_SPAWN") != nullptr;
    LOG_FIRST(1, "uc: guest base %llX", (unsigned long long)uintptr_t(g_base));
    uint32_t ret = R32(ctx.esp);
    bool boot = ret == 0x19CED || ret == 0x19D1C;
    if (boot && (uc::Opt().skip_intros || script)) W32(ctx.esp + 4, 0);
    __imp__sub_00266885(ctx, base);
}

X86_EXTERN_FUNC(__imp__sub_0002EE50);
X86_FUNC(sub_0002EE50) {  // the boot code's movie player, (player in ecx): the logos, to their end
    if (uc::Opt().skip_intros) {
        ctx.esp += 4;
        return;
    }
    __imp__sub_0002EE50(ctx, base);
}

bool ReadSampleTime(X86Context& ctx, uint8_t* base);
bool ReadSampleTimeEbx(X86Context& ctx, uint8_t* base) {
    uint32_t eax = ctx.eax;
    ReadSampleTime(ctx, base);
    ctx.ebx = ctx.eax;
    ctx.eax = eax;
    return true;
}
// the online UI's engine was never made: pops the call's three arguments and fails it
bool NoOnlineScreen(X86Context& ctx, uint8_t*) {
    if (R32(ctx.esp)) return false;
    ctx.esp += 12;
    ctx.eax = 0x80004005;
    return true;
}
