// The keyboard and mouse as the controller on port 0.
// Adapted from BLACK-XBERecomp's src/common/mouse_keyboard.cpp, copyright (c) 2026 TGP482, MIT License
// (port/THIRD_PARTY.txt)
#include "common/mouse_keyboard.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <mutex>
#include <vector>

#include <imgui.h>

#include "common/options.h"
#include "game/movies.h"

namespace uc::keys {

namespace {

HWND g_hwnd = nullptr;
std::atomic<int> g_dx{0}, g_dy{0};
std::atomic<bool> g_keyboard{true}, g_settle{false};
std::atomic<uint64_t> g_capture_ms{0};  // PressedKey was asked
std::atomic<uint64_t> g_wheel_ms[2] = {};
constexpr uint64_t kTapMs = 80, kCaptureMs = 250, kDoubleTapMs = 250;
constexpr int kWheelUp = 0x0E, kWheelDown = 0x0F;  // codes Windows leaves unassigned: a notch is a tap
constexpr int kStickMax = 32767;
constexpr UINT_PTR kCursorTimer = 0x5543;
std::atomic<int> g_clicks{0};
std::atomic<bool> g_moved{false};
std::atomic<uint64_t> g_taken_ms{0};      // PointerInMenu
std::atomic<uint64_t> g_asked_ms{0};      // PointerAsked
std::atomic<uint64_t> g_press_ms[14] = {};  // Press, by button
std::atomic<uint32_t> g_revision{1};
std::atomic<uint32_t> g_commands{0};
std::atomic<Showing> g_showing{Showing::Nothing};
std::atomic<bool> g_finishing{false};

// what an action presses: 0-7 analog A B X Y black white LT RT, 8-15 the buttons bits (dpad up down left right, start,
// back, left thumb, right thumb), 16-19 the move keys, from kFirstCommand a Command
struct Target {
    Action action;
    int button;
};
constexpr int kStart = 12, kBack = 13, kFirstMove = 16, kFirstCommand = 20;
constexpr Target kActions[] = {
    {{"move_forward", "Move Forward", "W"}, 16},
    {{"move_back", "Move Back", "S"}, 17},
    {{"strafe_left", "Strafe Left", "A"}, 18},
    {{"strafe_right", "Strafe Right", "D"}, 19},
    {{"jump", "Jump", "Space"}, 0},
    {{"fire", "Fire", "LMB"}, 7},
    {{"alt_fire", "Alt / Shield", "RMB"}, 6},
    {{"next_weapon", "Change / Finish", "E"}, 3},
    {{"weapon_back", "Previous", "Wheel Up"}, kFirstCommand + WeaponBack},
    {{"weapon_on", "Next", "Wheel Down"}, kFirstCommand + WeaponOn},
    {{"weapon_1", "Pistols", "1"}, kFirstCommand + Weapon1},
    {{"weapon_2", "Energy", "2"}, kFirstCommand + Weapon2},
    {{"weapon_3", "Explosive", "3"}, kFirstCommand + Weapon3},
    {{"melee", "Melee Attack", "Q,Mouse4"}, 1},
    {{"combo", "Power Menu", "F,Mouse5"}, 2},
    {{"lock_on", "Lock On", "MMB,Shift"}, 15},
    {{"camera", "Change View", "V"}, 4},
    {{"taunt", "Taunt Menu", "T"}, 5},
    {{"scores", "Scoreboard", "Tab"}, kBack},
    {{"pause", "Pause Menu", "Escape"}, kStart},
    {{"dpad_up", "D-Pad Up", "Up"}, 8},
    {{"dpad_down", "D-Pad Down", "Down"}, 9},
    {{"dpad_left", "D-Pad Left", "Left"}, 10},
    {{"dpad_right", "D-Pad Right", "Right"}, 11},
};
constexpr size_t kCount = std::size(kActions);

struct Name {
    int vk;
    const char* name;
};
constexpr Name kNames[] = {
    {VK_LBUTTON, "LMB"}, {VK_RBUTTON, "RMB"}, {VK_MBUTTON, "MMB"}, {VK_XBUTTON1, "Mouse4"}, {VK_XBUTTON2, "Mouse5"},
    {kWheelUp, "Wheel Up"}, {kWheelDown, "Wheel Down"},
    {VK_SPACE, "Space"}, {VK_RETURN, "Enter"}, {VK_ESCAPE, "Escape"}, {VK_BACK, "Backspace"}, {VK_TAB, "Tab"},
    {VK_SHIFT, "Shift"}, {VK_CONTROL, "Ctrl"}, {VK_MENU, "Alt"}, {VK_CAPITAL, "CapsLock"},
    {VK_UP, "Up"}, {VK_DOWN, "Down"}, {VK_LEFT, "Left"}, {VK_RIGHT, "Right"},
    {VK_INSERT, "Insert"}, {VK_DELETE, "Delete"}, {VK_HOME, "Home"}, {VK_END, "End"},
    {VK_PRIOR, "PageUp"}, {VK_NEXT, "PageDown"},
    {'A', "A"}, {'B', "B"}, {'C', "C"}, {'D', "D"}, {'E', "E"}, {'F', "F"}, {'G', "G"}, {'H', "H"}, {'I', "I"},
    {'J', "J"}, {'K', "K"}, {'L', "L"}, {'M', "M"}, {'N', "N"}, {'O', "O"}, {'P', "P"}, {'Q', "Q"}, {'R', "R"},
    {'S', "S"}, {'T', "T"}, {'U', "U"}, {'V', "V"}, {'W', "W"}, {'X', "X"}, {'Y', "Y"}, {'Z', "Z"},
    {'0', "0"}, {'1', "1"}, {'2', "2"}, {'3', "3"}, {'4', "4"}, {'5', "5"}, {'6', "6"}, {'7', "7"}, {'8', "8"},
    {'9', "9"},
    {VK_F1, "F1"}, {VK_F2, "F2"}, {VK_F4, "F4"}, {VK_F5, "F5"}, {VK_F6, "F6"}, {VK_F7, "F7"},
    {VK_F8, "F8"}, {VK_F9, "F9"}, {VK_F10, "F10"}, {VK_F11, "F11"}, {VK_F12, "F12"},
    {VK_NUMPAD0, "Numpad0"}, {VK_NUMPAD1, "Numpad1"}, {VK_NUMPAD2, "Numpad2"}, {VK_NUMPAD3, "Numpad3"},
    {VK_NUMPAD4, "Numpad4"}, {VK_NUMPAD5, "Numpad5"}, {VK_NUMPAD6, "Numpad6"}, {VK_NUMPAD7, "Numpad7"},
    {VK_NUMPAD8, "Numpad8"}, {VK_NUMPAD9, "Numpad9"}, {VK_ADD, "NumpadPlus"}, {VK_SUBTRACT, "NumpadMinus"},
    {VK_MULTIPLY, "NumpadStar"}, {VK_DIVIDE, "NumpadSlash"}, {VK_DECIMAL, "NumpadPeriod"},
    {VK_OEM_3, "Backtick"}, {VK_OEM_MINUS, "Minus"}, {VK_OEM_PLUS, "Equals"}, {VK_OEM_4, "LBracket"},
    {VK_OEM_6, "RBracket"}, {VK_OEM_5, "Backslash"}, {VK_OEM_1, "Semicolon"}, {VK_OEM_7, "Quote"},
    {VK_OEM_COMMA, "Comma"}, {VK_OEM_PERIOD, "Period"}, {VK_OEM_2, "Slash"},
};

// US scan codes of the keys that move with the layout: a bind names the US key at that position
constexpr char kRow1[] = "1234567890", kRow2[] = "QWERTYUIOP", kRow3[] = "ASDFGHJKL", kRow4[] = "ZXCVBNM";
UINT ScanOf(int vk) {
    auto in = [vk](const char* row, UINT first) {
        const char* at = vk > 0 && vk < 128 ? std::strchr(row, vk) : nullptr;
        return at ? first + UINT(at - row) : 0;
    };
    if (UINT s = in(kRow1, 0x02)) return s;
    if (UINT s = in(kRow2, 0x10)) return s;
    if (UINT s = in(kRow3, 0x1E)) return s;
    return in(kRow4, 0x2C);
}

using Binds = std::array<std::vector<int>, kCount>;
std::mutex g_lock;
Binds g_binds;

int Vk(const std::string& name) {
    for (const Name& n : kNames)
        if (_stricmp(n.name, name.c_str()) == 0) return n.vk;
    return 0;
}
const char* NameOf(int vk) {
    for (const Name& n : kNames)
        if (n.vk == vk) return n.name;
    return "";
}
std::vector<int> Parse(const std::string& list) {
    std::vector<int> out;
    for (size_t start = 0; start <= list.size();) {
        size_t comma = std::min(list.find(',', start), list.size());
        if (int vk = Vk(list.substr(start, comma - start))) out.push_back(vk);
        start = comma + 1;
    }
    return out;
}
std::string Join(const std::vector<int>& vks) {
    std::string s;
    for (int vk : vks) s += (s.empty() ? "" : ",") + std::string(NameOf(vk));
    return s;
}

// a scripted run's window is behind others: it takes the keys there too
bool Active() {
    static const bool any = std::getenv("UC_KEYS_ANY") != nullptr;
    return g_hwnd && (any || GetForegroundWindow() == g_hwnd);
}
// a scripted run's keys: a file with the names of those held, comma separated
const char* ScriptedKeys() {
    static const char* path = std::getenv("UC_KEYS");
    return path && *path ? path : nullptr;
}
bool ScriptedKey(int vk) {
    const char* path = ScriptedKeys();
    static std::mutex lock;
    static std::vector<int> held;
    static uint64_t read = 0;
    std::lock_guard guard(lock);
    if (uint64_t now = GetTickCount64(); now - read > 10) {
        read = now;
        char text[128] = {};
        if (FILE* f = std::fopen(path, "r")) {
            if (!std::fgets(text, sizeof(text), f)) text[0] = 0;
            std::fclose(f);
        }
        held = Parse(text);
    }
    return std::find(held.begin(), held.end(), vk) != held.end();
}
bool Down(int vk) {
    if (ScriptedKeys()) return ScriptedKey(vk);  // the real ones are someone at work beside it
    if (vk == kWheelUp || vk == kWheelDown) return GetTickCount64() - g_wheel_ms[vk == kWheelDown] < kTapMs;
    if (UINT scan = ScanOf(vk)) {
        UINT live = MapVirtualKeyExW(scan, MAPVK_VSC_TO_VK_EX, GetKeyboardLayout(GetWindowThreadProcessId(g_hwnd, nullptr)));
        if (live) vk = int(live);
    }
    return GetAsyncKeyState(vk) < 0;
}

void Clip(bool on) {
    static bool clipped = false;
    if (!on) {
        if (clipped) ClipCursor(nullptr);
        clipped = false;
        return;
    }
    RECT r, now;
    GetClientRect(g_hwnd, &r);
    MapWindowPoints(g_hwnd, nullptr, reinterpret_cast<POINT*>(&r), 2);
    if (!GetClipCursor(&now) || !EqualRect(&r, &now)) ClipCursor(&r);
    clipped = true;
}

// an arrow in the menus while the mouse is in use, else none: the game draws no pointer of its own
void ShowPointer() { SetCursor(MenuShown() && g_keyboard ? LoadCursorW(nullptr, IDC_ARROW) : nullptr); }

// a scripted run's pointer: a file with its place in the window, 0 to 1 each way, and the clicks so far
bool Scripted(float& x, float& y, int& clicks) {
    static const char* path = std::getenv("UC_POINTER");
    if (!path || !*path) return false;
    static float at[2] = {-1, -1};
    static int n = 0;
    if (FILE* f = std::fopen(path, "r")) {
        float a, b;
        int c;
        if (std::fscanf(f, "%f %f %d", &a, &b, &c) == 3) at[0] = a, at[1] = b, n = c;
        std::fclose(f);
    }
    x = at[0], y = at[1], clicks = n;
    return true;
}

void OnRawInput(HRAWINPUT input) {
    RAWINPUT ri;
    UINT size = sizeof(ri);
    if (GetRawInputData(input, RID_INPUT, &ri, &size, sizeof(RAWINPUTHEADER)) == UINT(-1)) return;
    if (ri.header.dwType != RIM_TYPEMOUSE || !Active()) return;
    const RAWMOUSE& m = ri.data.mouse;
    if (m.usButtonFlags & RI_MOUSE_WHEEL) g_wheel_ms[SHORT(m.usButtonData) < 0] = GetTickCount64();
    if (m.lLastX || m.lLastY || m.usButtonFlags) g_keyboard = true;
    if (m.lLastX || m.lLastY) g_moved = true;
    if (m.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN) g_clicks++;
    Clip(!MenuShown());
    if (m.usFlags & MOUSE_MOVE_ABSOLUTE) return;
    g_dx += m.lLastX;
    g_dy += m.lLastY;
}

}  // namespace

void Start(void* hwnd) {
    g_hwnd = static_cast<HWND>(hwnd);
    RAWINPUTDEVICE mouse{1, 2, 0, g_hwnd};  // generic desktop page, mouse usage
    RegisterRawInputDevices(&mouse, 1, sizeof(mouse));
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;  // it would put the arrow back over the game
    SetTimer(g_hwnd, kCursorTimer, 100, nullptr);  // a menu opens and closes under a mouse that lies still
}

bool Message(void*, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result) {
    switch (msg) {
        case WM_INPUT: OnRawInput(reinterpret_cast<HRAWINPUT>(lp)); break;
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) {
                Clip(false);
                g_settle = true;
            }
            break;
        case WM_SYSCOMMAND:  // a bound Alt must not open the window menu
            if ((wp & 0xFFF0) == SC_KEYMENU) {
                *result = 0;
                return true;
            }
            break;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) {
                ShowPointer();
                *result = TRUE;
                return true;
            }
            break;
        case WM_TIMER:
            if (wp != kCursorTimer) break;
            if (POINT at; GetCursorPos(&at) && WindowFromPoint(at) == g_hwnd) {
                RECT r;
                GetClientRect(g_hwnd, &r);
                ScreenToClient(g_hwnd, &at);
                if (PtInRect(&r, at)) ShowPointer();
            }
            if (Active() && MenuShown()) Clip(false);
            *result = 0;
            return true;
    }
    return false;
}

