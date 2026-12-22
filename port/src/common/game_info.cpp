#include <algorithm>
#include <cstdio>
#include <cstdlib>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "app/app.h"
#include "core/input.h"

// UC_PAD: a file with the buttons in hex (the pad's own bits, face buttons A B X Y from 0x100), then optionally the
// sticks' lx ly rx ry
static void ScriptedPad(int port, input::Pad& pad) {
    static const char* path = std::getenv("UC_PAD");
    if (!path || port != 0) return;
    static ULONGLONG read = 0;
    static unsigned held = 0;
    static int stick[4] = {};
    if (GetTickCount64() - read > 30) {
        read = GetTickCount64();
        if (FILE* f = std::fopen(path, "r")) {
            unsigned v = 0;
            int a[4] = {};
            held = std::fscanf(f, "%x %d %d %d %d", &v, &a[0], &a[1], &a[2], &a[3]) >= 1 ? v : 0;
            std::copy(a, a + 4, stick);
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
    pad.lx = int16_t(stick[0]);
    pad.ly = int16_t(stick[1]);
    pad.rx = int16_t(stick[2]);
    pad.ry = int16_t(stick[3]);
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
    .hrtf_index = 0x311D40,
    .hrtf_taps = 0x300780,
};
