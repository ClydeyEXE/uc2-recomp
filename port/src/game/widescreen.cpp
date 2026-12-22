// Widescreen: the scene seen wider (Hor+), the HUD and menus kept in shape. From src/recomp_manual.c, for any width.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "common/options.h"
#include "game/movies.h"
#include "game/view.h"
#include "xdk/hle.h"
using namespace kernel;

namespace {

constexpr float kWidth = 640, kHeight = 480;
constexpr uint32_t kPixelShape = 0x467DE4;  // the game's own pixel shape, 0.909
constexpr uint32_t kHudFlush = 0x135302;    // return addresses of the canvas flush: the match HUD,
constexpr uint32_t kAimFlush = 0x9A173;     // the first person crosshair,
constexpr uint32_t kMenuFlush = 0x135340;   // menus and the title screen,
constexpr uint32_t kSplitFlush = 0xC8A20;   // and those over a split screen
constexpr int kMaxQuads = 4096;
constexpr float kTouch = 2, kHalfTouch = 8;  // pixels apart that still count as one widget; in half a screen's HUD
constexpr int kVertex = 6;   // floats: x y z colour u v

template <class T>
T* At(uint32_t va) { return reinterpret_cast<T*>(g_base + va); }

// a full screen movie is a 4:3 picture, shown as one
bool Wide() { return uc::Wide() && !uc::MoviePlaying(); }
float CanvasWidth() { return kHeight * uc::Aspect(); }

std::atomic<ULONGLONG> g_menu_ms{0};  // a menu was last drawn

struct Quad {
    float* v;
    float x0, x1, y0, y1;
    int up;
};

int Root(Quad* q, int i) {
    while (q[i].up != i) i = q[i].up = q[q[i].up].up;
    return i;
}

// Quads that touch are one widget (a string, the health bar, the scoreboard): it stays on the left, or moves to the
// middle or the right edge, by which third its middle is in
void Spread(Quad* q, int n, float extra, float touch) {
    static float bx0[kMaxQuads], bx1[kMaxQuads], by0[kMaxQuads], by1[kMaxQuads];
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (q[i].x0 <= q[j].x1 + touch && q[j].x0 <= q[i].x1 + touch && q[i].y0 <= q[j].y1 + kTouch &&
                q[j].y0 <= q[i].y1 + kTouch) {
                int a = Root(q, i), b = Root(q, j);
                if (a != b) q[a].up = b;
            }
    for (int i = 0; i < n; i++) {
        bx0[i] = by0[i] = 1e9f;
        bx1[i] = by1[i] = -1e9f;
    }
    for (int i = 0; i < n; i++) {
        int r = Root(q, i);
        bx0[r] = std::min(bx0[r], q[i].x0);
        bx1[r] = std::max(bx1[r], q[i].x1);
        by0[r] = std::min(by0[r], q[i].y0);
        by1[r] = std::max(by1[r], q[i].y1);
    }
    constexpr float kThird = kWidth / 3;
    for (int i = 0; i < n; i++) {
        int r = Root(q, i);
        float middle = (bx0[r] + bx1[r]) * 0.5f, dx;
        if (bx1[r] - bx0[r] > 400) dx = extra * 0.5f;
        // a line of text set against the right margin: kill messages
        else if (by1[r] - by0[r] <= 40 && bx1[r] >= 582 && bx1[r] <= 600) dx = extra;
        // between the top and bottom strips: with the crosshair, unless wholly in an outer third
        else if (by0[r] >= 100 && by1[r] <= 420) dx = bx1[r] <= kThird ? 0 : bx0[r] >= 2 * kThird ? extra : extra * 0.5f;
        else dx = middle < kThird ? 0 : middle > 2 * kThird ? extra : extra * 0.5f;
        for (int k = 0; k < 4; k++) q[i].v[k * kVertex] += dx;
    }
}

// four mirrored quarters of the screen, meeting in its middle: the sniper scope, which stays round in the middle
bool Quarters(const float* v, int count) {
    if (count != 16) return false;
    auto is = [](float a, float b) { return std::fabs(a - b) < 1; };
    int middles = 0;
    for (int i = 0; i < count; i++) {
        float x = v[i * kVertex], y = v[i * kVertex + 1];
        if (!(is(x, 0) || is(x, kWidth / 2) || is(x, kWidth)) || !(is(y, 0) || is(y, kHeight / 2) || is(y, kHeight)))
            return false;
        middles += is(x, kWidth / 2) && is(y, kHeight / 2);
    }
    return middles == 4;
}

// one batch's vertices on the widened canvas; the quads left to spread go to quads
void Widen(float* v, int count, float width, bool centre, bool spread, Quad* quads, int& nq) {
    if (Quarters(v, count)) {
        for (int i = 0; i < count; i++) v[i * kVertex] += (width - kWidth) * 0.5f;
        return;
    }
    for (int i = 0; i < count; i++)  // the old right edge: full width bars, fades and tints
        if (v[i * kVertex] >= kWidth - 1.5f && v[i * kVertex] <= kWidth + 0.5f) v[i * kVertex] = width;
    if (centre) {
        int m = count % 4 == 0 ? 4 : count;  // quads, or the batch as one piece
        for (int i = 0; i < count; i += m) {
            bool edge = false;
            for (int k = 0; k < m; k++) edge |= v[(i + k) * kVertex] > kWidth + 0.5f || v[(i + k) * kVertex] < 0.5f;
            for (int k = 0; k < m && !edge; k++) v[(i + k) * kVertex] += (width - kWidth) * 0.5f;
        }
    }
    if (!spread || count % 4 != 0) return;
    for (int i = 0; i < count && nq < kMaxQuads; i += 4) {
        float* p = v + i * kVertex;
        Quad q{p, p[0], p[0], p[1], p[1], nq};
        for (int k = 1; k < 4; k++) {
            q.x0 = std::min(q.x0, p[k * kVertex]);
            q.x1 = std::max(q.x1, p[k * kVertex]);
            q.y0 = std::min(q.y0, p[k * kVertex + 1]);
            q.y1 = std::max(q.y1, p[k * kVertex + 1]);
        }
        if (q.x1 <= kWidth + 0.5f) quads[nq++] = q;
    }
}

// the game stops bars on the screen's edges at y 479, a row a TV's overscan hid
void CloseBottomRow(float* v, int count) {
    if (count % 4 != 0) return;
    for (int i = 0; i < count; i += 4) {
        bool edge = false;
        for (int k = 0; k < 4; k++) edge |= v[(i + k) * kVertex] <= 1.5f || v[(i + k) * kVertex] >= kWidth - 1.5f;
        for (int k = 0; k < 4 && edge; k++) {
            float& y = v[(i + k) * kVertex + 1];
            if (y >= kHeight - 4 && y < kHeight) y = kHeight;
        }
    }
}

}  // namespace