void Join(input::Pad& p) {
    auto pushed = [](int16_t v) { return v > 16000 || v < -16000; };
    bool pad_used = p.buttons || pushed(p.lx) || pushed(p.ly) || pushed(p.rx) || pushed(p.ry) ||
                    std::any_of(std::begin(p.analog), std::end(p.analog), [](uint8_t a) { return a > 0x20; });
    static const bool pinned = std::getenv("UC_KEYS_PIN") != nullptr;  // a scripted pad stands in for the keys
    if (pad_used && !pinned) g_keyboard = false;
    if (!Active() || Capturing()) {
        g_settle = true;
        return;
    }
    Binds binds;
    {
        std::lock_guard lock(g_lock);
        binds = g_binds;
    }
    // keys held from before the game had the input wait for release
    if (g_settle) {
        for (auto& b : binds)
            if (std::any_of(b.begin(), b.end(), Down)) return;
        if (Down(VK_RETURN) || Down(VK_BACK)) return;
        g_settle = false;
    }
    bool menu = MenuShown(), used = false;
    uint64_t now = GetTickCount64();
    bool pointer = now - g_taken_ms < 200;  // a click is what is under it
    // the title screen has no player to turn yet, so nothing asks for the mouse: a click starts
    if (menu && now - g_asked_ms > 500 && TakeClicks() > 0) Press(0), Press(kStart);
    for (int i = 0; i < 14; i++) {
        if (now - g_press_ms[i] >= kTapMs) continue;
        if (i < 8) p.analog[i] = 0xFF;
        else p.buttons |= uint16_t(1u << (i - 8));
    }
    Showing showing = menu ? Showing::Nothing : NowShowing();
    bool powers = showing == Showing::UpperPowers || showing == Showing::LowerPowers;
    // 1 to 6 choose from the open power menu, and the mouse buttons the left and the right of its lit row. Such a press
    // is nothing else for as long as it is held, and one from before the menu opened stays what it was
    constexpr int kPowerKeys[] = {'1', '2', '3', '4', '5', '6', VK_LBUTTON, VK_RBUTTON};
    static bool was_down[std::size(kPowerKeys)] = {}, chose[std::size(kPowerKeys)] = {};
    for (size_t i = 0; i < std::size(kPowerKeys); i++) {
        bool down = Down(kPowerKeys[i]);
        // with a finishing move's buttons up too, the symbols show the mouse buttons as the game has them
        if (down && !was_down[i] && powers && (i < 6 || !Finishing())) {
            int row = showing == Showing::LowerPowers ? 3 : 0;
            g_commands |= 1u << (Power1 + (i < 6 ? int(i) : row + (i == 6 ? 0 : 2)));
            chose[i] = true, used = true;
        }
        if (!down) chose[i] = false;
        was_down[i] = down;
    }
    auto taken = [&](int vk) {
        if (showing == Showing::Taunts && (vk == kWheelUp || vk == kWheelDown)) return true;
        for (size_t i = 0; i < std::size(kPowerKeys); i++)
            if (kPowerKeys[i] == vk) return chose[i];
        return false;
    };
    static uint32_t commands_held = 0;
    static bool scores_held = false;
    uint32_t commands = 0;
    bool scores = false;
    static bool pause_held = false, pause_backs = false;
    bool pause = false;
    int move[4] = {};
    for (size_t i = 0; i < kCount; i++) {
        int b = kActions[i].button;
        // in menus the mouse buttons and wheel have uses of their own
        auto down = [&](int vk) {
            bool mouse = vk == VK_LBUTTON || vk == VK_RBUTTON || vk == kWheelUp || vk == kWheelDown;
            return !(menu && mouse) && !taken(vk) && Down(vk);
        };
        if (!std::any_of(binds[i].begin(), binds[i].end(), down)) continue;
        used = true;
        if (b >= kFirstCommand) {
            commands |= 1u << (b - kFirstCommand);
        } else if (b >= kFirstMove) {
            move[b - kFirstMove] = 1;
        } else if (b == kBack && !menu) {
            scores = true;
        } else if (b == kStart) {
            // pressed in a menu it backs out of it, and does nothing more once the menu has gone
            if (!pause_held) pause_backs = menu;
            pause = true;
            if (!pause_backs) p.buttons |= 1u << (b - 8);
            else if (menu) p.analog[1] = 0xFF;
        } else if (b < 8) {
            p.analog[b] = 0xFF;
        } else {
            p.buttons |= uint16_t(1u << (b - 8));
        }
    }
    pause_held = pause;
    // a move key pressed again soon after a short press
    static int moved[4] = {};
    static uint64_t tapped[4] = {};
    for (int i = 0; i < 4; i++) {
        if (move[i] && !moved[i]) {
            if (now - tapped[i] < kDoubleTapMs && Opt().double_tap_dodge) commands |= 1u << Dodge, tapped[i] = 0;
            else std::fill(std::begin(tapped), std::end(tapped), 0), tapped[i] = now;
        }
        moved[i] = move[i];
    }
    // the scoreboard is up for as long as its key is down
    if (scores != scores_held) commands |= 1u << (scores ? ScoresOn : ScoresOff);
    scores_held = scores;
    g_commands |= commands & ~commands_held & (menu ? 1u << ScoresOff : ~0u);
    commands_held = commands;
    if (showing == Showing::Taunts) {
        if (Down(kWheelUp)) p.buttons |= 1, used = true;
        if (Down(kWheelDown)) p.buttons |= 2, used = true;
    }
    if (menu) {
        if (Down(VK_RETURN) && !Down(VK_MENU)) p.analog[0] = 0xFF, p.buttons |= 1u << (kStart - 8), used = true;  // Start: the title screen
        if (Down(VK_LBUTTON) && !pointer) p.analog[0] = 0xFF, used = true;
        // the triggers are mouse buttons in a match, and start is a way back
        if (Down(VK_PRIOR)) p.analog[6] = 0xFF, used = true;
        if (Down(VK_NEXT)) p.analog[7] = 0xFF, used = true;
        if (Down(VK_HOME)) p.buttons |= 1u << (kStart - 8), used = true;
        if (Down(VK_BACK) || Down(VK_RBUTTON)) p.analog[1] = 0xFF, used = true;
        if (Down(kWheelUp)) p.buttons |= 1;
        if (Down(kWheelDown)) p.buttons |= 2;
        for (int i = 0; i < 4; i++) p.buttons |= uint16_t(move[i] << i);
    } else {
        if (int x = move[3] - move[2]) p.lx = int16_t(x * kStickMax);
        if (int y = move[0] - move[1]) p.ly = int16_t(y * kStickMax);
    }
    if (used) g_keyboard = true;
}

