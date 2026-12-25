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
#include "game/match_setup.h"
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
enum Button { kA = 0, kB = 1, kX = 2, kLeft = 10, kRight = 11, kStart = 12 };  // keys::Press; a control's XC code less 4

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
    enum Kind { None, Footer, Option, Slider, List, Tabs, Scroll, Plain } kind = None;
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
    // the arena's map categories, changed by left and right while the maps below have the focus
    if (IsA(c, "HorzListBox") && panel && IsA(panel, "MaplistPanel")) {
        if (b.Has(x, y, 6, 1))
            Children(c, [&](uint32_t child) { if (IsA(child, "GUIHorzList")) hit = {child, panel, Hit::Tabs}; });
        return;
    }
    if (IsA(c, "GUIVertScrollBar")) {
        if (b.Has(x, y, 4)) hit = {c, panel, Hit::Scroll};
        return;
    }
    bool takes = GetBool(c, "bAcceptsInput") && !GetBool(c, "bNeverFocus");
    if (takes && depth) {
        bool entry = panel && IsA(panel, "ItemSelectionPanel");
        Box across = entry ? Bounds(panel) : b;  // a menu's entry is as wide as the menu
        bool in = entry ? b.y1 > b.y0 && x >= across.x0 && x < across.x1 && y >= b.y0 - 6 && y < b.y1 + 6 : b.Has(x, y);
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
    if (IsA(c, "ItemSelectionPanel") || IsA(c, "ArenaListPanel")) panel = c;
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
int Entry(X86Context& ctx, uint32_t list, float x, float y) {
    Box b = Bounds(list, "ClientBounds");
    if (!b.Has(x, y)) return -1;
    bool across = IsA(list, "GUIHorzList");
    float size = 0;
    int count = int(Invoke(ctx, list, "ItemCount")), shown = Get<int>(list, "ItemsPerPage");
    if (shown > 0) size = (across ? b.x1 - b.x0 : b.y1 - b.y0) / float(shown);
    if (size < 1) return -1;
    int i = Get<int>(list, "Top") + int((across ? x - b.x0 : y - b.y0) / size);
    return i >= 0 && i < count ? i : -1;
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

// a list's bar: the list goes to that part of its entries
void Scroll(X86Context& ctx, uint32_t bar, float y) {
    uint32_t list = 0, box = Get<uint32_t>(bar, "MenuOwner");
    Children(box, [&](uint32_t child) { if (IsA(child, "GUIVertList")) list = child; });
    Box b = Bounds(bar);
    int count = int(Invoke(ctx, list, "ItemCount")), shown = Get<int>(list, "ItemsPerPage"), last = count - shown;
    constexpr float kArrow = 16;
    if (!list || last <= 0 || b.y1 - b.y0 < 3 * kArrow) return;
    int top = Get<int>(list, "Top");
    if (y < b.y0 + kArrow) top--;
    else if (y >= b.y1 - kArrow) top++;
    else top = int(std::lround((y - b.y0 - kArrow) / (b.y1 - b.y0 - 2 * kArrow) * float(last)));
    top = std::clamp(top, 0, last);
    if (top != Get<int>(list, "Top")) Invoke(ctx, list, "SetTopItem", {{"Item", top}});
    int index = Get<int>(list, "Index"), seen = std::clamp(index, top, top + shown - 1);
    if (index != seen) Invoke(ctx, list, "SetIndex", {{"NewIndex", seen}});
    if (Get<int>(list, "Top") != top) Invoke(ctx, list, "SetTopItem", {{"Item", top}});
}

uint32_t g_sliding = 0, g_scrolling = 0;
uint32_t g_lit = 0, g_lit_page = 0;  // the footer's button under the pointer

// a footer's button takes no focus: its name is drawn in the colour of the player's
void Light(uint32_t page, uint32_t button) {
    constexpr uint32_t kColour = 0xFFFF9614;  // ARGB
    static uint32_t own = 0;
    static bool own_set = false;
    if (g_lit == button && g_lit_page == page) return;
    if (uint32_t was = g_lit && g_lit_page == page ? Get<uint32_t>(g_lit, "lbl_Caption") : 0) {  // another page's may be gone
        uc::ue::Set(was, "ComponentColor", own);
        uc::ue::SetBool(was, "bOverrideStyle", own_set);
    }
    g_lit = button, g_lit_page = page;
    uint32_t caption = button ? Get<uint32_t>(button, "lbl_Caption") : 0;
    if (!caption) return;
    own = Get<uint32_t>(caption, "ComponentColor");
    own_set = GetBool(caption, "bOverrideStyle");
    uc::ue::Set(caption, "ComponentColor", kColour);
    uc::ue::SetBool(caption, "bOverrideStyle", true);
}

// The steps of Instant Action, one box open at a time: accept goes to the next, back to the one before. A click on a
// box goes there, each step once the last one's animation is over
uint32_t g_goal = 0, g_goal_from = 0;
uint64_t g_goal_ms = 0;
void ToGoal(X86Context&, uint32_t page) {
    uint32_t now = Get<uint32_t>(Get<uint32_t>(page, "Controller"), "FocusedControl");
    if (!g_goal || GetTickCount64() - g_goal_ms > 2500 || now == g_goal || !now || !IsA(now, "GUIListBase")) {
        g_goal = 0;
        return;
    }
    if (now == g_goal_from) return;  // still on its way
    uint32_t main = 0;
    Children(page, [&](uint32_t c) { if (IsA(c, "Arena_PanelMain")) main = c; });
    bool moving = !main || GetBool(main, "bAnimating");
    if (main) Children(main, [&](uint32_t c) { moving = moving || (IsA(c, "ArenaListPanel") && GetBool(c, "bAnimating")); });
    if (moving) return;
    g_goal_from = now;
    g_goal_ms = GetTickCount64();
    uc::keys::Press(Bounds(now).y0 < Bounds(g_goal).y0 ? kA : kB);
}

void Focus(X86Context& ctx, uint32_t c) {
    if (Get<uint8_t>(c, "MenuState") != kFocused) Invoke(ctx, c, "SetFocus");
}

// a list in a box that is not open: one row high, with another list in use
bool Closed(const Hit& hit, uint32_t focused) {
    Box box = Bounds(hit.what);
    return Get<uint8_t>(hit.what, "MenuState") != kFocused && box.y1 - box.y0 < 30 && focused && IsA(focused, "GUIListBase");
}

bool HasX(uint32_t label) {  // a row that shows the X button: \x02X
    uint32_t at = label ? uc::ue::Offset(label, "Caption") : 0;
    if (!at || R32(label + at + 4) < 3) return false;
    const char* text = uc::ue::At<char>(R32(label + at));
    return text[0] == 2 && text[1] == 'X';
}

void Click(X86Context& ctx, uint32_t page, const Hit& hit, float x, float y) {
    const bool setup = uc::setup::Is(page);
    switch (hit.kind) {
        case Hit::Footer:
            if (setup && Get<uint8_t>(hit.what, "ButtonCode") == 4) return uc::setup::Next(ctx, page);
            if (setup && Get<uint8_t>(hit.what, "ButtonCode") == 5) uc::setup::Back(page);
            return uc::keys::Press(int(Get<uint8_t>(hit.what, "ButtonCode")) - 4);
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
            uint32_t other = Get<uint32_t>(Get<uint32_t>(page, "Controller"), "FocusedControl");
            if (Closed(hit, other)) {
                g_goal = hit.what, g_goal_from = 0, g_goal_ms = GetTickCount64();
                return ToGoal(ctx, page);
            }
            int i = Entry(ctx, hit.what, x, y);
            if (i >= 0 && !hit.option && setup) {
                // the mutators are ticked by accept, and it goes nowhere
                if (!uc::setup::PicksOnClick(page, hit.what) && IsA(page, "UC2Arena_Main")) Focus(ctx, hit.what);
                else return uc::setup::Pick(ctx, page, hit.what, i);
            }
            Focus(ctx, hit.what);
            if (i < 0) return;
            if (i != Get<int>(hit.what, "Index")) Invoke(ctx, hit.what, "SetIndex", {{"NewIndex", i}});
            if (hit.option) {  // accept there would leave the list: its rows are only changed
                uint32_t value = Get<uint32_t>(hit.option, "MyComponent");
                if (HasX(value)) return uc::keys::Press(kX);
                Box at = Bounds(value);
                if (at.Has(x, y, 20, 20)) uc::keys::Press(x < (at.x0 + at.x1) / 2 ? kLeft : kRight);
                return;
            }
            return uc::keys::Press(kA);
        }
        case Hit::Tabs: {
            Box box = Bounds(hit.what);
            int i = x < box.x0 ? -1 : Entry(ctx, hit.what, std::clamp(x, box.x0 + 3, box.x1), std::clamp(y, box.y0 + 1, box.y1 - 1));
            int now = Get<int>(hit.what, "Index");
            if (x >= box.x1 || i > now) return uc::keys::Press(kRight);
            if (i < now) return uc::keys::Press(kLeft);
            return;
        }
        case Hit::Scroll:
            g_scrolling = hit.what;
            return Scroll(ctx, hit.what, y);
        case Hit::Plain:
            if (uc::setup::PicksOnClick(page, hit.what)) return uc::setup::Pick(ctx, page, hit.what, -1);
            Focus(ctx, hit.what);
            return uc::keys::Press(kA);
        default: break;
    }
    // nothing there: the title screen starts, and a page with nothing to point at goes on
    if (setup) return;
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
        g_sliding = g_scrolling = g_lit = g_goal = 0;
        return;
    }
    uint32_t controller = Get<uint32_t>(viewport, "GUIController"), page = Get<uint32_t>(controller, "ActivePage");
    if (!page || keys::Capturing()) {
        keys::TakeClicks();
        return;
    }
    setup::Tick(ctx, page);
    keys::PointerInMenu();
    clicks = keys::TakeClicks();
    bool moved = keys::PointerMoved();
    for (uint32_t* held : {&g_sliding, &g_scrolling, &g_goal, &g_lit})  // the game may have let them go
        if (*held && !uc::ue::Alive(*held)) *held = 0;
    if (g_goal) {
        if (clicks <= 0) return ToGoal(ctx, page);
        g_goal = 0;
    }
    if (!keys::Pointer(x, y)) return Light(page, 0);
    x = Wide() ? x * kHeight * Aspect() - (kHeight * Aspect() - kWidth) / 2 : x * kWidth;
    y *= kHeight;
    if (g_sliding) {
        if (keys::PointerHeld()) return Slide(ctx, g_sliding, x);
        g_sliding = 0;
    }
    if (g_scrolling) {
        if (keys::PointerHeld()) {
            if (moved) Scroll(ctx, g_scrolling, y);
            return;
        }
        g_scrolling = 0;
    }
    if ((!moved && clicks <= 0) || GetBool(page, "bBlockingAnimation")) return;
    const bool on_next = setup::OnButton(page, x, y);
    setup::Light(page, on_next);
    if (on_next) {
        Light(page, 0);
        setup::Hover(ctx, page, 0, -1);
        if (clicks > 0) setup::Next(ctx, page);
        return;
    }
    Hit hit;
    Find(page, 0, x, y, 0, hit);
    if (clicks > 0 && std::getenv("UC_LOG"))
        LOGI("uc: click at %.0f %.0f on %s: %s, kind %d", x, y, uc::ue::Name(uc::ue::Class(page)),
             hit.what ? uc::ue::Name(uc::ue::Class(hit.what)) : "nothing", int(hit.kind));
    const bool shows = setup::PicksOnClick(page, hit.what);
    if (!shows || clicks <= 0) setup::Hover(ctx, page, shows ? hit.what : 0, shows && hit.kind == Hit::List ? Entry(ctx, hit.what, x, y) : -1);
    if (clicks > 0) return Click(ctx, page, hit, x, y);
    Light(page, hit.kind == Hit::Footer ? hit.what : 0);
    if (shows) return;
    switch (hit.kind) {
        case Hit::Option:
        case Hit::Slider:
        case Hit::Plain: return Focus(ctx, hit.what);
        case Hit::List: {
            uint32_t focused = Get<uint32_t>(controller, "FocusedControl");
            if (IsA(hit.what, "GUIHorzList") || Closed(hit, focused)) return;
            int i = Entry(ctx, hit.what, x, y);
            if (i < 0) return;
            Focus(ctx, hit.what);
            if (i != Get<int>(hit.what, "Index")) Invoke(ctx, hit.what, "SetIndex", {{"NewIndex", i}});
            return;
        }
        default: return;
    }
}