// The scene's perspective matrix: (out in eax; half FOV across, half FOV up, 1, aspect, near, far). Its caller, the
// scene set-up, inverts it, so the game's own culling follows the wider view.
X86_EXTERN_FUNC(__imp__sub_001379C0);
X86_FUNC(sub_001379C0) {
    uint32_t out = ctx.eax;
    float across = *At<float>(ctx.esp + 4), aspect = *At<float>(ctx.esp + 16);
    __imp__sub_001379C0(ctx, base);
    float shape = *At<float>(kPixelShape);
    // a full, half (two players) or quarter view; square targets are left as they are
    auto is = [&](float of) { return shape > 0 && std::fabs(aspect / shape / of - 1) < 0.01f; };
    if (!is(4.0f / 3) && !is(8.0f / 3) && !is(2.0f / 3)) return;
    float zoom = uc::ViewZoom(across);
    At<float>(out)[0] *= zoom;
    At<float>(out)[5] *= zoom;
    if (Wide()) At<float>(out)[0] *= 4.0f / 3 / uc::Aspect();
}

// The canvas's per frame update, (canvas in ecx): the matrices map the wider canvas onto the picture, while the script
// is still told 640, as most of the HUD and menus are placed in fixed pixels
X86_EXTERN_FUNC(__imp__sub_00099350);
X86_FUNC(sub_00099350) {
    uint32_t canvas = ctx.ecx;
    __imp__sub_00099350(ctx, base);
    uint32_t util = R32(canvas + 0xB4);
    if (!Wide() || !util || R32(canvas + 0x68) != 640) return;
    if (uint32_t h = R32(canvas + 0x6C); h != 480 && h != 240) return;  // the whole screen, or one of two players'
    float* to_screen = At<float>(util + 0x60);
    float* to_canvas = At<float>(util + 0x20);
    to_screen[0] = 2 / CanvasWidth();
    to_canvas[0] = 1 / to_screen[0];
    to_canvas[12] = -to_screen[12] / to_screen[0];
}

