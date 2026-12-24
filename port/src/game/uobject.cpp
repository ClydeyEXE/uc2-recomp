#include "game/uobject.h"

#include <mutex>
#include <unordered_map>
#include <vector>
using namespace kernel;

namespace uc::ue {

namespace {
constexpr uint32_t kNames = 0x440560, kObjects = 0x4405CC;  // TArrays: data, count
// UObject, UField, UStruct, UFunction, UProperty
constexpr uint32_t kIndex = 4, kName = 0x24, kClass = 0x28, kSuper = 0x2C, kNext = 0x30, kChildren = 0x34, kParmsSize = 0x66,
                   kOffset = 0x40, kBitMask = 0x54;

struct Key {
    uint32_t type;
    std::string name;
    bool operator==(const Key&) const = default;
};
struct Hash {
    size_t operator()(const Key& k) const { return std::hash<std::string>()(k.name) ^ k.type * 2654435761u; }
};

std::recursive_mutex g_lock;
std::unordered_map<Key, uint32_t, Hash> g_fields;
std::unordered_map<std::string, uint32_t> g_classes;

// a field of the class or one it extends
uint32_t Field(uint32_t type, const char* name) {
    std::lock_guard guard(g_lock);
    auto& found = g_fields;
    Key key{type, name};
    if (auto it = found.find(key); it != found.end()) return it->second;
    for (uint32_t t = type; t; t = R32(t + kSuper))
        for (uint32_t f = R32(t + kChildren); f; f = R32(f + kNext))
            if (!_stricmp(Name(f), name)) return found[key] = f;
    return found[key] = 0;
}
}  // namespace

const char* Name(uint32_t object) { return NameText(R32(object + kName)); }
const char* NameText(uint32_t index) {
    if (index >= R32(kNames + 4)) return "";
    uint32_t entry = R32(R32(kNames) + index * 4);
    return entry ? At<const char>(entry + 0xC) : "";
}
uint32_t Class(uint32_t object) { return R32(object + kClass); }
uint32_t Super(uint32_t type) { return R32(type + kSuper); }
bool IsA(uint32_t object, const char* type) {
    for (uint32_t c = object ? Class(object) : 0; c; c = Super(c))
        if (!_stricmp(Name(c), type)) return true;
    return false;
}
uint32_t ObjectCount() { return R32(kObjects + 4); }
uint32_t Object(uint32_t index) { return index < ObjectCount() ? R32(R32(kObjects) + index * 4) : 0; }

bool Alive(uint32_t object) { return object && Object(R32(object + kIndex)) == object; }

uint32_t FindClass(const char* name) {
    std::lock_guard guard(g_lock);
    auto& found = g_classes;
    if (auto it = found.find(name); it != found.end()) return it->second;
    for (uint32_t i = 0, n = ObjectCount(); i < n; i++) {
        uint32_t o = Object(i);
        if (o && !_stricmp(Name(o), name) && Class(o) && !std::strcmp(Name(Class(o)), "Class")) return found[name] = o;
    }
    return 0;
}

uint32_t Property(uint32_t type, const char* name) { return Field(type, name); }
uint32_t Offset(uint32_t object, const char* property) {
    uint32_t p = Field(Class(object), property);
    return p ? R32(p + kOffset) : 0;
}
uint32_t Function(uint32_t object, const char* name) { return Field(Class(object), name); }

uint32_t OwnFunction(uint32_t type, const char* name) {
    for (uint32_t f = R32(type + kChildren); f; f = R32(f + kNext))
        if (!_stricmp(Name(f), name)) return f;
    return 0;
}
void Forget() {
    std::lock_guard guard(g_lock);
    g_fields.clear();
    g_classes.clear();
}

bool Call(X86Context& ctx, uint32_t object, const char* function, void* parameters, size_t size) {
    uint32_t f = object ? Function(object, function) : 0;
    if (!f) return false;
    uint32_t eax = ctx.eax, ecx = ctx.ecx, edx = ctx.edx, ebx = ctx.ebx, esi = ctx.esi, edi = ctx.edi, ebp = ctx.ebp,
             esp = ctx.esp;
    uint32_t bytes = (std::max<uint32_t>(uint32_t(size), R16(f + kParmsSize)) + 15) & ~15u;
    uint32_t at = (esp - bytes - 16) & ~15u;
    std::memset(At<void>(at), 0, bytes);
    if (size) std::memcpy(At<void>(at), parameters, size);
    ctx.esp = at;
    ctx.ecx = object;
    CallGuest(ctx, kProcessEvent, {f, at, 0});
    if (size) std::memcpy(parameters, At<void>(at), size);
    ctx.eax = eax, ctx.ecx = ecx, ctx.edx = edx, ctx.ebx = ebx, ctx.esi = esi, ctx.edi = edi, ctx.ebp = ebp, ctx.esp = esp;
    return true;
}

namespace {
uint32_t* Bits(uint32_t object, const char* property, uint32_t& mask) {
    uint32_t p = object ? Field(Class(object), property) : 0;
    if (!p) return nullptr;
    mask = R32(p + kBitMask);
    return At<uint32_t>(object + R32(p + kOffset));
}
uint32_t g_player = 0;
}  // namespace

bool GetBool(uint32_t object, const char* property) {
    uint32_t mask, *bits = Bits(object, property, mask);
    return bits && (*bits & mask);
}
bool SetBool(uint32_t object, const char* property, bool value) {
    uint32_t mask, *bits = Bits(object, property, mask);
    if (!bits) return false;
    *bits = value ? *bits | mask : *bits & ~mask;
    return true;
}

uint32_t LocalPlayer() { return g_player; }
void SetLocalPlayer(uint32_t player) {
    if (player != g_player) Forget();
    g_player = player;
}

}  // namespace uc::ue
