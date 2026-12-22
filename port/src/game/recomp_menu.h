#pragma once
struct X86Context;
namespace uc {
void MenuTick(X86Context& ctx);  // the title's thread, each frame
void ConsoleTick(X86Context& ctx);
}
