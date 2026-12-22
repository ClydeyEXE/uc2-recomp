// The mouse in the game's menus: what is under the pointer takes the focus, and a click does what the pad would do
// there. The menus keep the bounds of all they show, in 640x480.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "common/mouse_keyboard.h"
#include "common/options.h"
#include "game/movies.h"
#include "game/recomp_menu.h"
#include "game/script.h"
using namespace kernel;

namespace {

using uc::ue::Get;
using uc::ue::GetBool;
using uc::ue::Invoke;
using uc::ue::IsA;

constexpr float kWidth = 640, kHeight = 480;
constexpr uint8_t kFocused = 2, kDisabled = 4;  // MenuState
enum Button { kA = 0, kB = 1, kLeft = 10, kRight = 11, kStart = 12 };  // keys::Press; a control's XC code less 4

struct Box {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool Has(float x, float y, float dx = 0, float dy = 0) const {
        return x1 > x0 && y1 > y0 && x >= x0 - dx && x < x1 + dx && y >= y0 - dy && y < y1 + dy;
    }
};
Box Bounds(uint32_t c, const char* which = "Bounds") {
    uint32_t at = uc::ue::Offset(c, which);
    return at ? *uc::ue::At<Box>(c + at) : Box{};
}

struct Hit {
    uint32_t what = 0, panel = 0;
    enum Kind { None, Footer, Option, Slider, List, Plain } kind = None;
    uint32_t option = 0;  // a list with a value to choose in each of its rows: the row's own
    float away = 0;
};

template <class F>
void Children(uint32_t c, F each) {
    uint32_t at = uc::ue::Offset(c, "Controls");
    if (!at) return;
    uint32_t list = R32(c + at), n = std::min(R32(c + at + 4), 256u);
    for (uint32_t i = 0; list && i < n; i++)
        if (uint32_t child = R32(list + i * 4)) each(child);
}

bool Usable(uint32_t c) {
    return GetBool(c, "bVisible") && Get<uint8_t>(c, "MenuState") != kDisabled;
}

void Find(uint32_t c, uint32_t panel, float x, float y, int depth, Hit& hit) {
    if ((hit.kind != Hit::None && hit.kind != Hit::Plain) || depth > 8 || !Usable(c)) return;
    Box b = Bounds(c);
    if (IsA(c, "ControllerButton")) {
        if (!GetBool(c, "bHidden") && b.Has(x, y, 2, 2)) hit = {c, panel, Hit::Footer};
        return;
    }
    bool takes = GetBool(c, "bAcceptsInput") && !GetBool(c, "bNeverFocus");
    if (takes && depth) {
        Box across = panel ? Bounds(panel) : b;  // a menu's entry is as wide as the menu
        bool in = panel ? b.y1 > b.y0 && x >= across.x0 && x < across.x1 && y >= b.y0 - 6 && y < b.y1 + 6 : b.Has(x, y);
        Hit::Kind kind = IsA(c, "GUIListBase")                                    ? Hit::List
                         : IsA(c, "moSlider") || IsA(c, "GUISlider")              ? Hit::Slider
                         : IsA(c, "moTextOption")                                 ? Hit::Option
                         : IsA(c, "GUIListBoxBase") || IsA(c, "GUIScrollTextBase") ? Hit::None
                                                                                  : Hit::Plain;
        if (kind != Hit::None) {
            // the characters' six sided portraits overlap in their boxes: the one whose middle is nearest
            float dx = x - (b.x0 + b.x1) / 2, dy = y - (b.y0 + b.y1) / 2, away = kind == Hit::Plain ? dx * dx + dy * dy : 0;
            if (in && (hit.kind == Hit::None || away < hit.away)) hit = {c, panel, kind, 0, away};
            return;
        }
    }
    // pages of one page lie on top of each other, only one of them in use
    if (depth && b.x1 - b.x0 >= kWidth - 1 && b.y1 - b.y0 >= kHeight - 1 && Get<uint8_t>(c, "MenuState") != kFocused) return;
    if (IsA(c, "ItemSelectionPanel")) panel = c;
    Children(c, [&](uint32_t child) { Find(child, panel, x, y, depth + 1, hit); });
    if (hit.kind == Hit::List && IsA(c, "ArenaListPanel"))
        Children(c, [&](uint32_t child) {
            if (IsA(child, "moTextOption") && GetBool(child, "bVisible") && Bounds(child).Has(x, y, 600)) hit.option = child;
        });
}

bool Offers(uint32_t c, int code, int depth = 0) {  // the footer has this button
    if (depth > 4 || !GetBool(c, "bVisible")) return false;
    if (IsA(c, "ControllerButton")) return !GetBool(c, "bHidden") && Get<uint8_t>(c, "ButtonCode") == code;
    bool found = false;
    Children(c, [&](uint32_t child) { found = found || Offers(child, code, depth + 1); });
    return found;
}

// the list's entry at the pointer, -1 for none
int Entry(uint32_t list, float x, float y) {
    Box b = Bounds(list, "ClientBounds");
    if (!b.Has(x, y)) return -1;
    bool across = IsA(list, "GUIHorzList");
    float size = 0;
    int count = Get<int>(list, "ItemCount"), shown = Get<int>(list, "ItemsPerPage");
    if (shown > 0) size = (across ? b.x1 - b.x0 : b.y1 - b.y0) / float(shown);
    if (size < 1) return -1;
    int i = Get<int>(list, "Top") + int((across ? x - b.x0 : y - b.y0) / size);
    return i >= 0 && (i < count || count < 0) ? i : -1;  // a list of options has no count of its own
}

void Slide(X86Context& ctx, uint32_t option, float x) {
    uint32_t slider = IsA(option, "GUISlider") ? option : Get<uint32_t>(option, "MySlider");
    if (!slider) return;
    Box b = Bounds(slider, "ClientBounds");
    float low = Get<float>(slider, "MinValue"), high = Get<float>(slider, "MaxValue");
    if (b.x1 - b.x0 < 1 || !(high > low)) return;
    constexpr float kEnds = 15;  // the - and the + beside the bar
    float value = low + (high - low) * std::clamp((x - b.x0 - kEnds) / (b.x1 - b.x0 - 2 * kEnds), 0.0f, 1.0f);
    if (GetBool(slider, "bIntSlider")) value = std::round(value);
    if (value != Get<float>(slider, "Value")) Invoke(ctx, option, "SetValue", {{"NewV", value}});
}

uint32_t g_sliding = 0;

void Focus(X86Context& ctx, uint32_t c) {
    if (Get<uint8_t>(c, "MenuState") != kFocused) Invoke(ctx, c, "SetFocus");
}

void Click(X86Context& ctx, uint32_t page, const Hit& hit, float x, float y) {
    switch (hit.kind) {
        case Hit::Footer: return uc::keys::Press(int(Get<uint8_t>(hit.what, "ButtonCode")) - 4);
        case Hit::Option: {
            Focus(ctx, hit.what);
            if (int(Invoke(ctx, hit.what, "ItemCount")) < 2) return uc::keys::Press(kA);  // a key to choose
            Box next = Bounds(Get<uint32_t>(hit.what, "img_Next")), prev = Bounds(Get<uint32_t>(hit.what, "img_Prev"));
            float values = prev.x1 > prev.x0 ? prev.x0 - 8 : next.x0 - 60;
            if (x >= values) uc::keys::Press(x < prev.x1 + 8 ? kLeft : kRight);
            return;
        }
        case Hit::Slider:
            Focus(ctx, hit.what);
            g_sliding = hit.what;
            return Slide(ctx, hit.what, x);
        case Hit::List: {
            Box box = Bounds(hit.what);
            uint32_t other = Get<uint32_t>(Get<uint32_t>(page, "Controller"), "FocusedControl");
            // the steps of Instant Action, one box open at a time: on to the next or back to the one before
            if (Get<uint8_t>(hit.what, "MenuState") != kFocused && box.y1 - box.y0 < 30 && other && IsA(other, "GUIListBase"))
                return uc::keys::Press(Bounds(other).y0 < box.y0 ? kA : kB);
            Focus(ctx, hit.what);
            int i = Entry(hit.what, x, y);
            if (i < 0) return;
            bool chosen = i == Get<int>(hit.what, "Index");
            if (hit.option) {
                Box value = Bounds(Get<uint32_t>(hit.option, "MyComponent"));
                if (value.Has(x, y, 20, 20)) {
                    if (!chosen) Invoke(ctx, hit.what, "SetIndex", {{"NewIndex", i}});
                    return uc::keys::Press(x < (value.x0 + value.x1) / 2 ? kLeft : kRight);
                }
            }
            if (chosen) return uc::keys::Press(kA);
            Invoke(ctx, hit.what, "SetIndex", {{"NewIndex", i}});
            return;
        }
        case Hit::Plain:
            Focus(ctx, hit.what);
            return uc::keys::Press(kA);
        default: break;
    }
    // nothing there: the title screen starts, and a page with nothing to point at goes on
    if (IsA(page, "StartMenu")) return uc::keys::Press(kStart);
    if (!Offers(page, 4) && !Offers(page, 5)) uc::keys::Press(kA);
}

}  // namespace

