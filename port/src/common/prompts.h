#pragma once
#include <cstdint>

#include "app/app.h"

// The game's button symbols are the letters of one font: with the keyboard and mouse in use its texture is drawn as a
// picture of our own, with the keys that do the same (game/prompts.cpp); so are the scoreboard's two buttons. With a controller it is the
// game's own, but for LB and RB where the console had a white and a black button
namespace uc::prompts {
void Tick();  // title thread, each frame
uint32_t Claim(uint32_t format, uint32_t w, uint32_t h, const uint8_t* bytes);  // the renderer's three, app::GameInfo
uint32_t Epoch();
const app::Picture* Picture(uint32_t id, uint32_t* version);
}  // namespace uc::prompts
