// The game sets its picture's levels by what is on the screen: 20 times a second it draws the frame into 16x16 pixels,
// reads those with the CPU and moves the gamma ramp towards what they ask for. It reads them where the console's GPU
// left them, with no lock, so without a hand they are black here and every picture gets the strongest brightening.
#include <algorithm>
#include <chrono>
#include <cmath>

#include "app/app.h"
#include "game/script.h"
using namespace kernel;

namespace {

constexpr uint32_t kPicture = 0x718, kDevice = 0x73C, kSpeed = 0x734;  // of the levels object

// the picture's D3D texture, found as the game does it: by the id its cache of 128 lists knows it under
uint32_t PictureTexture(uint32_t levels) {
    uint32_t picture = R32(levels + kPicture), device = R32(levels + kDevice);
    if (!picture || !device) return 0;
    uint16_t id = R16(picture + (R32(picture + 0x10) ? 0x1E : 0x1C));
    uint32_t entry = R32(R32(device + 4) + (id & 0x7F) * 4 + 0xCC);
    while (entry && R16(entry + 8) != id) entry = R32(entry + 0xC);
    return entry ? R32(entry + 0x30) : 0;
}

}  // namespace

X86_EXTERN_FUNC(__imp__sub_00203410);
X86_FUNC(sub_00203410) {
    if (uint32_t texture = PictureTexture(ctx.ecx)) app::ReadDrawn(texture);
    __imp__sub_00203410(ctx, base);
}

// The levels move a set part of the way each frame. At a high frame rate they keep the console's pace, 60 a second
X86_EXTERN_FUNC(__imp__sub_002037A0);
X86_FUNC(sub_002037A0) {
    using Clock = std::chrono::steady_clock;
    static Clock::time_point last = Clock::now();
    Clock::time_point now = Clock::now();
    float frames = std::clamp(std::chrono::duration<float>(now - last).count() * 60, 0.0f, 15.0f);
    last = now;
    float& speed = *uc::ue::At<float>(ctx.eax + kSpeed);
    float own = speed;
    speed = 1 - std::pow(1 - std::clamp(own, 0.0f, 1.0f), frames);
    __imp__sub_002037A0(ctx, base);
    speed = own;
}