// The canvas's flush, (canvas utility): 64 byte batches at +0xC, their count at +0x10; +0xC and +0x10 of a batch are
// its vertices and how many
X86_EXTERN_FUNC(__imp__sub_00142960);
X86_FUNC(sub_00142960) {
    static Quad quads[kMaxQuads];
    uint32_t ret = R32(ctx.esp), util = R32(ctx.esp + 4);
    float scale = *At<float>(util + 0x60), width = CanvasWidth();
    int batches = int(R32(util + 0x10));
    uint32_t list = R32(util + 0xC);
    bool wide = Wide() && scale > 0 && std::fabs(2 / scale - width) < 1;
    ULONGLONG now = GetTickCount64();
    if (ret == kMenuFlush || ret == kSplitFlush)
        for (int e = 0; e < batches; e++)
            if (int(R32(list + e * 64 + 0x10)) > 0) g_menu_ms = now;
    // while a menu is drawn, the HUD's flush carries its pop-ups (Begin Match?), which belong with the menu
    bool menu = uc::MenuShown();
    bool spread = !menu && (ret == kHudFlush || ret == kAimFlush);
    bool centre = ret == kMenuFlush || ret == kSplitFlush || (menu && ret == kHudFlush);
    int nq = 0;
    for (int e = 0; e < batches; e++) {
        uint32_t at = R32(list + e * 64 + 0xC);
        int count = int(R32(list + e * 64 + 0x10));
        if (!at || count <= 0) continue;
        if (wide) Widen(At<float>(at), count, width, centre, spread, quads, nq);
        CloseBottomRow(At<float>(at), count);
    }
    bool half = std::fabs(*At<float>(util + 0x60 + 5 * 4)) > 1.5f * 2 / kHeight;  // one of two players'
    if (nq) Spread(quads, nq, width - kWidth, half ? kHalfTouch : kTouch);
    __imp__sub_00142960(ctx, base);
}

// Full screen movies (the logos, the attract loop, story scenes) live in \Movies, those inside menus in
// \Textures\Movies: the name last opened says which kind the decoder plays
namespace {
constexpr uint32_t kBootDecode = 0x2EE97;  // the boot code's player, for the logos
std::atomic<bool> g_full{false};
std::atomic<ULONGLONG> g_decoded{0};
}  // namespace

X86_EXTERN_FUNC(__imp__sub_00262187);
X86_FUNC(sub_00262187) {  // CreateFile(name, ..)
    if (uint32_t name = R32(ctx.esp + 4)) {
        char path[160];
        size_t n = 0;
        for (const char* s = At<const char>(name); n + 1 < sizeof(path) && s[n]; n++)
            path[n] = char(std::tolower(static_cast<unsigned char>(s[n])));
        path[n] = 0;
        if (n > 4 && !std::strcmp(path + n - 4, ".xmv"))
            g_full = std::strstr(path, "\\movies\\") && !std::strstr(path, "\\textures\\");
    }
    __imp__sub_00262187(ctx, base);
}

X86_EXTERN_FUNC(__imp__sub_00030570);
X86_FUNC(sub_00030570) {  // decodes a movie's next frame
    if (R32(ctx.esp) == kBootDecode || g_full) g_decoded = GetTickCount64();
    __imp__sub_00030570(ctx, base);
}

namespace uc {
bool MenuShown() { return GetTickCount64() - g_menu_ms < 150; }
bool MoviePlaying() { return GetTickCount64() - g_decoded < 250; }
}  // namespace uc
