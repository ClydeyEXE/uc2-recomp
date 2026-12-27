#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#pragma comment(lib, "gdiplus")

#include "common/language.h"
#include "common/mouse_keyboard.h"
#include "common/options.h"
#include "common/prompts.h"
#include "game/movies.h"
#include "game/uobject.h"
using namespace kernel;
namespace gp = Gdiplus;

namespace uc::prompts {

namespace {

constexpr const char* kFont = "Controller_Buttons_LG";
constexpr uint32_t kCharacters = 0x2C;  // of a Font: the array of {u, v, width, height, texture}, 20 bytes each
constexpr uint32_t kSide = 256;         // the texture's, and a letter's place is in its pixels
constexpr int kScale = 4;               // ours is so much larger
constexpr uint32_t kDxt3 = 0x0E;
enum Id : uint32_t { kLetters = 1, kWhite, kBlack };  // the pictures: the font's, and each of the scoreboard's buttons
constexpr uint32_t kButtonSide = 32;

// the font's letter, the action that is its button in a match, and what does the same in a menu; no name: what the
// action's own keys do there
struct Symbol {
    char letter;
    const char* action;
    const char* menu;
};
constexpr const char* kPlus = "+";
constexpr Symbol kSymbols[] = {
    {'A', "jump", "Enter"},      {'B', "melee", "Escape"},      {'X', "combo", nullptr},   {'Y', "next_weapon", nullptr},
    {'b', "camera", nullptr},    {'c', "taunt", nullptr},       {'l', "alt_fire", "PageUp"}, {'r', "fire", "PageDown"},
    {'7', "dpad_up", "Up"},      {'3', "dpad_down", "Down"},    {'1', "dpad_left", "Left"}, {'5', "dpad_right", "Right"},
    {'>', "pause", "Home"},      {'<', "scores", nullptr},      {'L', "*move", "Arrows"},  {'R', "*look", "Mouse"},
    {'+', kPlus, kPlus},  // between two that are pressed together: a finishing move's "l+r"
};
constexpr size_t kCount = std::size(kSymbols);

struct Place {
    int u = 0, v = 0, w = 0, h = 0;
    bool operator==(const Place&) const = default;
};
using Places = std::array<Place, kCount>;
std::mutex g_lock;
Places g_places;
std::atomic<uint32_t> g_epoch{1}, g_font_version{0};

std::string First(const std::string& id, bool menu) {
    size_t n;
    const keys::Action* actions = keys::Actions(&n);
    for (size_t i = 0; i < n; i++) {
        if (id != actions[i].id) continue;
        std::string list = keys::Binding(i);
        for (size_t at = 0; at < list.size();) {
            size_t end = std::min(list.find(',', at), list.size());
            std::string key = list.substr(at, end - at);
            // in menus these have uses of their own
            if (!menu || (key != "LMB" && key != "RMB" && key.rfind("Wheel", 0))) return key;
            at = end + 1;
        }
    }
    return "-";
}

// what is on the screen where a symbol's keys depend on it
enum State { kPlay, kPowers, kTaunts, kMenu, kPad, kStates };
State Now() {
    if (!keys::KeyboardActive()) return kPad;
    if (MenuShown()) return kMenu;
    keys::Showing showing = keys::NowShowing();
    if (keys::Finishing() || showing == keys::Showing::Nothing) return kPlay;
    return showing == keys::Showing::Taunts ? kTaunts : kPowers;
}

std::string Label(const Symbol& s, State state) {
    bool menu = state == kMenu;
    if (menu && s.menu) return s.menu;
    if (state == kPowers) {  // the open power menu: the mouse button of the side it is on
        if (s.letter == 'l') return "LMB";
        if (s.letter == 'r') return "RMB";
    }
    if (state == kTaunts) {
        if (s.letter == '7') return "Wheel Up";
        if (s.letter == '3') return "Wheel Down";
        if (s.letter == '5') return First("taunt", false);
    } else if (!menu) {  // a finishing move asks for directions, and takes the stick's as well as the d-pad's
        constexpr std::pair<char, const char*> kWays[] = {
            {'7', "move_forward"}, {'3', "move_back"}, {'1', "strafe_left"}, {'5', "strafe_right"}};
        for (auto [letter, action] : kWays)
            if (s.letter == letter) return First(action, false);
    }
    if (s.action == kPlus) return kPlus;
    if (!std::strcmp(s.action, "*look")) return "Mouse";
    if (std::strcmp(s.action, "*move")) return First(s.action, menu);
    return "Move:" + First("move_forward", false) + "," + First("strafe_left", false) + "," + First("move_back", false) +
           "," + First("strafe_right", false);
}

const wchar_t* Short(const std::string& name) {
    static const std::map<std::string, const wchar_t*> list = {
        {"Escape", L"ESC"}, {"Enter", L"ENTER"}, {"Space", L"SPACE"}, {"Backspace", L"BKSP"}, {"CapsLock", L"CAPS"},
        {"Insert", L"INS"}, {"Delete", L"DEL"}, {"PageUp", L"PGUP"}, {"PageDown", L"PGDN"}, {"NumpadPlus", L"NUM+"},
        {"NumpadMinus", L"NUM-"}, {"NumpadStar", L"NUM*"}, {"NumpadSlash", L"NUM/"}, {"NumpadPeriod", L"NUM."},
        {"Backtick", L"`"}, {"Minus", L"-"}, {"Equals", L"="}, {"LBracket", L"["}, {"RBracket", L"]"},
        {"Backslash", L"\\"}, {"Semicolon", L";"}, {"Quote", L"'"}, {"Comma", L","}, {"Period", L"."}, {"Slash", L"/"}};
    static thread_local std::wstring text;
    std::string cap;
    if (auto it = list.find(name); it != list.end())
        for (const wchar_t* c = it->second; *c; c++) cap += char(*c);
    else
        for (char c : name.rfind("Numpad", 0) ? name : "NUM" + name.substr(6)) cap += char(std::toupper(c));
    text.clear();
    for (char c : language::Guest(language::Text(cap + "|cap"))) text += wchar_t(uint8_t(c));  // the letters used are Latin-1's
    return text.c_str();
}

struct Painter {
    gp::Graphics& g;
    gp::Color white{255, 236, 240, 240}, line{255, 176, 186, 188}, body{255, 34, 42, 46}, lit{255, 64, 224, 200};