// moves a menu's component on by the frame's time, (component in ecx; menu controller): the setting gives it more. What
// repeats, like the glow of the entry in use, keeps its pace
X86_EXTERN_FUNC(__imp__sub_00247AA0);
X86_FUNC(sub_00247AA0) {
    constexpr float kFaster[] = {1, 3, 1000};
    uint32_t setting = std::min(uc::Opt().menu_animations, 2u), component = ctx.ecx, controller = R32(component + 0x2C);
    uint32_t at = setting && controller ? uc::ue::Offset(controller, "RenderDelta") : 0;
    if (!at || Get<uint8_t>(component, "LoopAnimation")) return __imp__sub_00247AA0(ctx, base);
    float& seconds = *uc::ue::At<float>(controller + at);
    float own = seconds;
    seconds = own * kFaster[setting];
    if (setting < 2) {
        __imp__sub_00247AA0(ctx, base);
        seconds = own;
        return;
    }
    // off: a call ends one step of what is queued, and the first is often the place it starts from, like the dot of the
    // hint line beyond the screen's right edge. All of it before the component is drawn
    auto queued = [&] {
        uint32_t n = 0;
        for (const char* list : {"MotionFrame", "SizeFrame", "ColorFrame"})
            if (uint32_t o = uc::ue::Offset(component, list)) n += R32(component + o + 4);
        return n;
    };
    uint32_t esp = ctx.esp, back = R32(esp), argument = R32(esp + 4);
    for (uint32_t left = queued(), i = 0; i < 16; i++) {
        ctx.esp = esp, ctx.ecx = component;
        W32(esp, back), W32(esp + 4, argument);
        __imp__sub_00247AA0(ctx, base);
        uint32_t now = queued();
        if (!now || now == left || Get<uint8_t>(component, "LoopAnimation")) break;
        left = now;
    }
    seconds = own;
}
