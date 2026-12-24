#pragma once
struct X86Context;
namespace uc {
void MenuTick(X86Context& ctx, uint32_t viewport);  // the title's thread, each frame
void MenuMouse(X86Context& ctx, uint32_t viewport);  // menu_mouse.cpp, the same
void PlayKeys(X86Context& ctx, uint32_t viewport);  // play_keys.cpp, the same
void ConsoleTick(X86Context& ctx);
void ViewProbe(X86Context& ctx);  // view_probe.cpp, for tests
}
