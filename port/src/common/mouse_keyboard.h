#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#include "core/input.h"

// the keyboard and mouse as the controller on port 0, and the mouse as the view's own axes
namespace uc::keys {

void Start(void* hwnd);  // window thread, the game window is up
bool Message(void* hwnd, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result);  // window thread
void Join(input::Pad& pad);                 // the held keys onto port 0's pad
bool TakeMouse(float& dx, float& dy);       // game thread: scaled counts since the last call
bool Capturing();                         // a row of the settings page waits for a key
bool KeyboardActive();                      // keyboard or mouse used last, not a controller

struct Action {
    const char* id;
    const char* label;
    const char* defaults;  // key names, comma separated
};
const Action* Actions(size_t* count);
std::string Binding(size_t action);
void Bind(size_t action, int vk);  // the key replaces the action's; 0 clears it; a key held by another action leaves it
void ResetBindings();
void Restore(size_t action);  // its default keys, taken from the actions that have them
void LoadBindings();               // after the settings load
int PressedKey();                  // a bindable key or button held now, 0 for none; the game sees none while asked

}  // namespace uc::keys
