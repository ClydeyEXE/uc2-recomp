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
uint32_t BindRevision();           // changes with the keys
// the mouse in menus: where the pointer is on the picture, 0 to 1 each way; false away from it or not in use
bool Pointer(float& x, float& y);
bool PointerMoved();               // since the last call
int TakeClicks();                  // left button presses since the last call
bool PointerHeld();                // the left button is down
void Press(int button);            // a tap of a pad button: 0-7 A B X Y black white LT RT, 8-13 the d-pad, start, back
void PointerAsked();               // title thread, each frame there is a player
void PointerInMenu();              // title thread, each frame it takes the clicks: they are not the A button then
// what a match shows that gives keys another meaning: the power menu's upper or lower row, the taunt menu
enum class Showing { Nothing, UpperPowers, LowerPowers, Taunts };
void SetShowing(Showing what, bool finishing = false);  // title thread, each frame
Showing NowShowing();
bool Finishing();                  // a finishing move's buttons are up as well, whose first opens the power menu
// presses of what no pad button does, bits of 1 << Command, since the last call
enum Command { WeaponBack, WeaponOn, Weapon1, Weapon2, Weapon3, ScoresOn, ScoresOff, Dodge, Power1, Power6 = Power1 + 5 };
uint32_t TakeCommands();
int PressedKey();                  // a bindable key or button held now, 0 for none; the game sees none while asked

}  // namespace uc::keys
