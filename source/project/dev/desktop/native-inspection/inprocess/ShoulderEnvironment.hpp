#pragma once
#include "CameraCollision.hpp"
#include "HeadRotation.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace wuwa_shoulder_env {
using Vec = wuwa_collision::Vec;

struct Spring {
    float value{}, velocity{};
    void reset(float x = 0.0f) { value = x; velocity = 0.0f; }
    float step(float target, float dt, float time) {
        if (dt <= 0.0f) return value;
        const float omega = 2.0f / std::max(time, 0.01f);
        const float decay = std::exp(-omega * dt);
        const float error = value - target;
        const float j = (velocity + omega * error) * dt;
        value = target + (error + j) * decay;
        velocity = (velocity - omega * j) * decay;
        return value;
    }
};

struct Input {
    uint64_t now{}, actor{}, generation{};
    Vec origin{};
    Vec up{0.0f, 0.0f, 1.0f};
    float yaw_deg{};
    float base_distance_cm{200.0f};
    float lateral_cm{24.0f}; // Solved displacement, including zoom, pitch and dynamic FOV.
    float lateral_setting{24.0f};
    float open_travel{};
    bool prefer_right{true};
    bool centered{false};
    bool enabled{true};
    bool suppress_enclosure{false};
    bool suppress_swap{false};
    uintptr_t ignore_actor{};
};

struct Output {
    float distance_scale{1.0f};
    float height_offset_cm{0.0f};
    float side_sign{1.0f};
    bool enclosed{false};
    bool wall_swapped{false};
    uint64_t probes{0};
    float lateral_scale{1.0f};
};

inline wuwa_head_rotation::Quat gravity_quat(const Vec& up) {
    wuwa_head_rotation::Quat q{-up[1], up[0], 0.0f, 1.0f + up[2]};
    float n{};
    for (auto x : q) n += x * x;
    if (n < 1e-8f) return {1.0f, 0.0f, 0.0f, 0.0f};
    const float inv = 1.0f / std::sqrt(n);
    for (auto& x : q) x *= inv;
    return q;
}

class Controller {
    static constexpr uint64_t kProbeIntervalMs = 100;
    static constexpr float kSideProbeCm = 220.0f;
    static constexpr float kUpProbeCm = 380.0f;
    static constexpr float kProbeRadiusCm = 12.0f;
    static constexpr float kSwapHoldMs = 180.0f;
    static constexpr float kReturnHoldMs = 550.0f;
    static constexpr float kManualGraceMs = 2000.0f;
    static constexpr float kEncloseEnterMs = 250.0f;
    static constexpr float kEncloseExitMs = 450.0f;

    bool active_{};
    uint64_t actor_{}, generation_{}, last_tick_{}, last_probe_tick_{};
    uint64_t manual_grace_until_{};
    bool last_prefer_right_{true}, last_centered_{false};
    float last_lateral_setting_{24.0f};

    bool probe_valid_{},sky_clear_{};
    float right_dist_{kSideProbeCm}, left_dist_{kSideProbeCm}, up_dist_{kUpProbeCm};

    bool wall_swapped_{};
    float swap_hold_ms_{}, return_hold_ms_{};

    bool enclosed_{};
    float enclose_hold_ms_{}, open_hold_ms_{};

    Spring side_spring_{1.0f, 0.0f};
    Spring dist_scale_spring_{1.0f, 0.0f};
    Spring height_spring_{0.0f, 0.0f};
    Spring lateral_scale_{1.0f, 0.0f};
    uint64_t total_probes_{};

