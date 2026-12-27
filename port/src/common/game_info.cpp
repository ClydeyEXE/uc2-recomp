#include <algorithm>
#include <cstdio>
#include <cstdlib>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <toml++/toml.hpp>

#include "app/app.h"
#include "common/language.h"
#include "common/launch.h"
#include "common/mouse_keyboard.h"
#include "common/options.h"
#include "common/prompts.h"
#include "core/input.h"
#include "game/movies.h"
#include "version.h"

// UC_PAD: a file with the buttons in hex (the pad's own bits, face buttons A B X Y from 0x100), then optionally the
// sticks' lx ly rx ry; UC_PAD2 one for a second player
static void ScriptedPad(int port, input::Pad& pad) {
    static const char* paths[] = {std::getenv("UC_PAD"), std::getenv("UC_PAD2")};
    if (port > 1 || (port == 1 && !paths[1])) return;
    const char* path = paths[port];
    if (!path) {
        pad.connected = true;  // the keyboard's
        uc::keys::Join(pad);
        return;
    }
    static ULONGLONG reads[2] = {};
    static unsigned helds[2] = {};
    static int sticks[2][4] = {};
    ULONGLONG& read = reads[port];
    unsigned& held = helds[port];
    int(&stick)[4] = sticks[port];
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
    unsigned buttons = held | (map && port == 0 ? *map : 0);
    pad = {};
    pad.connected = true;
    pad.buttons = uint16_t(buttons & 0xFF);
    pad.lx = int16_t(stick[0]);
    pad.ly = int16_t(stick[1]);
    pad.rx = int16_t(stick[2]);
    pad.ry = int16_t(stick[3]);
    for (int i = 0; i < 8; i++) pad.analog[i] = buttons >> (8 + i) & 1 ? 255 : 0;
    static const bool keys = std::getenv("UC_KEYS_ANY") != nullptr;
    if (keys && port == 0) uc::keys::Join(pad);
}

namespace uc {

Options& Opt() {
    static Options o;
    return o;
}

namespace {

void Load(const void* table) {
    const toml::table& t = *static_cast<const toml::table*>(table);
    Options& o = Opt();
    o.monitor = t["monitor"].value_or(o.monitor);
    o.mouse_sensitivity = float(std::clamp(t["mouse_sensitivity"].value_or(double(o.mouse_sensitivity)), 0.1, 10.0));
    if (const toml::table* keys = t["keys"].as_table())
        for (auto&& [id, value] : *keys)
            if (auto v = value.value<std::string>()) o.keys[std::string(id.str())] = *v;
}

void Save(void* table) {
    toml::table& t = *static_cast<toml::table*>(table);
    const Options& o = Opt();
    t.insert_or_assign("monitor", o.monitor);
    t.insert_or_assign("mouse_sensitivity", double(o.mouse_sensitivity));
    toml::table keys;
    for (const auto& [id, value] : o.keys) keys.insert(id, value);
    t.insert_or_assign("keys", keys);
}

// after the settings load, before the window
void Init() {
    app::Settings& s = app::Get();
    s.hdr_output = false;
    keys::LoadBindings();
}

// what a settings file without them means, one RecompLauncher made included
void Defaults() {
    app::Settings& s = app::Get();
    s.renderer = app::Renderer::D3D11;
    s.fps_cap = app::kFpsCapRefresh;
    s.vsync = false;
    s.custom_textures = false;
}

constexpr uint32_t kApplyDisplay = WM_APP + 1;  // the host's, main.cpp

bool Message(void* hwnd, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result) {
    if (msg == WM_CREATE || msg == kApplyDisplay) MoveToMonitor(hwnd);
    // F11 or Alt+Enter: a window, or the whole screen as it was before
    static app::DisplayMode whole = app::DisplayMode::Borderless;
    bool first = !(lp & 0x40000000);
    if (first && ((msg == WM_KEYDOWN && wp == VK_F11) || (msg == WM_SYSKEYDOWN && wp == VK_RETURN)) && !keys::Capturing()) {
        app::DisplayMode& mode = app::Get().display_mode;
        if (mode != app::DisplayMode::Windowed) whole = mode;
        mode = mode == app::DisplayMode::Windowed ? whole : app::DisplayMode::Windowed;
        app::Save();
        app::ApplyDisplay();
        *result = 0;
        return true;
    }
    return keys::Message(hwnd, msg, wp, lp, result);
}

void Rumble(int port, uint16_t& left, uint16_t& right) {
    if (!Opt().vibration || (port == 0 && keys::KeyboardActive())) left = right = 0;
}

}  // namespace
}  // namespace uc

const app::GameInfo app::kGame = {
    .title = L"Unreal Championship 2: The Liandri Conflict",
    .short_title = L"Unreal Championship 2",
    .name = L"UC2Recomp",
    .log = "game",
    .settings = "settings.toml",
    .splash = L"splash",
    .missing = L"Put the game in the assets folder.",
    .images = {{"default.xbe", "ucc2_recomp"}},
    .options = {{"language", nullptr, &uc::Opt().language},
                {"aspect_ratio", nullptr, &uc::Opt().aspect},
                {"field_of_view", nullptr, &uc::Opt().fov},
                {"anti_aliasing", nullptr, &uc::Opt().msaa},
                {"brightness", nullptr, &uc::Opt().brightness},
                {"colour_blind", nullptr, &uc::Opt().colour_blind},
                {"fps_counter", &uc::Opt().fps_counter, nullptr},
                {"skip_intros", &uc::Opt().skip_intros, nullptr},
                {"menu_animations", nullptr, &uc::Opt().menu_animations},
                {"invert_mouse", &uc::Opt().invert_mouse, nullptr},
                {"double_tap_dodge", &uc::Opt().double_tap_dodge, nullptr},
                {"vibration", &uc::Opt().vibration, nullptr}},
    .load = uc::Load,
    .save = uc::Save,
    .init = uc::Init,
    .loaded = nullptr,
    .window = uc::keys::Start,
    .message = uc::Message,
    .ui = uc::DrawUi,
    .pad = ScriptedPad,
    .rumble = uc::Rumble,
    .frame_aspect = [] { return uc::MoviePlaying() ? 4.0f / 3 : uc::Aspect(); },
    .frame_colour = uc::FrameColour,
    .samples = [] { return uc::Opt().msaa; },
    .draw_aspect = uc::Aspect,
    .hrtf_index = 0x311D40,
    .hrtf_taps = 0x300780,
    .brightness = [] { return uc::Opt().brightness; },
    .picture_claim = uc::prompts::Claim,
    .picture_epoch = uc::prompts::Epoch,
    .picture = uc::prompts::Picture,
    .version = UCC2_VERSION,
    .data_dir = uc::DataDir,
    .find_game = uc::FindGame,
    .early = [] {
        uc::Defaults();
        uc::ImportSettings();
        uc::ImportSaves();
    },
    .language = uc::language::Console,
    .vertex_programs = {"XboxVertexShaders/VertexShaders.xvs"},
};
