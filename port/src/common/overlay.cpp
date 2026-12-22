// the frame rate counter, over the picture
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>

#include <imgui.h>

#include <cstdio>

#include "common/options.h"

namespace uc {

namespace {

// Three squares like the ones games set their brightness by, in grey levels of the game's picture: on black, one that
// should all but vanish, one that is dim and one that is clear
void DrawReference() {
    ImGuiIO& io = ImGui::GetIO();
    float aspect = app::FrameAspect(), w = std::min(io.DisplaySize.x, io.DisplaySize.y * aspect), h = w / aspect;
    float u = h / 480, left = (io.DisplaySize.x - 640 * u) / 2, top = (io.DisplaySize.y - h) / 2;
    auto at = [&](float x, float y) { return ImVec2(left + x * u, top + y * u); };
    auto grey = [](int level) {
        int v = app::g_shown_levels[level];
        return IM_COL32(v, v, v, 255);
    };
    ImDrawList* d = ImGui::GetForegroundDrawList();
    constexpr float kX = 380, kY = 348, kW = 216, kH = 42, kSide = 30;
    d->AddRectFilled(at(kX, kY), at(kX + kW, kY + kH), grey(0));
    d->AddRect(at(kX, kY), at(kX + kW, kY + kH), IM_COL32(40, 150, 130, 255), 0, 0, u);
    constexpr int kLevels[] = {12, 40, 160};
    for (int i = 0; i < 3; i++) {
        float x = kX + kW * (float(i) + 0.5f) / 3, y = kY + kH / 2, r = kSide / 2;
        ImVec2 diamond[] = {at(x, y - r), at(x + r, y), at(x, y + r), at(x - r, y)};
        d->AddConvexPolyFilled(diamond, 4, grey(kLevels[i]));
        ImVec2 hole[] = {at(x, y - r * 0.4f), at(x + r * 0.4f, y), at(x, y + r * 0.4f), at(x - r * 0.4f, y)};
        d->AddConvexPolyFilled(hole, 4, grey(0));
    }
}

}  // namespace

void DrawUi(double fps) {
    if (GetTickCount64() - g_reference_ms < 150) DrawReference();
    if (!Opt().fps_counter) return;
    char text[32];
    std::snprintf(text, sizeof(text), "%.0f FPS", fps);
    ImGuiIO& io = ImGui::GetIO();
    float size = io.DisplaySize.y / 36.0f;
    ImVec2 extent = ImGui::GetFont()->CalcTextSizeA(size, 1e9f, 0.0f, text);
    ImVec2 at{io.DisplaySize.x - extent.x - size * 0.5f, size * 0.35f};
    ImDrawList* d = ImGui::GetForegroundDrawList();
    d->AddText(nullptr, size, {at.x + size * 0.07f, at.y + size * 0.07f}, IM_COL32(0, 0, 0, 220), text);
    d->AddText(nullptr, size, at, IM_COL32(120, 255, 225, 255), text);
}

}  // namespace uc
