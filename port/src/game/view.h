#pragma once
namespace uc {
// the field of view setting, as what it scales a view of this half angle by: 1 for the first person weapon, which has
// an angle of its own, and for story scenes
float ViewZoom(float half_angle);
}  // namespace uc