    static float sample_ray(const Input& in, const Vec& dir, float length_cm,
                            wuwa_collision::Query query, void* context, bool& ok) {
        if (!query) { ok = false; return length_cm; }
        wuwa_collision::Request req{};
        req.stock = in.origin;
        req.target = {
            in.origin[0] + dir[0] * length_cm,
            in.origin[1] + dir[1] * length_cm,
            in.origin[2] + dir[2] * length_cm
        };
        req.radius = kProbeRadiusCm;
        req.skin = 0.0f;
        req.actor = in.actor;
        req.generation = in.generation;
        req.ignore_actor = in.ignore_actor;
        const auto hit = query(context, req);
        if (!hit.valid || hit.initial_overlap || !std::isfinite(hit.time)) {
            ok = false;
            return length_cm;
        }
        ok = true;
        return hit.blocking ? std::clamp(hit.time, 0.0f, 1.0f) * length_cm : length_cm;
    }

public:
    void reset(bool prefer_right = true, bool centered = false) {
        active_ = false;
        actor_ = generation_ = last_tick_ = last_probe_tick_ = 0;
        manual_grace_until_ = 0;
        probe_valid_ = false;
        sky_clear_ = false;
        right_dist_ = left_dist_ = kSideProbeCm;
        up_dist_ = kUpProbeCm;
        wall_swapped_ = false;
        swap_hold_ms_ = return_hold_ms_ = 0.0f;
        enclosed_ = false;
        enclose_hold_ms_ = open_hold_ms_ = 0.0f;
        last_prefer_right_ = prefer_right;
        last_centered_ = centered;
        side_spring_.reset(centered ? 0.0f : (prefer_right ? 1.0f : -1.0f));
        dist_scale_spring_.reset(1.0f);
        height_spring_.reset(0.0f);
        lateral_scale_.reset(1.0f);
    }

    bool effective_right(bool prefer_right) const {
        return wall_swapped_ ? !prefer_right : prefer_right;
    }
    float side_velocity() const { return side_spring_.velocity; }

