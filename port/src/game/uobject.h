#pragma once
// The engine's own object system by name: classes, properties, script functions
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>

#include "xdk/hle.h"

namespace uc::ue {

constexpr uint32_t kProcessEvent = 0x446A0;  // (object in ecx; function, parameters, result)

const char* Name(uint32_t object);
const char* NameText(uint32_t name);  // a name value's own
uint32_t Class(uint32_t object);
uint32_t Super(uint32_t type);
bool IsA(uint32_t object, const char* type);
uint32_t Object(uint32_t index);  // of every object there is; 0 for a hole
bool Alive(uint32_t object);  // still among the objects, and safe to ask of an address that was one
uint32_t ObjectCount();
uint32_t FindClass(const char* name);                      // cached, 0 while not loaded
uint32_t Property(uint32_t type, const char* name);        // the property object, looked up through the supers
uint32_t Offset(uint32_t object, const char* property);    // cached a class and name; 0 when there is none
uint32_t Function(uint32_t object, const char* name);      // by the object's class
uint32_t OwnFunction(uint32_t type, const char* name);     // the class's own, 0 when it is a super's
void Forget();                                             // what was looked up: a level change may unload it
// calls a script function with its parameters as they lie in memory; false when the object has none of that name
bool Call(X86Context& ctx, uint32_t object, const char* function, void* parameters = nullptr, size_t size = 0);

template <class T>
T* At(uint32_t va) { return reinterpret_cast<T*>(kernel::g_base + va); }
template <class T>
T Get(uint32_t object, const char* property, T fallback = {}) {
    uint32_t at = object ? Offset(object, property) : 0;
    return at ? *At<T>(object + at) : fallback;
}
template <class T>
bool Set(uint32_t object, const char* property, T value) {
    uint32_t at = object ? Offset(object, property) : 0;
    if (at) *At<T>(object + at) = value;
    return at != 0;
}

bool GetBool(uint32_t object, const char* property);
bool SetBool(uint32_t object, const char* property, bool value);

uint32_t LocalPlayer();           // the first player's controller, 0 before there is one
void SetLocalPlayer(uint32_t player);

}  // namespace uc::ue
