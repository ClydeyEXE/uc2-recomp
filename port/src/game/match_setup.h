#pragma once
// The pages that set a match up, with the mouse (match_setup.cpp)
#include <cstdint>
struct X86Context;
namespace uc::setup {
bool Is(uint32_t page);                     // one of them, with its Next button
void Tick(X86Context& ctx, uint32_t page);  // each frame: the button's name, and whether it shows
bool OnButton(uint32_t page, float x, float y);
void Light(uint32_t page, bool on);  // the pointer is on the button
void Next(X86Context& ctx, uint32_t page);
void Back(uint32_t page);  // before the page's own back
bool PicksOnClick(uint32_t page, uint32_t control);  // passing over it only shows it: a click chooses
// the pointer is on that list's entry, or on that portrait with -1, or on neither with no control: what it is on is
// lit and shown, and once it leaves, what was chosen is back
void Hover(X86Context& ctx, uint32_t page, uint32_t control, int entry);
// a click on a list's entry, or on a portrait with -1: chooses it and goes no further; a second one soon after goes on
void Pick(X86Context& ctx, uint32_t page, uint32_t control, int entry);
}  // namespace uc::setup