    Output update(const Input& in, wuwa_collision::Query query, void* context) {
        const float default_sign = in.centered ? 0.0f : (in.prefer_right ? 1.0f : -1.0f);
        if (!in.enabled || !in.actor || !wuwa_collision::finite(in.origin)) {
            reset(in.prefer_right, in.centered);
            return {1.0f, 0.0f, default_sign, false, false, total_probes_};
        }

        const bool continuous = active_ && in.actor == actor_ && in.generation == generation_ &&
                                in.now >= last_tick_ && (in.now - last_tick_) <= 500;
        if (!continuous) {
            reset(in.prefer_right, in.centered);
            active_ = true;
            actor_ = in.actor;
            generation_ = in.generation;
            last_lateral_setting_ = in.lateral_setting;
            last_tick_ = in.now;
        }

        const float dt_ms = continuous ? static_cast<float>(in.now - last_tick_) : 0.0f;
        const float dt = std::clamp(dt_ms * 0.001f, 0.0f, 0.1f);
        last_tick_ = in.now;

        // Detect manual shoulder / quick-adjust changes and yield immediately.
        if (in.prefer_right != last_prefer_right_ || in.centered != last_centered_ ||
            in.lateral_setting != last_lateral_setting_) {
            last_prefer_right_ = in.prefer_right;
            last_centered_ = in.centered;
            last_lateral_setting_ = in.lateral_setting;
            wall_swapped_ = false;
            swap_hold_ms_ = return_hold_ms_ = 0.0f;
            manual_grace_until_ = in.now + static_cast<uint64_t>(kManualGraceMs);
        }

        // Throttled environment probes (~10 Hz, 3 sphere traces: +Right, -Right, +Up).
        if (!continuous || in.now < last_probe_tick_ || (in.now - last_probe_tick_) >= kProbeIntervalMs) {
            const float yaw = in.yaw_deg * 0.01745329252f;
            const Vec local_right{-std::sin(yaw), std::cos(yaw), 0.0f};
            const auto q = gravity_quat(in.up);
            const Vec world_right = wuwa_head_rotation::rotate(q, local_right);
            const Vec world_left{-world_right[0], -world_right[1], -world_right[2]};

            bool ok_r = false, ok_l = false, ok_u = false;
            const float r = sample_ray(in, world_right, kSideProbeCm, query, context, ok_r);
            const float l = sample_ray(in, world_left, kSideProbeCm, query, context, ok_l);
            const float u = sample_ray(in, in.up, kUpProbeCm, query, context, ok_u);
            total_probes_ += 3;
            last_probe_tick_ = in.now;
            probe_valid_ = ok_r && ok_l;
            sky_clear_ = ok_u && u >= kUpProbeCm;
            if (probe_valid_) {
                right_dist_ = r;
                left_dist_ = l;
                up_dist_ = ok_u ? u : kUpProbeCm;
            }
        }

        // 1. Smart Wall-Aware Shoulder Swap
        const bool swap_allowed = probe_valid_ && !in.suppress_swap && !in.centered &&
                                  in.lateral_cm >= 8.0f && in.now >= manual_grace_until_;
        if (!swap_allowed) {
            wall_swapped_ = false;
            swap_hold_ms_ = return_hold_ms_ = 0.0f;
        } else {
            // An unobstructed ray ends at kSideProbeCm even at maximum zoom.
            const float need_clear = std::clamp(in.lateral_cm + 20.0f, 50.0f, kSideProbeCm / 1.5f);
            const float pref_clear = in.prefer_right ? right_dist_ : left_dist_;
            const float opp_clear = in.prefer_right ? left_dist_ : right_dist_;
            if (!wall_swapped_) {
                if (pref_clear < need_clear * 0.85f && opp_clear > need_clear * 1.45f) {
                    swap_hold_ms_ += dt_ms;
                    if (swap_hold_ms_ >= kSwapHoldMs) {
                        wall_swapped_ = true;
                        return_hold_ms_ = 0.0f;
                    }
                } else {
                    swap_hold_ms_ = 0.0f;
                }
            } else {
                const bool pref_open = pref_clear > need_clear * 1.45f;
                const bool opp_tighter = opp_clear < need_clear * 0.80f && pref_clear > opp_clear + 20.0f;
                if (pref_open || opp_tighter) {
                    return_hold_ms_ += dt_ms;
                    const float needed_ms = opp_tighter ? kSwapHoldMs : kReturnHoldMs;
                    if (return_hold_ms_ >= needed_ms) {
                        wall_swapped_ = false;
                        swap_hold_ms_ = 0.0f;
                    }
                } else {
                    return_hold_ms_ = 0.0f;
                }
            }
        }

        const float target_sign = in.centered ? 0.0f : ((in.prefer_right != wall_swapped_) ? 1.0f : -1.0f);
        const float side_sign = std::clamp(side_spring_.step(target_sign, dt, 0.22f), -1.0f, 1.0f);

        // 2. Indoor / Narrow-Space Adaptive Distance Tighten
        const bool has_ceiling = up_dist_ < 360.0f;
        const float min_side = std::min(left_dist_, right_dist_);
        const bool indoor = has_ceiling && (min_side < 210.0f);
        const bool narrow_alley = (left_dist_ < 175.0f && right_dist_ < 175.0f);
        const bool raw_enclosed = probe_valid_ && !in.suppress_enclosure && (indoor || narrow_alley);

        if (in.suppress_enclosure) {
            enclosed_ = false;
            enclose_hold_ms_ = open_hold_ms_ = 0.0f;
        } else if (!enclosed_) {
            open_hold_ms_ = 0.0f;
            if (raw_enclosed) {
                enclose_hold_ms_ += dt_ms;
                if (enclose_hold_ms_ >= kEncloseEnterMs) enclosed_ = true;
            } else {
                enclose_hold_ms_ = 0.0f;
            }
        } else {
            enclose_hold_ms_ = 0.0f;
            if (!raw_enclosed) {
                open_hold_ms_ += dt_ms;
                if (open_hold_ms_ >= kEncloseExitMs) enclosed_ = false;
            } else {
                open_hold_ms_ = 0.0f;
            }
        }

        // Reuse the three existing traces. Open travel must have clear sides and sky.
        const float open = probe_valid_ && !in.suppress_enclosure && !enclosed_ &&
            min_side >= kSideProbeCm && sky_clear_ ? in.open_travel : 0.0f;
        float target_scale = 1.0f + .09f * open;
        float target_height = 6.f * open;
        if (enclosed_) {
            const float width = left_dist_ + right_dist_;
            const float tightness = std::clamp(1.0f - (std::min(width, 380.0f) - 140.0f) / 240.0f, 0.45f, 1.0f);
            const float min_scale = in.base_distance_cm > 105.0f ? (105.0f / in.base_distance_cm) : 1.0f;
            target_scale = std::max(min_scale, 1.0f - 0.34f * tightness);
            target_height = -1.8f * tightness;
        }

        // Compress on the current side before committing to a swap. Keep this
        // separate from side_sign so a wall cannot trigger the orbit animation.
        float side_scale = 1.0f;
        if (probe_valid_ && !in.suppress_swap && !in.centered && in.lateral_cm > 1.0f) {
            const float clear = side_sign > 0 ? right_dist_ : left_dist_;
            if (clear < kSideProbeCm) {
                side_scale = std::clamp((clear - 10.0f) / in.lateral_cm, 0.15f, 1.0f);
                if (!in.suppress_enclosure && side_scale < 0.65f && in.base_distance_cm > 120.0f)
                    target_scale = std::min(target_scale, std::max(120.0f / in.base_distance_cm, 1.0f - (0.65f - side_scale) * 0.24f));
            }
        }
        const float compression = lateral_scale_.step(side_scale, dt, side_scale < lateral_scale_.value ? 0.10f : 0.32f);
        const float scale_tau = target_scale < dist_scale_spring_.value ? 0.45f : 0.65f;
        const float distance_scale = std::clamp(dist_scale_spring_.step(target_scale, dt, scale_tau), 0.55f, 1.09f);
        const float height_offset = std::clamp(height_spring_.step(target_height, dt, scale_tau), -3.0f, 6.f);

        return {distance_scale, height_offset, side_sign, enclosed_, wall_swapped_, total_probes_, compression};
    }
};

