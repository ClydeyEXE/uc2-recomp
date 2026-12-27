#include "common/settings_list.h"

#include <algorithm>
#include <cmath>

#include "common/language.h"
#include "common/mouse_keyboard.h"
#include "common/options.h"
#include "gpu/reflex.h"

namespace uc::settings {

namespace {

using Values = std::vector<std::string>;
bool g_window_changed = false;

std::string Upper(std::string s) {
    for (char& c : s) c = char(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

template <class T>
int IndexOf(const std::vector<T>& list, const T& value, int none = 0) {
    auto it = std::find(list.begin(), list.end(), value);
    return it == list.end() ? none : int(it - list.begin());
}

// a row that steps through numbers, each with its name
Row Numbers(const char* name, const char* hint, uint32_t* value, std::vector<std::pair<uint32_t, std::string>> list,
            int original) {
    // a value set by hand in the settings file keeps its place at the end
    if (std::none_of(list.begin(), list.end(), [&](auto& v) { return v.first == *value; }))
        list.push_back({*value, std::to_string(*value)});
    Row r{.name = name, .hint = hint, .original = original};
    r.values = [list] {
        Values v;
        for (auto& [n, text] : list) v.push_back(text);
        return v;
    };
    r.get = [list, value] {
        for (size_t i = 0; i < list.size(); i++)
            if (list[i].first == *value) return int(i);
        return 0;
    };
    r.set = [list, value](int i) { *value = list[size_t(i)].first; };
    return r;
}

Row Switch(const char* name, const char* hint, bool* value, bool original) {
    return {.name = name,
            .hint = hint,
            .values = [] { return Values{"OFF", "ON"}; },
            .get = [value] { return int(*value); },
            .set = [value](int i) { *value = i != 0; },
            .original = original};
}

std::vector<app::Mode> Modes() {
    std::vector<app::Mode> list = Resolutions();
    list.insert(list.begin(), {0, 0});  // the desktop's
    const app::Settings& s = app::Get();
    if (std::none_of(list.begin(), list.end(), [&](app::Mode m) { return m.width == s.width && m.height == s.height; }))
        list.push_back({s.width, s.height});
    return list;
}

std::vector<Row> DisplayRows() {
    app::Settings& s = app::Get();
    std::vector<Row> rows;
    std::vector<Display> displays = Displays();
    Row monitor{.name = "MONITOR", .hint = "THE MONITOR THE GAME IS SHOWN ON"};
    monitor.values = [displays] {
        Values v;
        for (const Display& d : displays) v.push_back(d.name);
        return v;
    };
    auto main = [displays] {
        for (size_t i = 0; i < displays.size(); i++)
            if (displays[i].primary) return int(i);
        return 0;
    };
    monitor.original = main();
    monitor.get = [displays, main] {
        for (size_t i = 0; i < displays.size(); i++)
            if (displays[i].device == Opt().monitor) return int(i);
        return main();
    };
    monitor.set = [displays](int i) {
        const Display& d = displays[size_t(i)];
        Opt().monitor = d.primary ? "" : d.device;
        g_window_changed = true;
    };
    if (!displays.empty()) rows.push_back(monitor);

    rows.push_back({.name = "DISPLAY MODE",
                    .hint = "TAKES EFFECT WHEN YOU GO BACK",
                    .values = [] { return Values{"FULLSCREEN", "BORDERLESS", "WINDOWED"}; },
                    .get = [&s] { return int(s.display_mode); },
                    .set =
                        [&s](int i) {
                            s.display_mode = app::DisplayMode(i);
                            g_window_changed = true;
                        },
                    .original = int(app::DisplayMode::Borderless)});

    std::vector<app::Mode> modes = Modes();
    rows.push_back({.name = "RESOLUTION",
                    .hint = "TAKES EFFECT WHEN YOU GO BACK",
                    .values =
                        [modes] {
                            Values v;
                            for (app::Mode m : modes)
                                v.push_back(m.width ? std::to_string(m.width) + " X " + std::to_string(m.height)
                                                    : "DESKTOP");
                            return v;
                        },
                    .get =
                        [modes, &s] {
                            for (size_t i = 0; i < modes.size(); i++)
                                if (modes[i].width == s.width && modes[i].height == s.height) return int(i);
                            return 0;
                        },
                    .set =
                        [modes, &s](int i) {
                            s.width = modes[size_t(i)].width;
                            s.height = modes[size_t(i)].height;
                            g_window_changed = true;
                        }});
    rows.push_back(Numbers("ASPECT RATIO", "AUTO FOLLOWS THE SHAPE OF THE SCREEN", &Opt().aspect,
                           {{kAspectAuto, "AUTO"}, {kAspect4x3, "4:3"}, {kAspect16x9, "16:9"}, {kAspect21x9, "21:9"}}, 0));
    rows.push_back(Switch("VERTICAL SYNC", "OFF FOR G-SYNC, FREESYNC AND THE LOWEST DELAY", &s.vsync, false));
    if (gpu::reflex::Available())
        rows.push_back(Numbers("NVIDIA REFLEX", "SHORTENS THE DELAY FROM INPUT TO PICTURE", &s.reflex,
                               {{0, "OFF"}, {1, "ON"}, {2, "ON + BOOST"}}, 0));
    rows.push_back(Numbers("FRAME LIMIT", "MATCH MONITOR KEEPS TO ITS REFRESH RATE", &s.fps_cap,
                           {{0, "OFF"},
                            {30, "30"},
                            {60, "60"},
                            {120, "120"},
                            {144, "144"},
                            {165, "165"},
                            {240, "240"},
                            {app::kFpsCapRefresh, "MATCH MONITOR"}},
                           7));
    rows.push_back(Switch("FPS COUNTER", "FRAMES A SECOND IN THE CORNER", &Opt().fps_counter, false));
    return rows;
}

struct Preset {
    uint32_t percent, fov, msaa, aniso;
    bool operator==(const Preset&) const = default;
};
constexpr Preset kPresets[] = {{100, 0, 0, 0}, {100, 0, 8, 16}};  // original, enhanced
Preset Current() { return {app::Get().render_percent, Opt().fov, Opt().msaa, app::Get().aniso}; }

std::vector<Row> GraphicsRows() {
    app::Settings& s = app::Get();
    std::vector<Row> rows;
    rows.push_back({.name = "PRESET",
                    .hint = "THE ORIGINAL LOOK OR A CLEANER ONE",
                    .values = [] { return Values{"ORIGINAL", "ENHANCED", "CUSTOM"}; },
                    .get =
                        [] {
                            Preset now = Current();
                            return now == kPresets[0] ? 0 : now == kPresets[1] ? 1 : 2;
                        },
                    .set =
                        [&s](int i) {
                            if (i > 1) return;
                            const Preset& p = kPresets[i];
                            s.render_percent = p.percent, Opt().fov = p.fov, Opt().msaa = p.msaa, s.aniso = p.aniso;
                        }});
    rows.push_back(Numbers("RENDER RESOLUTION", "LOWER IS FASTER, HIGHER IS SHARPER",
                           &s.render_percent,
                           {{50, "50%"}, {75, "75%"}, {100, "100%"}, {125, "125%"}, {150, "150%"}, {200, "200%"}}, 2));
    std::vector<std::pair<uint32_t, std::string>> levels;
    for (uint32_t b = 50; b <= 150; b += 5) levels.push_back({b, b == 100 ? "ORIGINAL" : std::to_string(b) + "%"});
    rows.push_back(Numbers(kBrightness, "ADJUST UNTIL THE LEFT SYMBOL IS BARELY VISIBLE", &Opt().brightness, levels, 10));
    std::vector<std::pair<uint32_t, std::string>> fov{{0, "ORIGINAL"}};
    for (uint32_t f = 95; f <= 120; f += 5) fov.push_back({f, std::to_string(f)});
    rows.push_back(Numbers("FIELD OF VIEW", "HOW MUCH OF THE ARENA IS IN VIEW", &Opt().fov, fov, 0));
    rows.push_back(Numbers("ANTI-ALIASING", "SMOOTHS JAGGED EDGES", &Opt().msaa,
                           {{0, "OFF"}, {2, "2X"}, {4, "4X"}, {8, "8X"}}, 0));
    rows.push_back(Numbers("TEXTURE FILTERING", "KEEPS FLOORS AND WALLS SHARP INTO THE DISTANCE", &s.aniso,
                           {{0, "ORIGINAL"}, {2, "2X"}, {4, "4X"}, {8, "8X"}, {16, "16X"}}, 0));
    rows.push_back(Numbers("COLOR BLIND MODE", "MAKES COLORS EASIER TO TELL APART", &Opt().colour_blind,
                           {{0, "OFF"}, {1, "PROTANOPIA"}, {2, "DEUTERANOPIA"}, {3, "TRITANOPIA"}}, 0));
    return rows;
}

std::vector<Row> ControlRows() {
    std::vector<Row> rows;
    static constexpr int kSteps = 60;  // of 0.05 from 0.05
    rows.push_back({.name = "MOUSE SENSITIVITY",
                    .hint = "HOW FAR THE VIEW TURNS WITH THE MOUSE",
                    .values =
                        [] {
                            Values v;
                            for (int i = 1; i <= kSteps; i++) {
                                char text[16];
                                snprintf(text, sizeof(text), "%.2f", i * 0.05);
                                v.push_back(text);
                            }
                            return v;
                        },
                    .get =
                        [] { return std::clamp(int(std::lround(Opt().mouse_sensitivity / 0.05f)), 1, kSteps) - 1; },
                    .set = [](int i) { Opt().mouse_sensitivity = float(i + 1) * 0.05f; },
                    .original = 19});
    rows.push_back(Switch("INVERT MOUSE", "PUSHING THE MOUSE AWAY LOOKS DOWN", &Opt().invert_mouse, false));
    rows.push_back(Switch("DOUBLE TAP DODGE", "A MOVEMENT KEY PRESSED TWICE DODGES THAT WAY", &Opt().double_tap_dodge, true));
    rows.push_back(Switch("VIBRATION", "THE CONTROLLER'S RUMBLE", &Opt().vibration, true));
    rows.push_back({.name = "MOVEMENT KEYS", .hint = "KEYS FOR MOVING, JUMPING AND THE VIEW", .opens = Page::MoveKeys});
    rows.push_back({.name = "COMBAT KEYS", .hint = "KEYS FOR ATTACKS, POWERS AND TAUNTS", .opens = Page::CombatKeys});
    rows.push_back({.name = "WEAPON KEYS", .hint = "KEYS FOR CHANGING WEAPONS", .opens = Page::WeaponKeys});
    rows.push_back({.name = "OTHER KEYS", .hint = "KEYS FOR MENUS, SCORES AND THE D-PAD", .opens = Page::OtherKeys});
    return rows;
}

std::vector<Row> KeyRows(std::initializer_list<const char*> ids) {
    size_t n;
    const keys::Action* actions = keys::Actions(&n);
    static std::vector<std::string> names = [&] {
        std::vector<std::string> v;
        for (size_t i = 0; i < n; i++) v.push_back(Upper(actions[i].label));
        return v;
    }();
    std::vector<Row> rows;
    for (const char* id : ids)
        for (size_t i = 0; i < n; i++)
            if (!std::strcmp(actions[i].id, id))
                rows.push_back({.name = names[i].c_str(),
                                .hint = "SELECT, THEN PRESS THE NEW KEY OR MOUSE BUTTON",
                                .values =
                                    [i] {
                                        std::string list = Upper(keys::Binding(i));
                                        for (const char* wheel : {"WHEEL UP,WHEEL DOWN", "WHEEL DOWN,WHEEL UP"})
                                            if (size_t at = list.find(wheel); at != list.npos)
                                                list.replace(at, 19, "WHEEL");
                                        for (size_t at; (at = list.find(',')) != list.npos;) list.replace(at, 1, "/");
                                        if (size_t at = list.find("WHEEL DOWN"); at != list.npos) list.replace(at, 10, "WHEEL DN");
                                        if (list.empty()) list = "NONE";
                                        std::string named;
                                        for (size_t at = 0; at <= list.size();) {
                                            size_t end = std::min(list.find('/', at), list.size());
                                            named += (at ? "/" : "") + language::Text(list.substr(at, end - at));
                                            at = end + 1;
                                        }
                                        return Values{named};
                                    },
                                .get = [] { return 0; },
                                .set = [](int) {},
                                .key = int(i)});
    return rows;
}

}  // namespace

const char* Title(Page page) {
    switch (page) {
        case Page::Display: return "DISPLAY";
        case Page::Graphics: return "GRAPHICS";
        case Page::Controls: return "CONTROLS";
        case Page::Game: return "GAME";
        case Page::MoveKeys: return "MOVEMENT KEYS";
        case Page::CombatKeys: return "COMBAT KEYS";
        case Page::WeaponKeys: return "WEAPON KEYS";
        case Page::OtherKeys: return "OTHER KEYS";
        default: return "";
    }
}

std::vector<Row> Rows(Page page) {
    std::lock_guard lock(app::UiLock());
    switch (page) {
        case Page::Hub: {
            static const std::string version =
                language::Text("HOW THE GAME STARTS. VERSION") + " " + Upper(app::kGame.version);
            return {{.name = "DISPLAY", .hint = "MONITOR, RESOLUTION AND FRAME RATE", .opens = Page::Display},
                    {.name = "GRAPHICS", .hint = "PICTURE QUALITY AND FIELD OF VIEW", .opens = Page::Graphics},
                    {.name = "CONTROLS", .hint = "MOUSE, KEYS AND VIBRATION", .opens = Page::Controls},
                    {.name = "GAME", .hint = version.c_str(), .opens = Page::Game}};
        }
        case Page::Display: return DisplayRows();
        case Page::Graphics: return GraphicsRows();
        case Page::Controls: return ControlRows();
        case Page::Game:
            return {Switch("SKIP INTROS", "START AT THE TITLE SCREEN", &Opt().skip_intros, false),
                    Numbers("MENU ANIMATIONS", "HOW FAST THE MENUS SLIDE AND FADE", &Opt().menu_animations,
                            {{0, "NORMAL"}, {1, "FAST"}, {2, "OFF"}}, 0),
                    // each by its own name, for a player who can't read the one in use
                    Numbers("LANGUAGE", "TEXT AND SPEECH, FROM THE NEXT START OF THE GAME", &Opt().language,
                            {{language::kAuto, "AUTO"},
                             {language::kEnglish, "ENGLISH"},
                             {language::kGerman, "DEUTSCH"},
                             {language::kFrench, "FRANÇAIS"},
                             {language::kItalian, "ITALIANO"},
                             {language::kSpanish, "ESPAÑOL"}},
                            0)};
        case Page::MoveKeys:
            return KeyRows({"move_forward", "move_back", "strafe_left", "strafe_right", "jump", "camera"});
        case Page::CombatKeys: return KeyRows({"fire", "alt_fire", "melee", "combo", "lock_on", "taunt"});
        case Page::WeaponKeys:
            return KeyRows({"next_weapon", "weapon_1", "weapon_2", "weapon_3", "weapon_back", "weapon_on"});
        case Page::OtherKeys:
            return KeyRows({"scores", "pause", "dpad_up", "dpad_down", "dpad_left", "dpad_right"});
        default: return {};
    }
}

void Closed(Page) {
    app::Save();
    if (g_window_changed) app::ApplyDisplay();
    g_window_changed = false;
}

}  // namespace uc::settings
