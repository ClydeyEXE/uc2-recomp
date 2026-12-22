// the frame rate counter, over the picture
#include <imgui.h>

#include <cstdio>

#include "common/options.h"

namespace uc {

void DrawUi(double fps) {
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
