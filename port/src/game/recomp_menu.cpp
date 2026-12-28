// Recomp Settings in the game's own Options: a button on the Options page, and pages that are the Gameplay page's
// class with our rows in place of its own. Nothing of the game's files changes; the script's functions are taken over
// for the pages opened from here and run as they are for every other.
#include <algorithm>
#include <map>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "common/language.h"
#include "common/mouse_keyboard.h"
#include "common/options.h"
#include "common/settings_list.h"
#include "game/recomp_menu.h"
#include "game/script.h"
using namespace kernel;
using namespace uc::settings;

namespace {

using uc::ue::Get;
using uc::ue::Invoke;
using uc::ue::ScriptCall;

constexpr const char *kHost = "UCMenu.UC2Settings_Gameplay", *kHostClass = "UC2Settings_Gameplay";
constexpr float kWider = 1.25f, kKeyCaption = 0.48f;  // two keys need more of the row than its name
constexpr float kLongWider = 1.4f;  // the other languages' names are longer than English
constexpr uint32_t kButtonA = 4;  // XC_A

struct Line {
    Row row;
    uint32_t widget;
    int first;  // its value when the page opened
};
struct Open {
    Page page;
    std::vector<Line> lines;
    bool built = false;
};
// the title's thread only
std::map<uint32_t, Open> g_pages;
Page g_next = Page::Count;     // what the host page being opened is to be
uint32_t g_button = 0, g_button_page = 0;

int g_binding = -1;  // the line waiting for a key, of g_binding_page
uint32_t g_binding_page = 0;
bool g_released = false;
ULONGLONG g_binding_until = 0;

// a page's line with the Xbox Live account goes: the service has closed, and it could only say that signing in failed
void NoAccount(uint32_t page) {
    uint32_t header = uc::ue::IsA(page, "UC2PageBase") ? Get<uint32_t>(page, "frm_Header") : 0;
    if (!header) return;
    for (const char* name : {"lbl_GamerTagCaption", "lbl_GamerTag"}) {
        uint32_t label = Get<uint32_t>(header, name), at = label ? uc::ue::Offset(label, "Caption") : 0;
        if (at) W32(label + at + 4, 0);  // the string's length
    }
}

// Signing in to Xbox Live, from the Network page and the one of a match: the service has closed, and the page that would
// sign in stays empty. The game's own message for a console with no connection instead, in its box with one button; the
// rest of that message is a question about the console's dashboard.
void NoSignIn(ScriptCall& call) {
    static const std::string message = [&] {
        uint32_t text = Invoke(call.ctx, call.object, "Localize",
                               {{"SectionName", "UIX"}, {"KeyName", "LiveErrorNoConnection"}, {"PackageName", "Engine"}});
        std::string all = text ? uc::ue::At<char>(text) : "";
        return all.substr(0, all.find('.') + 1);
    }();
    uc::ue::SetBool(call.object, "bNeedsReopenAnimation", true);  // the page slid away when this was chosen
    uint32_t box = Invoke(call.ctx, call.object, "ShowMessage", {{"Msg", message}});
    if (box) uc::ue::SetBool(box, "bAllowCancel", true);  // B closes it as well as A
}

Open* Ours(uint32_t page) {
    auto it = g_pages.find(page);
    // the game may have let the page go, and another may have its memory
    if (it != g_pages.end() && (!uc::ue::Alive(page) || std::strcmp(uc::ue::Name(uc::ue::Class(page)), kHostClass))) {
        g_pages.erase(it);
        it = g_pages.end();
    }
    return it == g_pages.end() ? nullptr : &it->second;
}

void SetText(X86Context& ctx, uint32_t object, const char* property, const std::string& text) {
    Invoke(ctx, object, "SetPropertyText", {{"PropName", property}, {"PropValue", text}});
}

// the port's text in the language in use, as the game's fonts have it
std::string Said(const std::string& english) { return uc::language::Guest(uc::language::Text(english)); }

void OpenPage(X86Context& ctx, uint32_t from, Page page) {
    g_next = page;
    Invoke(ctx, from, "OpenMenu", {{"MenuClass", kHost}});
    g_next = Page::Count;
}

// a host page being made: one of ours when it was opened from here
Open* Claim(uint32_t page) {
    if (Open* o = Ours(page); o && !o->built) return o;
    g_pages.erase(page);  // the memory of an earlier page of ours
    if (g_next == Page::Count || std::strcmp(uc::ue::Name(uc::ue::Class(page)), kHostClass)) return nullptr;
    Open& o = g_pages[page];
    o.page = std::exchange(g_next, Page::Count);
    uc::ue::SetBool(page, "bRequiresProfile", false);
    return &o;
}

void InitPageTitle(ScriptCall& call) {
    Open* o = Claim(call.object);
    call.Original();
    if (!o) return;
    Invoke(call.ctx, call.object, "SetTitle", {{"NewTitle", Said("RECOMP SETTINGS")}});
    if (uint32_t label = Get<uint32_t>(call.object, "lbl_Section")) SetText(call.ctx, label, "Caption", Said(Title(o->page)));
}

uint32_t Button(ScriptCall& call, uint32_t like, uint32_t page, const char* caption, const char* hint) {
    uint32_t b = uc::ue::Clone(call.ctx, like, call.frame);
    if (!b) return 0;
    SetText(call.ctx, b, "Caption", Said(caption));
    Invoke(call.ctx, b, "SetHint", {{"NewHint", Said(hint)}});
    uc::ue::Set(b, "__OnClick__Delegate", page);  // the function's name stays the page's ButtonClick
    return b;
}

// the rename button of the Options page the first of ours was opened from: never shown there, so still as it was made
uint32_t PlainButton(uint32_t page) {
    for (uint32_t p = page; p; p = Get<uint32_t>(p, "ParentPage"))
        if (uc::ue::IsA(p, "UC2Settings_Main")) return Get<uint32_t>(p, "btn_Rename");
    return 0;
}

void Fill(X86Context& ctx, Line& line) {
    Invoke(ctx, line.widget, "Clear");
    for (const std::string& v : line.row.values()) Invoke(ctx, line.widget, "AddItem", {{"NewItem", Said(v)}});
}
void Show(X86Context& ctx, Line& line) {
    Invoke(ctx, line.widget, "SetIndex", {{"NewIndex", line.row.get()}, {"bQuiet", true}});
}

void InitOptions(ScriptCall& call) {
    Open* o = Claim(call.object);
    if (!o) return call.Original();
    o->built = true;
    uint32_t panel = Get<uint32_t>(call.object, "pnl_Options"), option = Get<uint32_t>(call.object, "txt_Gore"),
             button = PlainButton(call.object);
    for (const Row& row : Rows(o->page)) {
        Line line{row, 0, 0};
        if (row.values) {
            line.widget = uc::ue::Clone(call.ctx, option, call.frame);
            if (!line.widget) continue;
            float wider = uc::language::Now() == uc::language::kEnglish || row.key >= 0 ? kWider : kLongWider;
            uc::ue::Set(line.widget, "WinWidth", Get<float>(option, "WinWidth") * wider);  // room for longer values
            if (row.key >= 0) uc::ue::Set(line.widget, "CaptionWidth", kKeyCaption);
            uc::ue::Set<uint8_t>(line.widget, "ItemAlignment", 0);  // the values start in one column
            uc::ue::SetBool(line.widget, "bAlignArrows", false);
            for (const char* arrow : {"img_Prev", "img_Next"}) {
                uint32_t image = uc::ue::Clone(call.ctx, Get<uint32_t>(option, arrow), call.frame);
                if (image) uc::ue::Repoint(image, option, line.widget);
                uc::ue::Set(line.widget, arrow, image);
            }
            Invoke(call.ctx, line.widget, "SetCaption", {{"NewCaption", Said(row.name)}});
            Invoke(call.ctx, line.widget, "SetHint", {{"NewHint", Said(row.hint)}});
            line.first = row.get();
        } else {
            if (button) line.widget = Button(call, button, call.object, row.name, row.hint);
            if (!line.widget) continue;
        }
        Invoke(call.ctx, panel, "AddItem", {{"Comp", line.widget}});
        if (row.values) Fill(call.ctx, line);
        o->lines.push_back(std::move(line));
    }
}

void LoadSettings(ScriptCall& call) {
    Open* o = Ours(call.object);
    if (!o) return call.Original();
    bool defaults = uc::ue::GetBool(call.object, "bRestoreDefaults");
    {
        std::lock_guard lock(app::UiLock());
        if (defaults) {
            for (Line& l : o->lines) {
                if (l.row.values && l.row.key < 0) l.row.set(l.row.original);
                if (l.row.key >= 0) uc::keys::Restore(size_t(l.row.key));
            }
        }
    }
    for (Line& l : o->lines) {
        if (!l.row.values) continue;
        if (l.row.key >= 0) Fill(call.ctx, l);
        Show(call.ctx, l);
    }
    uc::ue::SetBool(call.object, "bDirty", false);
    Invoke(call.ctx, call.object, "InternalOnChange", {{"Sender", Get<uint32_t>(call.object, "pnl_Options")}});
}

void CancelChanges(ScriptCall& call) {
    if (Open* o = Ours(call.object)) {
        std::lock_guard lock(app::UiLock());
        // the preset is what the other rows make it
        for (Line& l : o->lines)
            if (l.row.values && l.row.key < 0 && std::strcmp(l.row.name, "PRESET")) l.row.set(l.first);
    }
    call.Original();
}

void SaveSettings(ScriptCall& call) {
    Open* o = Ours(call.object);
    if (!o) return call.Original();
    Closed(o->page);
    uc::ue::SetBool(call.object, "bDirty", false);
}

// the footer's A button names what it does for the row in focus: ours are all like the page's own list of values
void InternalOnChange(ScriptCall& call) {
    Open* o = Ours(call.object);
    if (!o) return call.Original();
    uint32_t sender = call.Arg<uint32_t>("Sender"), panel = Get<uint32_t>(call.object, "pnl_Options");
    uint32_t row = sender == panel ? Invoke(call.ctx, panel, "GetFocusedControl") : sender;
    uint32_t own = Get<uint32_t>(call.object, "txt_Gore");
    uc::ue::Set(call.object, "txt_Gore", row);
    call.Original();
    uc::ue::Set(call.object, "txt_Gore", own);
    auto line = std::find_if(o->lines.begin(), o->lines.end(), [&](const Line& l) { return l.widget == row; });
    if (line == o->lines.end() || (line->row.values && line->row.key < 0)) return;
    uint32_t footer = Get<uint32_t>(call.object, "ftr_ControlPanel"), buttons = Get<uint32_t>(footer, "pnl_Button");
    Invoke(call.ctx, buttons, "SetButtonCaption", {{"xCode", kButtonA}, {"NewCaption", Said("SELECT")}});
}

void ValueChange(ScriptCall& call) {
    call.Original();
    Open* o = Ours(call.object);
    if (!o) return;
    uint32_t sender = call.Arg<uint32_t>("Sender");
    for (Line& l : o->lines) {
        if (l.widget != sender || !l.row.values || l.row.key >= 0) continue;
        int index = int(Invoke(call.ctx, sender, "GetIndex"));
        if (index < 0 || index == l.row.get()) return;
        {
            std::lock_guard lock(app::UiLock());
            l.row.set(index);
        }
        // a preset moves the rows below it, and they make it Custom
        for (Line& other : o->lines)
            if (other.row.values && other.row.key < 0 && (&other != &l || l.row.get() != index)) Show(call.ctx, other);
        return;
    }
}

// a button's click closes the page's animation first, then opens what was chosen
void CloseComplete(ScriptCall& call) {
    call.Original();
    Open* o = Ours(call.object);
    uint32_t selected = Get<uint32_t>(call.object, "Selected");
    if (!o || !selected) return;
    for (const Line& l : o->lines)
        if (l.widget == selected && l.row.opens != Page::Count) return OpenPage(call.ctx, call.object, l.row.opens);
}

void ListenFor(X86Context& ctx, uint32_t page, Open& o, int line) {
    g_binding = line;
    g_binding_page = page;
    g_released = false;
    g_binding_until = GetTickCount64() + 8000;
    Invoke(ctx, o.lines[size_t(line)].widget, "Clear");
    Invoke(ctx, o.lines[size_t(line)].widget, "AddItem", {{"NewItem", Said("PRESS A KEY")}});
    Invoke(ctx, o.lines[size_t(line)].widget, "SetIndex", {{"NewIndex", 0}, {"bQuiet", true}});
}

void AClicked(ScriptCall& call) {
    Open* o = Ours(call.object);
    if (!o) return call.Original();
    uint32_t row = Invoke(call.ctx, Get<uint32_t>(call.object, "pnl_Options"), "GetFocusedControl");
    for (size_t i = 0; i < o->lines.size(); i++) {
        Line& l = o->lines[i];
        if (l.widget != row) continue;
        if (!l.row.values) return call.Original();  // a button's own click
        int n = int(l.row.values().size());
        if (l.row.key >= 0) ListenFor(call.ctx, call.object, *o, int(i));
        else if (n > 1) Invoke(call.ctx, l.widget, "SetIndex", {{"NewIndex", (l.row.get() + 1) % n}});
        break;
    }
    W32(call.result, 1);
}

// while a row waits for a key the page's own keys do nothing
void Controller(ScriptCall& call) {
    if (g_binding >= 0 && call.object == g_binding_page) {
        W32(call.result, 1);
        return;
    }
    call.Original();
}

// the Options page, with its new last button
void MainOptions(ScriptCall& call) {
    uint32_t page = call.object;
    uint32_t b = Button(call, Get<uint32_t>(page, "btn_Rename"), page, "RECOMP SETTINGS",
                        "DISPLAY, GRAPHICS AND CONTROLS OF THIS PORT");
    call.Original();
    if (b) Invoke(call.ctx, Get<uint32_t>(page, "pnl_Options"), "AddItem", {{"Comp", b}});
    g_button = b;
    g_button_page = page;
    LOG_FIRST(3, "uc: settings button %08X on page %08X, rename %08X", b, page, Get<uint32_t>(page, "btn_Rename"));
}
void MainClosed(ScriptCall& call) {
    call.Original();
    if (g_button && call.object == g_button_page && Get<uint32_t>(call.object, "Selected") == g_button)
        OpenPage(call.ctx, call.object, Page::Hub);
}

const bool g_hooked = [] {
    using uc::ue::Hook;
    Hook("UC2Settings_Main", "InitOptions", MainOptions);
    Hook("UC2Settings_Main", "CloseComplete", MainClosed);
    Hook("UC2Settings_PageBase", "InitPageTitle", InitPageTitle);
    Hook("UC2Settings_PageBase", "CancelChanges", CancelChanges);
    Hook("UC2Settings_Gameplay", "InitOptions", InitOptions);
    Hook("UC2Settings_Gameplay", "LoadSettings", LoadSettings);
    Hook("UC2Settings_Gameplay", "SaveSettings", SaveSettings);
    Hook("UC2Settings_Gameplay", "InternalOnChange", InternalOnChange);
    Hook("UC2Settings_Gameplay", "ValueChange", ValueChange);
    Hook("UC2PageBase", "CloseComplete", CloseComplete);
    Hook("UC2PageBase", "SetGamerTag", [](ScriptCall& call) {
        call.Original();
        NoAccount(call.object);
    });
    Hook("UC2NetworkMain", "UIXLogon", NoSignIn);
    Hook("InGame_MainMenu", "UIXLogon", NoSignIn);
    Hook("UC2PageBase", "AClicked", AClicked);
    Hook("UC2PageBase", "InternalOnXControllerEvent", Controller);
    return true;
}();

}  // namespace