bool TakeMouse(float& dx, float& dy) {
    int x = g_dx.exchange(0), y = g_dy.exchange(0);
    // a scripted run's mouse: a file with the counts moved so far
    static const char* path = std::getenv("UC_MOUSE");
    if (path) {
        static int was[2] = {};
        int now[2] = {was[0], was[1]};
        if (FILE* f = std::fopen(path, "r")) {
            if (std::fscanf(f, "%d %d", &now[0], &now[1]) == 2) x += now[0] - was[0], y += now[1] - was[1];
            std::fclose(f);
        }
        was[0] = now[0], was[1] = now[1];
    }
    if ((!x && !y) || !Active() || MenuShown()) return false;
    float s = Opt().mouse_sensitivity;
    dx = float(x) * s;
    dy = float(Opt().invert_mouse ? y : -y) * s;
    return true;
}

uint32_t BindRevision() { return g_revision; }

bool Pointer(float& x, float& y) {
    if (!Active() || !g_keyboard) return false;
    RECT r;
    GetClientRect(g_hwnd, &r);
    float w = float(r.right), h = float(r.bottom);
    if (w < 1 || h < 1) return false;
    int clicks;
    if (Scripted(x, y, clicks)) {
        x *= w, y *= h;
    } else {
        POINT at;
        if (!GetCursorPos(&at) || WindowFromPoint(at) != g_hwnd) return false;
        ScreenToClient(g_hwnd, &at);
        x = float(at.x), y = float(at.y);
    }
    // the picture in the middle of the window, D3D11Backend::BlitFrame
    float aspect = app::FrameAspect(), pw = std::min(w, h * aspect), ph = pw / aspect;
    x = (x - (w - pw) / 2) / pw;
    y = (y - (h - ph) / 2) / ph;
    return x >= 0 && x < 1 && y >= 0 && y < 1;
}

