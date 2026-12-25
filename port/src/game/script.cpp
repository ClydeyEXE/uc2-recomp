#include "game/script.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <vector>
using namespace kernel;

namespace uc::ue {

namespace {
constexpr uint32_t kReturnValue = 0x400, kParam = 0x80;  // property flags
constexpr uint32_t kParmsSize = 0x66, kPropertyFlags = 0x38, kOffset = 0x40, kNext = 0x30, kChildren = 0x34;

struct Hooked {
    const char* type;
    const char* function;
    Handler handler;
    uint32_t node = 0;
};
std::vector<Hooked>& Hooks() {
    static std::vector<Hooked> h;
    return h;
}
uint64_t g_filter = 0;  // of the hooked functions' addresses: most calls stop there
uint64_t Bit(uint32_t node) { return 1ull << (node >> 4 & 63); }
}  // namespace

}  // namespace uc::ue

X86_EXTERN_FUNC(__imp__sub_00044590);

void uc::ue::ScriptCall::Original() {
    uint32_t esp = ctx.esp;
    ctx.esp -= 12;
    W32(ctx.esp, 0xFFFFFFF0u);
    W32(ctx.esp + 4, frame);
    W32(ctx.esp + 8, result);
    ctx.ecx = object;
    __imp__sub_00044590(ctx, g_base);
    ctx.esp = esp;
}
uint32_t uc::ue::ScriptCall::R32Of(uint32_t property) { return R32(property + kOffset); }

// runs a script function's code: (object in ecx; frame: vtable, function, object, code, locals; result)
X86_FUNC(sub_00044590) {
    using namespace uc::ue;
    uint32_t frame = R32(ctx.esp + 4), node = R32(frame + 4);
    if (g_filter & Bit(node))
        for (const Hooked& h : Hooks())
            if (h.node == node) {
                ScriptCall call{ctx, ctx.ecx, node, frame, R32(ctx.esp + 8), R32(frame + 0x10)};
                uint32_t ebx = ctx.ebx, esi = ctx.esi, edi = ctx.edi, ebp = ctx.ebp, esp = ctx.esp;
                h.handler(call);
                ctx.ebx = ebx, ctx.esi = esi, ctx.edi = edi, ctx.ebp = ebp;
                ctx.esp = esp + 12;
                return;
            }
    __imp__sub_00044590(ctx, base);
}

namespace uc::ue {

void Hook(const char* type, const char* function, Handler handler) { Hooks().push_back({type, function, handler}); }

void UpdateHooks() {
    static ULONGLONG next = 0;
    ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 250;
    uint64_t filter = 0;
    for (Hooked& h : Hooks()) {
        uint32_t type = FindClass(h.type);
        h.node = type ? OwnFunction(type, h.function) : 0;
        if (h.node) filter |= Bit(h.node);
    }
    if (filter != g_filter) {
        size_t found = 0;
        for (const Hooked& h : Hooks()) found += h.node != 0;
        LOGI("uc: %zu of %zu script hooks in place", found, Hooks().size());
    }
    g_filter = filter;
}

uint32_t Invoke(X86Context& ctx, uint32_t object, const char* function, std::initializer_list<Param> params,
                uint32_t type) {
    uint32_t f = object ? Property(type ? type : Class(object), function) : 0;
    if (!f) return 0;
    struct {
        uint32_t eax, ecx, edx, ebx, esi, edi, ebp, esp;
    } saved{ctx.eax, ctx.ecx, ctx.edx, ctx.ebx, ctx.esi, ctx.edi, ctx.ebp, ctx.esp};
    // strings and parameters below what the title has on its stack
    uint32_t top = ctx.esp - 64;
    uint32_t bytes = (R16(f + kParmsSize) + 31u) & ~15u, result_at = 0;
    for (const Param& p : params) top -= p.kind == Param::String ? (uint32_t(p.text.size()) + 16) & ~3u : 0;
    uint32_t at = (top - bytes) & ~15u, text = top;
    std::memset(At<void>(at), 0, bytes);
    for (uint32_t p = R32(f + kChildren); p; p = R32(p + kNext)) {
        uint32_t flags = R32(p + kPropertyFlags);
        if (!(flags & kParam)) continue;
        if (flags & kReturnValue) result_at = at + R32(p + kOffset);
        for (const Param& given : params) {
            if (_stricmp(given.name, Name(p))) continue;
            uint32_t to = at + R32(p + kOffset);
            if (given.kind == Param::String) {
                uint32_t n = uint32_t(given.text.size()) + 1;
                std::memcpy(At<char>(text), given.text.c_str(), n);
                W32(to, n > 1 ? text : 0), W32(to + 4, n > 1 ? n : 0), W32(to + 8, n > 1 ? n : 0);
                text += (n + 15) & ~3u;
            } else if (std::strcmp(Name(Class(p)), "ByteProperty") == 0) {
                *At<uint8_t>(to) = uint8_t(given.value);
            } else {
                W32(to, given.value);
            }
        }
    }
    ctx.esp = at;
    ctx.ecx = object;
    CallGuest(ctx, kProcessEvent, {f, at, 0});
    uint32_t result = result_at ? R32(result_at) : 0;
    ctx.eax = saved.eax, ctx.ecx = saved.ecx, ctx.edx = saved.edx, ctx.ebx = saved.ebx, ctx.esi = saved.esi;
    ctx.edi = saved.edi, ctx.ebp = saved.ebp, ctx.esp = saved.esp;
    return result;
}

template <class F>
static void Delegates(uint32_t object, F&& each) {
    for (uint32_t t = Class(object); t; t = Super(t))
        for (uint32_t p = R32(t + kChildren); p; p = R32(p + kNext))
            if (!std::strcmp(Name(Class(p)), "DelegateProperty")) each(R32(p + kOffset));
}

void Repoint(uint32_t object, uint32_t from, uint32_t to) {
    Delegates(object, [&](uint32_t offset) {
        if (R32(object + offset) == from) W32(object + offset, to);
    });
}

// StaticConstructObject(class in ecx, errors in eax; outer, name, flags, template, ..), then the class's constructor
static uint32_t Construct(X86Context& ctx, uint32_t type, uint32_t like, uint32_t errors) {
    constexpr uint32_t kConstruct = 0x5BC30, kClassConstructor = 0xB0, kTransientPackage = 0x42F96C;
    uint32_t eax = ctx.eax, ecx = ctx.ecx, edi = ctx.edi, esi = ctx.esi;
    ctx.ecx = ctx.edi = type;
    ctx.eax = ctx.esi = errors;
    uint32_t object = CallGuest(ctx, kConstruct, {R32(kTransientPackage), 0, 0, like, 0, 0});
    ctx.eax = eax, ctx.ecx = ecx, ctx.edi = edi, ctx.esi = esi;
    if (!object) return 0;
    CallGuest(ctx, R32(type + kClassConstructor), {object});
    return object;
}
uint32_t Make(X86Context& ctx, uint32_t type, uint32_t errors) { return type ? Construct(ctx, type, 0, errors) : 0; }
uint32_t Clone(X86Context& ctx, uint32_t like, uint32_t errors) {
    uint32_t object = like ? Construct(ctx, Class(like), like, errors) : 0;
    if (!object) return 0;
    // the engine has made every delegate call the copy itself
    Delegates(object, [&](uint32_t offset) {
        uint32_t target = R32(like + offset);
        W32(object + offset, target == like ? object : target);
    });
    return object;
}

}  // namespace uc::ue
