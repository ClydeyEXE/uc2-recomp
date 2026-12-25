// Setting a match up with the mouse. On a controller one button both chooses and goes on. With a mouse a click only
// chooses: the game type, the map, the character, a weapon from either list in any order. A button of our own, in the
// same place on each page, goes on. A controller finds the pages as they were: the button is hidden and takes no focus.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <map>
#include <string>

#include "common/mouse_keyboard.h"
#include "game/match_setup.h"
#include "game/script.h"
using namespace kernel;

namespace {

using uc::ue::Get;
using uc::ue::Invoke;
using uc::ue::IsA;
using uc::ue::ScriptCall;
using uc::ue::Set;

constexpr int kA = 0, kB = 1;  // keys::Press
constexpr uint8_t kFocused = 2;  // MenuState
constexpr float kRight = 598, kTop = 401, kWidth = 116, kHeight = 20;  // free on every one of the pages, in 640x480
constexpr float kStoryTop = 379, kStoryHeight = 18;  // above the story's wider footer
constexpr float kWide = 150;  // for Start Match
constexpr uint32_t kLit = 0xFFFF9614;  // ARGB, the colour of the player's name, as the footer's under the pointer
constexpr float kMoreInfo = 346;  // where the characters' More Info goes, which has part of that place

struct Button {
    uint32_t widget;
    std::string caption;  // none until it is first placed
    uint32_t colour = 0;  // its own
};
// the title's thread only
std::map<uint32_t, Button> g_buttons;  // by page
struct Shown {
    uint32_t page = 0, control = 0, chosen_control = 0;  // the two differ among portraits only
    int entry = -1, chosen = -1;
} g_shown;  // under the pointer, and what it stands in for
bool g_choosing = false;               // a weapon is being chosen: its page stays

bool IsStory(uint32_t page) { return IsA(page, "UC2SP_Main"); }

enum class Kind { None, Match, Character, Weapons };
Kind KindOf(uint32_t page) {
    // not the page for two players, who each have half of it
    if (IsA(page, "UC2Arena_ServerMain") || IsA(page, "UC2Arena_DualArmory")) return Kind::None;
    if (IsA(page, "UC2Arena_Main")) return Kind::Match;
    if (IsA(page, "UC2Arena_Character")) return Kind::Character;
    if (IsA(page, "UC2Arena_Armory")) return Kind::Weapons;
    if (IsStory(page) && !Get<uint32_t>(page, "PendingPanel")) {  // one page for all of it, a panel each
        uint32_t panel = Get<uint32_t>(page, "ActivePanel");
        if (panel && IsA(panel, "UC2SP_CharacterPanel")) return Kind::Character;
        if (panel && IsA(panel, "UC2SP_ArmoryPanel")) return Kind::Weapons;
    }
    return Kind::None;
}

uint32_t Armory(uint32_t page) { return Get<uint32_t>(page, IsStory(page) ? "ActivePanel" : "pnl_Armory"); }
float Width(uint32_t page) { return KindOf(page) == Kind::Weapons ? kWide : kWidth; }
float Top(uint32_t page) { return IsStory(page) ? kStoryTop : kTop; }
float Height(uint32_t page) { return IsStory(page) ? kStoryHeight : kHeight; }

Button* Of(uint32_t page) {
    auto it = g_buttons.find(page);
    if (it == g_buttons.end()) return nullptr;
    if (uc::ue::Alive(page) && (IsStory(page) || KindOf(page) != Kind::None) && uc::ue::Alive(it->second.widget)) return &it->second;
    g_buttons.erase(it);  // the game let the page go
    return nullptr;
}

uint32_t Focused(uint32_t page) { return Get<uint32_t>(Get<uint32_t>(page, "Controller"), "FocusedControl"); }

void SetText(X86Context& ctx, uint32_t object, const char* property, const char* text) {
    Invoke(ctx, object, "SetPropertyText", {{"PropName", property}, {"PropValue", text}});
}

void InitPage(ScriptCall& call) {
    call.Original();
    uint32_t page = call.object, type = uc::ue::FindClass("GUIButton");
    g_buttons.erase(page);
    if ((!IsStory(page) && KindOf(page) == Kind::None) || !type) return;
    uint32_t b = uc::ue::Make(call.ctx, type, call.frame);
    if (!b) return;
    SetText(call.ctx, b, "StyleName", "AvarisButton");
    uc::ue::SetBool(b, "bAcceptsInput", false);
    uc::ue::SetBool(b, "bNeverFocus", true);
    uc::ue::SetBool(b, "bVisible", false);
    Set(b, "RenderWeight", 0.9f);
    Invoke(call.ctx, page, "WeightedInsertControl", {{"NewComp", b}});
    g_buttons[page] = {b, "", Get<uint32_t>(b, "ComponentColor")};
}

// both weapons are still to be chosen, as the page starts: what is ticked is what it goes on with
void Unsettle(uint32_t panel) {
    Set(panel, "SelExplosiveIndex", -1);
    Set(panel, "SelEnergyIndex", -1);
}

void GoOn(ScriptCall& call) {
    if (!g_choosing) call.Original();
}

[[maybe_unused]] const bool g_hooked = [] {
    uc::ue::Hook("UC2Arena_PageBase", "InitComponent", InitPage);
    uc::ue::Hook("UC2Arena_Armory", "ShowNextMenu", GoOn);
    uc::ue::Hook("UC2SP_Main", "InitComponent", InitPage);
    uc::ue::Hook("UC2SP_Main", "NextPanel", GoOn);
    return true;
}();

}  // namespace