    static void Round(gp::GraphicsPath& p, gp::RectF r, float a) {
        a *= 2;
        p.AddArc(r.X, r.Y, a, a, 180, 90);
        p.AddArc(r.GetRight() - a, r.Y, a, a, 270, 90);
        p.AddArc(r.GetRight() - a, r.GetBottom() - a, a, a, 0, 90);
        p.AddArc(r.X, r.GetBottom() - a, a, a, 90, 90);
        p.CloseFigure();
    }
    void Box(gp::RectF r, float radius, float pen) {
        gp::GraphicsPath p;
        Round(p, r, radius);
        gp::SolidBrush fill(body);
        gp::Pen edge(line, pen);
        g.FillPath(&fill, &p);
        g.DrawPath(&edge, &p);
    }
    // as large as fits
    void Text(const wchar_t* text, gp::RectF r) {
        gp::GraphicsPath p;
        gp::FontFamily family(L"Segoe UI"), other(L"Arial");
        p.AddString(text, -1, family.IsAvailable() ? &family : &other, gp::FontStyleBold, 100, gp::PointF(0, 0), nullptr);
        gp::RectF b;
        p.GetBounds(&b);
        if (b.Width < 1 || b.Height < 1) return;
        float k = std::min(r.Width / b.Width, r.Height / std::max(b.Height, 70.0f));
        gp::Matrix m;
        m.Translate(r.X + r.Width / 2, r.Y + r.Height / 2);
        m.Scale(k, k);
        m.Translate(-b.X - b.Width / 2, -b.Y - b.Height / 2);
        p.Transform(&m);
        gp::SolidBrush brush(white);
        g.FillPath(&brush, &p);
    }
    void Arrow(gp::RectF r, int turn) {  // up, then clockwise
        float s = std::min(r.Width, r.Height) / 2;
        gp::PointF pts[] = {{0, -0.62f}, {0.58f, 0.02f}, {0.2f, 0.02f}, {0.2f, 0.6f}, {-0.2f, 0.6f}, {-0.2f, 0.02f}, {-0.58f, 0.02f}};
        gp::Matrix m;
        m.Translate(r.X + r.Width / 2, r.Y + r.Height / 2);
        m.Rotate(90.0f * float(turn));
        m.Scale(s, s);
        m.TransformPoints(pts, int(std::size(pts)));
        gp::SolidBrush brush(white);
        g.FillPolygon(&brush, pts, int(std::size(pts)));
    }
    void Return(gp::RectF r) {
        gp::Pen pen(white, r.Width * 0.09f);
        gp::PointF pts[] = {{r.X + r.Width * 0.72f, r.Y + r.Height * 0.27f}, {r.X + r.Width * 0.72f, r.Y + r.Height * 0.58f},
                            {r.X + r.Width * 0.42f, r.Y + r.Height * 0.58f}};
        g.DrawLines(&pen, pts, 3);
        gp::PointF head[] = {{r.X + r.Width * 0.2f, r.Y + r.Height * 0.58f}, {r.X + r.Width * 0.46f, r.Y + r.Height * 0.39f},
                             {r.X + r.Width * 0.46f, r.Y + r.Height * 0.77f}};
        gp::SolidBrush brush(white);
        g.FillPolygon(&brush, head, 3);
    }
    void Mouse(gp::RectF r, const std::string& what) {
        gp::RectF b(r.X + r.Width * 0.2f, r.Y, r.Width * 0.6f, r.Height);
        float top = b.Height * 0.42f, pen = r.Width * 0.035f;
        gp::GraphicsPath p;
        Round(p, b, b.Width * 0.46f);
        gp::SolidBrush fill(body), on(lit);
        gp::Pen edge(line, pen);
        g.FillPath(&fill, &p);
        g.SetClip(&p);
        if (what == "LMB") g.FillRectangle(&on, gp::RectF(b.X, b.Y, b.Width / 2, top));
        if (what == "RMB") g.FillRectangle(&on, gp::RectF(b.X + b.Width / 2, b.Y, b.Width / 2, top));
        g.ResetClip();
        g.DrawPath(&edge, &p);
        float x = b.X + b.Width / 2, y = b.Y + top;
        if (what == "Mouse") {  // moved every way
            gp::RectF a(b.X + b.Width * 0.12f, y - b.Height * 0.12f, b.Width * 0.76f, b.Height * 0.44f);
            gp::Pen arrows(white, pen * 1.7f);
            arrows.SetStartCap(gp::LineCapArrowAnchor);
            arrows.SetEndCap(gp::LineCapArrowAnchor);
            g.DrawLine(&arrows, a.X, a.Y + a.Height / 2, a.GetRight(), a.Y + a.Height / 2);
            g.DrawLine(&arrows, x, a.Y, x, a.GetBottom());
            return;
        }
        g.DrawLine(&edge, b.X, y, b.GetRight(), y);
        g.DrawLine(&edge, x, b.Y, x, y);
        if (what == "LMB" || what == "RMB") return;
        if (what.size() == 6) return Text(what == "Mouse4" ? L"4" : L"5", {b.X, y + b.Height * 0.08f, b.Width, b.Height * 0.36f});
        // the wheel, or the middle button
        gp::RectF wheel(x - b.Width * 0.13f, b.Y + b.Height * 0.1f, b.Width * 0.26f, top * 0.68f);
        gp::GraphicsPath w;
        Round(w, wheel, wheel.Width * 0.49f);
        g.FillPath(&on, &w);
        gp::RectF at(b.X, y + b.Height * 0.06f, b.Width, b.Height * 0.42f);
        if (what == "Wheel Up") Arrow(at, 0);
        if (what == "Wheel Down") Arrow(at, 2);
    }
    void Key(const std::string& name, gp::RectF r) {
        static const std::map<std::string, int> arrows = {{"Up", 0}, {"Right", 1}, {"Down", 2}, {"Left", 3}};
        if (name == "LMB" || name == "RMB" || name == "MMB" || name.rfind("Mouse", 0) == 0 || name.rfind("Wheel", 0) == 0)
            return Mouse(r, name);
        if (name == kPlus) {
            gp::Pen pen(white, r.Width * 0.2f);
            float x = r.X + r.Width / 2, y = r.Y + r.Height / 2, half = r.Width * 0.42f;
            g.DrawLine(&pen, x - half, y, x + half, y);
            g.DrawLine(&pen, x, y - half, x, y + half);
            return;
        }
        if (name == "Arrows") return Four({"Up", "Left", "Down", "Right"}, r);
        if (name.rfind("Move:", 0) == 0) {
            std::array<std::string, 4> four;
            size_t at = 5;
            for (std::string& key : four) {
                size_t end = std::min(name.find(',', at), name.size());
                key = name.substr(std::min(at, name.size()), end - std::min(at, end));
                at = end + 1;
            }
            return Four(four, r);
        }
        Box(r, r.Width * 0.18f, std::max(r.Width * 0.045f, 2.0f));
        auto arrow = arrows.find(name);
        if (arrow != arrows.end()) return Arrow(r, arrow->second);
        if (name == "Enter") return Return(r);
        const wchar_t* text = Short(name);
        float in = std::wcslen(text) > 3 ? 0.09f : 0.17f;
        gp::RectF inner(r.X + r.Width * in, r.Y + r.Height * 0.22f, r.Width * (1 - 2 * in), r.Height * 0.56f);
        Text(text, inner);
    }
    // a controller's shoulder button, where the console's had its white and black ones
    void Shoulder(const wchar_t* text, gp::RectF r) {
        gp::RectF b(r.X, r.Y + r.Height * 0.19f, r.Width, r.Height * 0.62f);
        Box(b, b.Height * 0.3f, std::max(r.Width * 0.045f, 2.0f));
        Text(text, {b.X + b.Width * 0.18f, b.Y + b.Height * 0.2f, b.Width * 0.64f, b.Height * 0.6f});
    }
    // forward, left, back, right as they lie on a keyboard
    void Four(const std::array<std::string, 4>& keys, gp::RectF r) {
        float s = r.Width * 0.32f, gap = r.Width * 0.02f, y = r.Y + r.Height / 2;
        Key(keys[0], {r.X + s + gap, y - s - gap / 2, s, s});
        for (int i = 0; i < 3; i++) Key(keys[size_t(i + 1)], {r.X + (s + gap) * float(i), y + gap / 2, s, s});
    }
};

// of a button's texture the disc fills the middle two thirds
constexpr Place kAlone{4, 4, 24, 24};

// the font's own texture, for the letters a controller keeps
std::vector<uint8_t> g_font;  // premultiplied BGRA, under g_lock

void KeepFont(const uint8_t* bytes) {
    std::vector<uint8_t> out(size_t(kSide) * kSide * 4);
    for (uint32_t y = 0; y < kSide; y++)
        for (uint32_t x = 0; x < kSide; x++) {
            const uint8_t* block = bytes + (y / 4 * (kSide / 4) + x / 4) * 16;
            int a = (block[y % 4 * 2 + x % 4 / 2] >> (x % 2 * 4) & 15) * 17;
            int c0 = block[8] | block[9] << 8, c1 = block[10] | block[11] << 8, pick = block[12 + y % 4] >> (x % 4 * 2) & 3;
            uint8_t* to = &out[(size_t(y) * kSide + x) * 4];
            auto mix = [&](int from, int bits) {
                int top = (1 << bits) - 1, p = (c0 >> from & top) * 255 / top, q = (c1 >> from & top) * 255 / top;
                int v = pick == 0 ? p : pick == 1 ? q : pick == 2 ? (2 * p + q) / 3 : (p + 2 * q) / 3;
                return uint8_t(v * a / 255);
            };
            to[0] = mix(0, 5), to[1] = mix(5, 6), to[2] = mix(11, 5), to[3] = uint8_t(a);
        }
    std::lock_guard lock(g_lock);
    if (out == g_font) return;
    g_font = std::move(out);
    g_font_version++;
}

void Paint(const Places* places, const char* alone, State state, app::Picture& out) {
    static const ULONG_PTR started = [] {
        ULONG_PTR token = 0;
        gp::GdiplusStartupInput input;
        gp::GdiplusStartup(&token, &input, nullptr);
        return token;
    }();
    (void)started;
    const int kSize = int(places ? kSide : kButtonSide) * kScale;
    gp::Bitmap bmp(kSize, kSize, PixelFormat32bppARGB);
    {
        gp::Graphics g(&bmp);
        g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(gp::PixelOffsetModeHalf);
        g.Clear(gp::Color(0, 0, 0, 0));
        Painter paint{g};
        if (state == kPad && places) {
            std::vector<uint8_t> font;
            {
                std::lock_guard lock(g_lock);
                font = g_font;
            }
            gp::Bitmap own(kSide, kSide, kSide * 4, PixelFormat32bppPARGB, font.data());
            g.SetInterpolationMode(gp::InterpolationModeHighQualityBilinear);
            g.DrawImage(&own, gp::Rect(0, 0, kSize, kSize), 0, 0, kSide, kSide, gp::UnitPixel);
        }
        for (size_t i = 0; i < kCount; i++) {
            const Place& p = places ? (*places)[i] : kAlone;
            if (!p.w || (alone && *alone != kSymbols[i].letter)) continue;
            float w = float(p.w * kScale), h = float(p.h * kScale), s = std::min(w, h) - (alone ? 0 : 7.5f * kScale);  // the places overlap
            if (state == kPad) {
                bool left = kSymbols[i].letter == 'c';
                if (!left && kSymbols[i].letter != 'b') continue;
                gp::RectF at(float(p.u * kScale) + (w - s) / 2, float(p.v * kScale) + (h - s) / 2, s, s);
                g.SetCompositingMode(gp::CompositingModeSourceCopy);
                gp::SolidBrush none(gp::Color(0, 0, 0, 0));
                g.FillRectangle(&none, gp::RectF(float(p.u * kScale), float(p.v * kScale), w, h));
                g.SetCompositingMode(gp::CompositingModeSourceOver);
                paint.Shoulder(left ? L"LB" : L"RB", at);
                continue;
            }
            paint.Key(Label(kSymbols[i], state),
                      {float(p.u * kScale) + (w - s) / 2, float(p.v * kScale) + (h - s) / 2, s, s});
        }
    }
    out.w = out.h = uint32_t(kSize);
    out.bgra.resize(size_t(kSize) * kSize * 4);
    gp::Rect all(0, 0, kSize, kSize);
    gp::BitmapData data;
    if (bmp.LockBits(&all, gp::ImageLockModeRead, PixelFormat32bppARGB, &data) != gp::Ok) return;
    for (int y = 0; y < kSize; y++)
        std::memcpy(&out.bgra[size_t(y) * kSize * 4], static_cast<uint8_t*>(data.Scan0) + ptrdiff_t(y) * data.Stride, size_t(kSize) * 4);
    bmp.UnlockBits(&data);
}

}  // namespace

void Tick() {
    static uint32_t font = 0;
    static ULONGLONG looked = 0;
    auto is = [](uint32_t o) { return ue::Alive(o) && !std::strcmp(ue::Name(o), kFont) && !std::strcmp(ue::Name(ue::Class(o)), "Font"); };
    if (!is(font)) {
        font = 0;
        ULONGLONG now = GetTickCount64();
        if (now - looked < 1000) return;
        looked = now;
        for (uint32_t i = 0; i < ue::ObjectCount() && !font; i++)
            if (uint32_t o = ue::Object(i); is(o)) font = o;
        if (!font) return;
    }
    static ULONGLONG read = 0;
    if (ULONGLONG now = GetTickCount64(); now - read < 100) return;
    else read = now;
    uint32_t list = R32(font + kCharacters), count = R32(font + kCharacters + 4);
    Places places;
    for (size_t i = 0; i < kCount; i++) {
        uint32_t letter = uint8_t(kSymbols[i].letter);
        if (!list || letter >= count) continue;
        const int* c = ue::At<int>(list + letter * 20);
        Place p{c[0], c[1], c[2], c[3]};
        if (p.u >= 0 && p.v >= 0 && p.w > 0 && p.h > 0 && p.u + p.w <= int(kSide) && p.v + p.h <= int(kSide)) places[i] = p;
    }
    std::lock_guard lock(g_lock);
    if (places == g_places) return;
    g_places = places;
    g_epoch++;
}

uint32_t Epoch() { return g_epoch; }

// the scoreboard's white or black button: a grey disc, clear in the corners and solid out to a third of the side
static uint32_t ClaimButton(const uint8_t* bytes) {
    auto alpha = [&](int x, int y) {
        const uint8_t* block = bytes + (y / 4 * int(kButtonSide / 4) + x / 4) * 16;
        return block[y % 4 * 2 + x % 4 / 2] >> (x % 2 * 4) & 15;
    };
    constexpr int kMiddle = int(kButtonSide) / 2;
    for (int y = 0; y < int(kButtonSide); y++)
        for (int x = 0; x < int(kButtonSide); x++) {
            int dx = 2 * (x - kMiddle) + 1, dy = 2 * (y - kMiddle) + 1, d = dx * dx + dy * dy;
            if (d < 18 * 18 && alpha(x, y) < 13) return 0;
            if (d > 32 * 32 && alpha(x, y) > 2) return 0;
        }
    int sum = 0;
    for (int y = 3; y < 5; y++)
        for (int x = 3; x < 5; x++) {
            const uint8_t* c = bytes + (y * int(kButtonSide / 4) + x) * 16 + 8;
            for (int k = 0; k < 2; k++) {
                int v = c[k * 2] | c[k * 2 + 1] << 8, r = v >> 11, g = (v >> 5 & 63) / 2, b = v & 31;
                if (std::max({r, g, b}) - std::min({r, g, b}) > 3) return 0;
                sum += g;
            }
        }
    return sum / 8 > 22 ? kWhite : sum / 8 < 14 ? kBlack : 0;
}

// the font is known by what it shows where it has its letters: a green A, a red B, a blue X and a yellow Y
uint32_t Claim(uint32_t format, uint32_t w, uint32_t h, const uint8_t* bytes) {
    if (format == kDxt3 && w == kButtonSide && h == kButtonSide) {
        uint32_t id = ClaimButton(bytes);
        if (id) LOG_FIRST(8, "uc: a %s button's texture", id == kWhite ? "white" : "black");
        return id;
    }
    if (format != kDxt3 || w != kSide || h != kSide) return 0;
    Places places;
    {
        std::lock_guard lock(g_lock);
        places = g_places;
    }
    int rgb[4][3] = {};
    for (int i = 0; i < 4; i++) {
        const Place& p = places[size_t(i)];
        if (!p.w) return 0;
        for (int y = (p.v + 3) / 4; y < (p.v + p.h) / 4; y++)
            for (int x = (p.u + 3) / 4; x < (p.u + p.w) / 4; x++) {
                const uint8_t* block = bytes + (size_t(y) * (kSide / 4) + size_t(x)) * 16 + 8;
                for (int k = 0; k < 2; k++) {
                    int c = block[k * 2] | block[k * 2 + 1] << 8;
                    rgb[i][0] += c >> 11, rgb[i][1] += (c >> 5 & 63) / 2, rgb[i][2] += c & 31;
                }
            }
    }
    auto over = [](int a, int b) { return a * 2 > b * 3; };  // by half
    const auto &a = rgb[0], &b = rgb[1], &x = rgb[2], &y = rgb[3];
    bool font = over(a[1], a[0]) && over(a[1], a[2]) && over(b[0], b[1]) && over(b[0], b[2]) && over(x[2], x[0]) &&
           x[2] > x[1] && over(y[0], y[2]) && over(y[1], y[2]);
    if (font) KeepFont(bytes);
    return font ? kLetters : 0;
}

const app::Picture* Picture(uint32_t id, uint32_t* version) {
    if (!id || id > app::kPictures) return nullptr;
    struct Made {
        app::Picture picture;
        uint32_t version = 0, epoch = 0, revision = 0, font = 0;
    };
    static Made all[app::kPictures][kStates];
    static uint32_t count = 0;
    // all at once, so that none is made in the middle of a fight
    for (int state = 0; state < kStates; state++) {
        Made& m = all[id - 1][state];
        if (m.version && m.epoch == g_epoch && m.revision == keys::BindRevision() && m.font == g_font_version) continue;
        m.epoch = g_epoch;
        m.revision = keys::BindRevision();
        m.font = g_font_version;
        Places places;
        {
            std::lock_guard lock(g_lock);
            places = g_places;
        }
        if (id == kLetters) Paint(&places, nullptr, State(state), m.picture);
        else Paint(nullptr, id == kWhite ? "c" : "b", State(state), m.picture);
        m.version = ++count;
    }
    const Made& m = all[id - 1][Now()];
    *version = m.version;
    return &m.picture;
}

}  // namespace uc::prompts