bool PointerMoved() {
    float x, y;
    int clicks;
    static float was[2] = {};
    if (Scripted(x, y, clicks)) {
        bool moved = x != was[0] || y != was[1];
        was[0] = x, was[1] = y;
        return moved;
    }
    return g_moved.exchange(false);
}

int TakeClicks() {
    float x, y;
    int clicks;
    static int was = 0;
    if (Scripted(x, y, clicks)) {
        clicks -= std::exchange(was, clicks);
        if (clicks) g_keyboard = true;
        return clicks;
    }
    return g_clicks.exchange(0);
}

bool PointerHeld() { return Active() && Down(VK_LBUTTON); }

void Press(int button) {
    if (button >= 0 && button < 14) g_press_ms[button] = GetTickCount64();
}

void PointerAsked() { g_asked_ms = GetTickCount64(); }

void PointerInMenu() { g_taken_ms = GetTickCount64(); }

void SetShowing(Showing what, bool finishing) {
    g_showing = what;
    g_finishing = finishing;
}

bool Finishing() { return g_finishing; }

Showing NowShowing() { return g_showing; }

uint32_t TakeCommands() { return g_commands.exchange(0); }

bool Capturing() { return GetTickCount64() - g_capture_ms < kCaptureMs; }

bool KeyboardActive() { return g_keyboard; }

