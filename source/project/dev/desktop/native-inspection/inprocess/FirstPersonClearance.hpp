#pragma once
#include <algorithm>
#include <cmath>
#include <optional>

namespace wuwa_first_person {
struct Placement {
    float pitch{}, forward{}, up{}, down_weight{};
};
inline constexpr float base_forward=18.0f;
inline constexpr float base_up=-6.0f;
inline constexpr float maximum_forward=24.0f;
inline constexpr float maximum_down=82.5f;

// A bounded placement heuristic, not mesh collision or a measured bone socket.
inline std::optional<Placement> place(float raw_pitch) noexcept {
    if (!std::isfinite(raw_pitch)) return std::nullopt;
    float pitch=std::fmod(raw_pitch,360.0f);
    if (pitch>=180.0f) pitch-=360.0f;
    if (pitch< -180.0f) pitch+=360.0f;
    pitch=std::clamp(pitch,-85.0f,85.0f);
    const float down=std::clamp((-pitch-25.0f)/60.0f,0.0f,1.0f);
    const float up=std::clamp((pitch-45.0f)/40.0f,0.0f,1.0f);
    // Compress extreme angles monotonically; do not add a hard-clamp dead zone.
    if (pitch< -25.0f) pitch=-25.0f-60.0f*(down-down*down/24.0f);
    if (pitch>45.0f) pitch=45.0f+40.0f*(up-up*up/4.0f);
    const float weight=down*down*(3.0f-2.0f*down);
    const float up_weight=up*up*(3.0f-2.0f*up);
    return Placement{pitch,base_forward+6.0f*weight+6.0f*up_weight,base_up,weight};
}
}
