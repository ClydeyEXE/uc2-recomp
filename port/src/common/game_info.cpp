#include <cstdio>
#include <cstdlib>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "app/app.h"
#include "core/input.h"

// UC_PAD: a file whose first word holds the buttons in hex (the pad's own bits, face buttons A B X Y from 0x100)
static void ScriptedPad(int port, input::Pad& pad) {
    static const char* path = std::getenv("UC_PAD");
    if (!path || port != 0) return;
    static ULONGLONG read = 0;
    static unsigned held = 0;
    if (GetTickCount64() - read > 30) {
        read = GetTickCount64();
        if (FILE* f = std::fopen(path, "r")) {
            unsigned v = 0;
            held = std::fscanf(f, "%x", &v) == 1 ? v : 0;
            std::fclose(f);
        }
    }
    // the latency test's buttons, read at every poll
    static volatile unsigned* map = [] {
        HANDLE m = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, "UC_PADMAP");
        return m ? static_cast<volatile unsigned*>(MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, 0)) : nullptr;
    }();
    unsigned buttons = held | (map ? *map : 0);
    pad = {};
    pad.connected = true;
    pad.buttons = uint16_t(buttons & 0xFF);
    for (int i = 0; i < 8; i++) pad.analog[i] = buttons >> (8 + i) & 1 ? 255 : 0;
}

const app::GameInfo app::kGame = {
    .title = L"UC2 A/B prototype",
    .short_title = L"UC2 A/B",
    .name = L"UC2AB",
    .log = "game",
    .settings = "settings.toml",
    .splash = L"splash",
    .missing = L"Put the game in the assets folder.",
    .images = {{"default.xbe", "Game"}},
    .options = {},
    .load = nullptr,
    .save = nullptr,
    .init = nullptr,
    .loaded = nullptr,
    .window = nullptr,
    .message = nullptr,
    .ui = nullptr,
    .pad = ScriptedPad,
    .rumble = nullptr,
};