const Action* Actions(size_t* count) {
    static const auto list = [] {
        std::array<Action, kCount> a{};
        for (size_t i = 0; i < kCount; i++) a[i] = kActions[i].action;
        return a;
    }();
    *count = kCount;
    return list.data();
}

std::string Binding(size_t action) {
    std::lock_guard lock(g_lock);
    return action < kCount ? Join(g_binds[action]) : std::string();
}

void Bind(size_t action, int vk) {
    if (action >= kCount) return;
    {
        std::lock_guard lock(g_lock);
        for (size_t i = 0; i < kCount; i++) {
            std::vector<int>& keys = g_binds[i];
            size_t had = keys.size();
            if (vk) std::erase(keys, vk);
            if (i == action) keys = vk ? std::vector<int>{vk} : std::vector<int>{};
            if (i == action || keys.size() != had) Opt().keys[kActions[i].action.id] = Join(keys);
        }
    }
    g_revision++;
    app::Save();
}

void ResetBindings() {
    Opt().keys.clear();
    LoadBindings();
    app::Save();
}

void Restore(size_t action) {
    if (action >= kCount) return;
    std::lock_guard lock(g_lock);
    g_revision++;
    g_binds[action] = Parse(kActions[action].action.defaults);
    Opt().keys.erase(kActions[action].action.id);
    for (size_t i = 0; i < kCount; i++) {
        if (i == action) continue;
        size_t had = g_binds[i].size();
        for (int vk : g_binds[action]) std::erase(g_binds[i], vk);
        if (g_binds[i].size() != had) Opt().keys[kActions[i].action.id] = Join(g_binds[i]);
    }
}

void LoadBindings() {
    std::lock_guard lock(g_lock);
    g_revision++;
    for (size_t i = 0; i < kCount; i++) {
        auto it = Opt().keys.find(kActions[i].action.id);
        g_binds[i] = Parse(it != Opt().keys.end() ? it->second : kActions[i].action.defaults);
    }
}

int PressedKey() {
    g_capture_ms = GetTickCount64();
    for (const Name& n : kNames)
        if (Down(n.vk)) return n.vk;
    return 0;
}

}  // namespace uc::keys