void uc::MenuTick(X86Context& ctx, uint32_t viewport) {
    uint32_t controller = Get<uint32_t>(viewport, "GUIController");
    if (uint32_t page = controller ? Get<uint32_t>(controller, "ActivePage") : 0) NoAccount(page);  // the first page is made before its script is taken over
    for (auto it = g_pages.begin(); it != g_pages.end();) {  // the brightness row's reference picture
        uint32_t page = it->first;
        ++it;  // Ours drops a page that is gone
        Open* o = Ours(page);
        if (!o || o->page != Page::Graphics || Get<uint8_t>(page, "MenuState") != 2) continue;
        for (const Line& l : o->lines)
            if (!std::strcmp(l.row.name, kBrightness) && Get<uint8_t>(l.widget, "MenuState") == 2) g_reference_ms = GetTickCount64();
        break;
    }
    if (g_binding < 0) return;
    Open* o = Ours(g_binding_page);
    if (!o || size_t(g_binding) >= o->lines.size()) {
        g_binding = -1;
        return;
    }
    int key = keys::PressedKey();
    if (!g_released) {  // the key that chose the row
        g_released = key == 0;
        return;
    }
    if (!key && GetTickCount64() < g_binding_until) return;
    Line& l = o->lines[size_t(g_binding)];
    if (key && key != VK_ESCAPE) keys::Bind(size_t(l.row.key), key);
    g_binding = -1;
    for (Line& line : o->lines) {  // a key another row had has left it
        if (line.row.key < 0) continue;
        Fill(ctx, line);
        Show(ctx, line);
    }
}
