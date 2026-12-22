#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

// Pure math only. No client layout, pointer dereference or engine method call.
namespace wuwa_eye {
using Vec = std::array<float, 3>;
struct Transform {
    std::array<float, 4> rotation{0, 0, 0, 1};
    Vec translation{}, scale{1, 1, 1};
};
inline bool finite(const Vec& v) {
    for (float n : v) if (!std::isfinite(n) || std::abs(n) > 1e8f) return false;
    return true;
}
inline bool valid(const Transform& t) {
    float norm = 0;
    for (float n : t.rotation) {
        if (!std::isfinite(n)) return false;
        norm += n * n;
    }
    if (!finite(t.translation) || !finite(t.scale) || std::abs(norm - 1) > 0.01f) return false;
    for (float n : t.scale) if (n < 0.01f || n > 100) return false;
    return true;
}
inline Vec apply(const Transform& t, Vec v) {
    for (size_t i = 0; i < 3; ++i) v[i] *= t.scale[i];
    const auto& q = t.rotation;
    const Vec c{2*(q[1]*v[2]-q[2]*v[1]), 2*(q[2]*v[0]-q[0]*v[2]), 2*(q[0]*v[1]-q[1]*v[0])};
    return {t.translation[0]+v[0]+q[3]*c[0]+q[1]*c[2]-q[2]*c[1],
            t.translation[1]+v[1]+q[3]*c[1]+q[2]*c[0]-q[0]*c[2],
            t.translation[2]+v[2]+q[3]*c[2]+q[0]*c[1]-q[1]*c[0]};
}
enum class Space { unknown, parent_local, component };
struct Sample {
    uint64_t actor{}, mesh{}, skeleton{}, tick_ms{};
    Vec root{};
    Transform mesh_world{}, head{};
    Space space{Space::unknown};
    bool head_identity_verified{}, frame_coherent{};
};
struct Settings {
    Vec eye_in_head{}; // Calibration must belong to this skeleton, not the tallest bone.
    float smoothing_seconds{0.035f};
    float max_anchor_distance{300};
    uint64_t max_age_ms{100}, max_gap_ms{250};
};
class Follower {
    bool ready_{};
    Sample previous_{};
    Vec relative_{};
public:
    void reset() { ready_ = false; }
    std::optional<Vec> update(const Sample& s, const Settings& config, uint64_t now) {
        if (!s.actor || !s.mesh || !s.skeleton || !s.head_identity_verified || !s.frame_coherent ||
            s.space != Space::component || !finite(s.root) || !valid(s.mesh_world) || !valid(s.head) ||
            !finite(config.eye_in_head) || !std::isfinite(config.smoothing_seconds) || config.smoothing_seconds < 0 ||
            !std::isfinite(config.max_anchor_distance) || config.max_anchor_distance <= 0 ||
            s.tick_ms > now || now-s.tick_ms > config.max_age_ms) {
            reset(); return std::nullopt;
        }
        const Vec target = apply(s.head, config.eye_in_head);
        const Vec eye = apply(s.mesh_world, target);
        float distance2 = 0;
        for (size_t i=0; i<3; ++i) { const float d=eye[i]-s.root[i]; distance2+=d*d; }
        if (!finite(eye) || distance2 > config.max_anchor_distance*config.max_anchor_distance) {
            reset(); return std::nullopt;
        }
        const bool identity_changed = !ready_ || previous_.actor!=s.actor || previous_.mesh!=s.mesh ||
            previous_.skeleton!=s.skeleton;
        if (ready_ && !identity_changed && s.tick_ms <= previous_.tick_ms) {
            reset(); return std::nullopt;
        }
        if (identity_changed || s.tick_ms-previous_.tick_ms > config.max_gap_ms) relative_=target;
        else {
            const float dt=static_cast<float>(s.tick_ms-previous_.tick_ms)*0.001f;
            const float alpha=config.smoothing_seconds==0 ? 1 : -std::expm1(-dt/config.smoothing_seconds);
            for(size_t i=0;i<3;++i) relative_[i]+=alpha*(target[i]-relative_[i]);
        }
        previous_=s; ready_=true;
        // Filter component-space animation only; current mesh motion and yaw must never trail the body.
        const Vec result=apply(s.mesh_world,relative_);
        if(!finite(result)) { reset(); return std::nullopt; }
        return result;
    }
};
}
