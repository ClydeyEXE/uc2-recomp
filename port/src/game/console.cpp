// UC_CONSOLE: a file whose text is run as a console command each time it changes, for tests that change map in one run
#include <cstdio>
#include <cstdlib>
#include <string>

#include "game/recomp_menu.h"
#include "game/script.h"

void uc::ConsoleTick(X86Context& ctx) {
    static const char* path = std::getenv("UC_CONSOLE");
    if (!path) return;
    static int frame = 0;
    static std::string last;
    if (++frame % 60) return;
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return;
    char text[256]{};
    size_t n = std::fread(text, 1, sizeof(text) - 1, f);
    std::fclose(f);
    std::string command(text, n);
    if (command == last || command.empty()) return;
    last = command;
    LOGI("uc: console: %s", command.c_str());
    while (!command.empty() && command.back() == ' ') command.pop_back();
    if (command.starts_with("open "))  // the console's own open is not in this build
        uc::ue::Invoke(ctx, uc::ue::LocalPlayer(), "ClientTravel", {{"URL", command.substr(5)}});
    else if (command == "ammo")
        for (const char* kind : {"EnergyAmmo", "ExplosiveAmmo"}) {
            uint32_t pawn = uc::ue::Get<uint32_t>(uc::ue::LocalPlayer(), "Pawn");
            uc::ue::Set(pawn, (std::string(kind) + "Amount").c_str(), uc::ue::Get<float>(pawn, (std::string("Max") + kind).c_str()));
        }
    else
        uc::ue::Invoke(ctx, uc::ue::LocalPlayer(), "ConsoleCommand", {{"Command", command}});
}