struct SideArcOutput {
    float side_sign{1.0f};
    float retreat_cm{0.0f};
    float lift_cm{0.0f};
    float orbit_yaw_deg{0.0f};
};

class SideArcSmoother {
    bool active_{};
    uint64_t actor_{}, generation_{}, last_tick_{};
    Spring spring_{1.0f, 0.0f};
public:
    void reset(float initial_sign = 1.0f) {
        active_ = false;
        actor_ = generation_ = last_tick_ = 0;
        spring_.reset(initial_sign);
    }
    void sync(float current_sign, uint64_t now, uint64_t actor, uint64_t generation) {
        active_ = true;
        actor_ = actor;
        generation_ = generation;
        last_tick_ = now;
        spring_.reset(current_sign);
    }
    static SideArcOutput arc_offsets(float side_sign, float target_sign, float velocity, float lateral_cm, float focus_distance_cm = 240.0f) {
        const float abs_s = std::clamp(std::abs(side_sign), 0.0f, 1.0f);
        const float arc_bell = std::max(0.0f, 1.0f - abs_s * abs_s);
        const float motion_env = std::clamp(std::abs(side_sign - target_sign) * 1.6f + std::abs(velocity) * 0.14f, 0.0f, 1.0f);
        const float lat_scale = std::clamp(lateral_cm / 24.0f, 0.65f, 1.35f);
        const float envelope = arc_bell * motion_env;
        const float dir_sign = (velocity < -0.05f || target_sign < side_sign - 0.05f) ? 1.0f
            : ((velocity > 0.05f || target_sign > side_sign + 0.05f) ? -1.0f : 0.0f);
        const float focus_d = std::clamp(focus_distance_cm, 150.0f, 340.0f);
        const float max_orbit = std::clamp(std::atan2(std::max(12.0f, lateral_cm), focus_d) * 57.29577951308232f * 1.15f, 3.5f, 10.5f);
        return {side_sign, 34.0f * lat_scale * envelope, 7.5f * envelope, dir_sign * max_orbit * envelope};
    }
    SideArcOutput update(float target_sign, uint64_t now, uint64_t actor, uint64_t generation, float lateral_cm, bool bypass = false, float focus_distance_cm = 240.0f) {
        if (bypass || !actor) {
            reset(target_sign);
            return {target_sign, 0.0f, 0.0f, 0.0f};
        }
        const bool continuous = active_ && actor == actor_ && generation == generation_ &&
                                now >= last_tick_ && (now - last_tick_) <= 500;
        if (!continuous) {
            sync(target_sign, now, actor, generation);
            return {target_sign, 0.0f, 0.0f, 0.0f};
        }
        const float dt = std::clamp(static_cast<float>(now - last_tick_) * 0.001f, 0.0f, 0.1f);
        last_tick_ = now;
        const float side_sign = std::clamp(spring_.step(target_sign, dt, 0.22f), -1.0f, 1.0f);
        return arc_offsets(side_sign, target_sign, spring_.velocity, lateral_cm, focus_distance_cm);
    }
};
}