void uc::MenuMouse(X86Context& ctx, uint32_t viewport) {
    // two players: the menus are half a screen each, and a click is the A button
    static uint32_t first = 0;
    static uint64_t other_ms = 0;
    uint64_t now = GetTickCount64();
    if (!first || viewport < first) first = viewport;
    if (viewport != first) other_ms = now;
    if (viewport != first || (other_ms && now - other_ms < 1000)) return;

    int clicks = 0;
    keys::PointerAsked();
    float x, y;
    if (!MenuShown() || MoviePlaying()) {
        keys::TakeClicks();
        g_sliding = 0;
        return;
    }
    uint32_t controller = Get<uint32_t>(viewport, "GUIController"), page = Get<uint32_t>(controller, "ActivePage");
    if (!page || keys::Capturing()) {
        keys::TakeClicks();
        return;
    }
    keys::PointerInMenu();
    clicks = keys::TakeClicks();
    bool moved = keys::PointerMoved();
    if (!keys::Pointer(x, y)) return;
    x = Wide() ? x * kHeight * Aspect() - (kHeight * Aspect() - kWidth) / 2 : x * kWidth;
    y *= kHeight;
    if (g_sliding) {
        if (keys::PointerHeld()) return Slide(ctx, g_sliding, x);
        g_sliding = 0;
    }
    if ((!moved && clicks <= 0) || GetBool(page, "bBlockingAnimation")) return;
    Hit hit;
    Find(page, 0, x, y, 0, hit);
    if (clicks > 0 && std::getenv("UC_LOG"))
        LOGI("uc: click at %.0f %.0f on %s: %s, kind %d", x, y, uc::ue::Name(uc::ue::Class(page)),
             hit.what ? uc::ue::Name(uc::ue::Class(hit.what)) : "nothing", int(hit.kind));
    if (clicks > 0) return Click(ctx, page, hit, x, y);
    if (hit.kind != Hit::None && hit.kind != Hit::Footer && hit.kind != Hit::List) Focus(ctx, hit.what);
}