namespace uc::setup {

bool Is(uint32_t page) { return Of(page) && KindOf(page) != Kind::None; }

void Tick(X86Context& ctx, uint32_t page) {
    Button* b = Of(page);
    static uint32_t last = 0;
    if (page != last) Light(last, false), last = page;
    // without the menus' animations the characters come back with none of them chosen, and accept does nothing
    if (!IsStory(page) && KindOf(page) == Kind::Character && !Focused(page) &&
        !uc::ue::GetBool(page, "bBlockingAnimation") && !Invoke(ctx, page, "SecondPlayerActive")) {
        if (uint32_t icons = uc::ue::Offset(page, "btn_CharIcon"), index = Get<uint32_t>(page, "CharIndex");
            icons && index < R32(page + icons + 4))
            Invoke(ctx, R32(R32(page + icons) + 4 * index), "SetFocus");
    }
    if (!b) return;
    Kind kind = KindOf(page);
    uint32_t main = kind == Kind::Match ? Get<uint32_t>(page, "pnl_Main") : 0, focused = Focused(page);
    bool show = kind != Kind::None && keys::KeyboardActive();
    const char* caption = "NEXT";
    if (kind == Kind::Weapons) caption = IsStory(page) || Invoke(ctx, page, "InMenuLevel") ? "START MATCH" : "DONE";
    if (main && focused) {
        if (focused == Get<uint32_t>(main, "li_Mutators")) caption = "DONE";
        // a list of maps being made has buttons of its own
        for (uint32_t c = focused; c; c = Get<uint32_t>(c, "MenuOwner"))
            if (IsA(c, "Arena_PanelMaplist")) show = false;
    }
    if (show && b->caption != caption) {
        SetText(ctx, b->widget, "Caption", caption);
        Invoke(ctx, b->widget, "SetBounds",
               {{"ulX", kRight - Width(page)}, {"ulY", Top(page)}, {"Width", Width(page)}, {"Height", Height(page)}});
        b->caption = caption;
    }
    if (uc::ue::GetBool(b->widget, "bVisible") != show) uc::ue::SetBool(b->widget, "bVisible", show);
    Set(b->widget, "MenuState", kFocused);  // as bright as what is chosen: it is what to click next
    if (kind == Kind::Character && !IsStory(page)) {
        uint32_t info = Get<uint32_t>(page, "btn_Info");
        static float own = 0;
        if (info && !own) own = Get<float>(info, "WinLeft");
        if (info) Set(info, "WinLeft", show ? kMoreInfo : own);
    }
}

bool OnButton(uint32_t page, float x, float y) {
    Button* b = Of(page);
    return b && uc::ue::GetBool(b->widget, "bVisible") && x >= kRight - Width(page) - 4 && x < kRight + 4 && y >= Top(page) - 2 &&
           y < Top(page) + Height(page) + 2;
}

void Light(uint32_t page, bool on) {
    Button* b = Of(page);
    if (!b) return;
    Set(b->widget, "ComponentColor", on ? kLit : b->colour);
    uc::ue::SetBool(b->widget, "bOverrideStyle", on);
}

bool PicksOnClick(uint32_t page, uint32_t control) {
    Kind kind = Is(page) ? KindOf(page) : Kind::None;
    if (kind == Kind::Character) return IsA(control, "GUIButton");
    if (kind != Kind::Match) return false;
    uint32_t main = Get<uint32_t>(page, "pnl_Main");
    return control == Get<uint32_t>(main, "li_Games") || control == Get<uint32_t>(main, "li_Maps");
}

void Hover(X86Context& ctx, uint32_t page, uint32_t control, int entry) {
    Shown& s = g_shown;
    const bool portrait = control && entry < 0 && IsA(control, "GUIButton");
    if (s.control && (!uc::ue::Alive(s.control) || !uc::ue::Alive(s.chosen_control) || s.page != page ||
                      Focused(page) != s.control || (s.chosen >= 0 && Get<int>(s.control, "Index") != s.entry)))
        s = {};  // the keys went on from there: that is the choice now
    if (s.control && control != s.control && !(portrait && s.chosen < 0)) {
        if (s.chosen < 0) Invoke(ctx, s.chosen_control, "SetFocus");
        else Invoke(ctx, s.control, "SetIndex", {{"NewIndex", s.chosen}});
        s = {};
    }
    if (!control || (!portrait && entry < 0)) return;  // between two entries
    uint32_t focused = Focused(page);
    if (!s.control) {
        // a list that isn't the open one is a closed box, and stays closed
        if (portrait ? !focused || !IsA(focused, "GUIButton") : focused != control) return;
        s = {page, focused, focused, portrait ? -1 : Get<int>(control, "Index"), portrait ? -1 : Get<int>(control, "Index")};
    }
    if (portrait && control != s.control) Invoke(ctx, control, "SetFocus");
    if (!portrait && entry != s.entry) Invoke(ctx, control, "SetIndex", {{"NewIndex", entry}});
    s.control = control, s.entry = portrait ? -1 : entry;
}

void Back(uint32_t page) {
    if (KindOf(page) == Kind::Weapons) Unsettle(Armory(page));  // or it only goes to the list before
}

void Next(X86Context& ctx, uint32_t page) {
    if (KindOf(page) == Kind::Match) {
        uint32_t main = Get<uint32_t>(page, "pnl_Main");
        return keys::Press(main && Focused(page) == Get<uint32_t>(main, "li_Mutators") ? kB : kA);
    }
    if (KindOf(page) == Kind::Weapons) {
        // accept on the second list goes on with what is ticked in the first
        uint32_t panel = Armory(page), list = Get<uint32_t>(panel, "li_Energy");
        int ticked = int(Invoke(ctx, panel, "GetCheckedIndex", {{"List", list}}));
        Unsettle(panel);
        if (IsStory(page)) {  // there only an accepted one counts
            uint32_t first = Get<uint32_t>(panel, "li_Explosive");
            int other = int(Invoke(ctx, panel, "GetCheckedIndex", {{"List", first}}));
            if (first && other >= 0) {
                Invoke(ctx, first, "SetIndex", {{"NewIndex", other}});
                Invoke(ctx, panel, "ExplosiveOnClick", {{"Sender", first}});
            }
        }
        if (list && ticked >= 0) {
            Invoke(ctx, list, "SetFocus");
            Invoke(ctx, list, "SetIndex", {{"NewIndex", ticked}});
        }
    }
    keys::Press(kA);
}

void Pick(X86Context& ctx, uint32_t page, uint32_t control, int entry) {
    static uint32_t last = 0;
    static int last_entry = 0;
    static uint64_t last_ms = 0;
    uint64_t now = GetTickCount64();
    bool again = control == last && entry == last_entry && now - last_ms < GetDoubleClickTime();
    last = control, last_entry = entry, last_ms = again ? 0 : now;

    g_shown = {};  // it is the choice now
    if (Get<uint8_t>(control, "MenuState") != kFocused) Invoke(ctx, control, "SetFocus");
    if (entry >= 0 && entry != Get<int>(control, "Index")) Invoke(ctx, control, "SetIndex", {{"NewIndex", entry}});
    uint32_t panel = KindOf(page) == Kind::Weapons ? Armory(page) : 0;
    if (panel && entry >= 0) {
        bool energy = control == Get<uint32_t>(panel, "li_Energy");
        Unsettle(panel);
        // the game's own accept ticks the weapon, plays its sound and shows it below; its way on is held back
        g_choosing = true;
        Invoke(ctx, panel, energy ? "EnergyOnClick" : "ExplosiveOnClick", {{"Sender", control}});
        g_choosing = false;
        Unsettle(panel);
        Invoke(ctx, control, "SetFocus");
        Invoke(ctx, control, "SetIndex", {{"NewIndex", entry}});
    }
    if (again) Next(ctx, page);
}

}  // namespace uc::setup
