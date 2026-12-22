// The field of view setting
#include "game/view.h"

#include <cmath>

#include "common/options.h"
#include "game/uobject.h"
using namespace kernel;

namespace uc {

float ViewZoom(float half_angle) {
    constexpr float kNormal = 90, kRadians = 3.14159265f / 360;  // to half the angle
    uint32_t fov = Opt().fov;
    if (!fov || fov == uint32_t(kNormal)) return 1;
    uint32_t player = ue::LocalPlayer();
    if (!player || ue::GetBool(player, "bInterpolating")) return 1;
    float angle = ue::Get<float>(player, "FOVAngle");
    if (std::fabs(angle * kRadians - half_angle) > 0.002f) return 1;
    return std::tan(kNormal * kRadians) / std::tan(float(fov) * kRadians);
}

}  // namespace uc
