#pragma once
// Script functions taken over by name, and script values made and passed from here
#include <initializer_list>
#include <string>

#include "game/uobject.h"

namespace uc::ue {

struct ScriptCall {
    X86Context& ctx;
    uint32_t object, function, frame, result;
    uint32_t locals;  // parameters first
    void Original();  // the function's own code

    template <class T>
    T Arg(const char* name, T fallback = {}) const {
        uint32_t p = Property(function, name);
        return p ? *At<T>(locals + R32Of(p)) : fallback;
    }
    static uint32_t R32Of(uint32_t property);  // the property's offset
};
using Handler = void (*)(ScriptCall&);

// runs handler in place of the class's own function of that name, not one a subclass has in its place
void Hook(const char* type, const char* function, Handler handler);
void UpdateHooks();  // the title's thread, each frame: finds what has loaded, again after a level change

// a named parameter for Call; a string is passed as the engine's own kind, which it copies
struct Param {
    enum Kind { Int, Float, Bool, String } kind;
    const char* name;
    uint32_t value = 0;
    std::string text;
    Param(const char* n, int v) : kind(Int), name(n), value(uint32_t(v)) {}
    Param(const char* n, uint32_t v) : kind(Int), name(n), value(v) {}
    Param(const char* n, bool v) : kind(Bool), name(n), value(v) {}
    Param(const char* n, float v) : kind(Float), name(n) { std::memcpy(&value, &v, 4); }
    Param(const char* n, const std::string& v) : kind(String), name(n), text(v) {}
    Param(const char* n, const char* v) : kind(String), name(n), text(v) {}
};
// a script function of the object, or of the class given in its place: its first 4 bytes of result
uint32_t Invoke(X86Context& ctx, uint32_t object, const char* function, std::initializer_list<Param> params = {},
                uint32_t type = 0);

// a new object of the class of like, starting as a copy of it; errors: an output device, a script frame is one
uint32_t Clone(X86Context& ctx, uint32_t like, uint32_t errors);
uint32_t Make(X86Context& ctx, uint32_t type, uint32_t errors);  // a new object of the class, as the class has it
// the delegates of object that call from call to instead
void Repoint(uint32_t object, uint32_t from, uint32_t to);

}  // namespace uc::ue
