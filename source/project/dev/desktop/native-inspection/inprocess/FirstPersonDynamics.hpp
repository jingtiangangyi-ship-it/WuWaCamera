#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "FirstPersonActionSignals.hpp"
#include "FirstPersonSettings.hpp"
#include "MotorcycleCameraDirector.hpp"
#include "HeadRotation.hpp"

namespace wuwa_fp_dynamics {
struct Result {
    float fov_offset{};
    float roll{};
    float pitch_offset{};
    float dip_z{};
    float look_down_forward{};
    float roll_limit{};
    float locomotion_pull{};
};
class Controller {
    struct Spring {
        float value{}, velocity{};
        void reset(float v = 0.0f) { value = v; velocity = 0.0f; }
        float step(float target, float dt, float time) {
            const float omega = 2.0f / std::max(time, 0.01f);
            const float decay = std::exp(-omega * dt);
            const float err = value - target;
            const float j = (velocity + omega * err) * dt;
            value = target + (err + j) * decay;
            velocity = (velocity - omega * j) * decay;
            return value;
        }
    };
    uintptr_t pawn_{};
    uint64_t generation_{}, tick_{}, sprint_since_{};
    std::array<float, 3> prev_pivot_{};
    float prev_yaw_{}, min_air_vz_{}, prev_vz_{}, fov_offset_{}, run_pull_{}, run_dip_{};
    float speed_xy_{},vz_{},yaw_rate_{},az_{},lateral_speed_{},prev_heading_{},heading_rate_{};
    float breath_phase_{},stride_phase_{},breath_amp_{},stride_amp_{};
    bool valid_{}, was_airborne_{}, sprinting_{}, traversal_effect_{}, prev_heading_valid_{};
    Result last_result_{};
    std::array<int,6> last_config_{};
    Spring dip_, look_fwd_;
    wuwa_soaring_camera::Director soaring_;
    wuwa_motor_camera::Director motor_;
    wuwa_traversal_camera::PreciseClock clock_;
    static float smooth(float x) {
        x = std::clamp(x, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    }
    static float wrap(float a) { return std::remainder(a, 360.0f); }
public:
    void reset() {
        pawn_ = 0; generation_ = tick_ = sprint_since_ = 0;
        prev_pivot_ = {}; prev_yaw_ = min_air_vz_ = prev_vz_ = fov_offset_ = run_pull_ = run_dip_ = 0.0f;
        speed_xy_=vz_=yaw_rate_=az_=lateral_speed_=prev_heading_=heading_rate_=0;
        breath_phase_=stride_phase_=breath_amp_=stride_amp_=0.0f;
        valid_ = was_airborne_ = sprinting_ = traversal_effect_ = prev_heading_valid_ = false;
        last_result_={}; last_config_={};
        dip_.reset(); look_fwd_.reset(); soaring_.reset(); motor_.reset(); clock_.reset();
    }
    float speed_xy() const { return valid_ ? speed_xy_ : 0.0f; }
    Result update(bool enabled, uintptr_t pawn, uint64_t generation, uint64_t now,
                  const std::array<float, 3>& pivot, float pitch_deg, float yaw_deg,
                  const wuwa_action_signals::Sample& signals,bool allow_roll,bool allow_look_shift,
                  float effective_fov,const wuwa_settings::Values& settings,
                  const wuwa_head_rotation::Quat& gravity_rotation={0,0,0,1}) {
        if (!enabled || !pawn) { reset(); return {}; }
        const std::array<int,6> config{settings.soaring_camera,settings.soaring_intensity,1,
            settings.motorcycle_camera,settings.motorcycle_intensity,settings.fp_headbob_strength};
        const bool continuous = valid_ && pawn_ == pawn && generation_ == generation &&
            now >= tick_ && now - tick_ <= 250;
        if (continuous && clock_.same_live_frame(now) && config == last_config_) {
            return last_result_;
        }
        float dt = 0.0f;
        if (!continuous) {
            const bool live_swap = valid_ && generation_ == generation && pawn_ != pawn &&
                now >= tick_ && now - tick_ <= 250;
            const float kept_pull = live_swap ? run_pull_ : 0.0f;
            const float kept_dip = live_swap ? run_dip_ : 0.0f;
            const float kept_fov = live_swap ? fov_offset_ : 0.0f;
            const float kept_bp = live_swap ? breath_phase_ : 0.0f;
            const float kept_sp = live_swap ? stride_phase_ : 0.0f;
            const float kept_ba = live_swap ? breath_amp_ : 0.0f;
            const float kept_sa = live_swap ? stride_amp_ : 0.0f;
            reset();
            pawn_ = pawn; generation_ = generation; tick_ = now;
            prev_pivot_ = pivot; prev_yaw_ = yaw_deg; valid_ = true;
            run_pull_ = kept_pull; run_dip_ = kept_dip; fov_offset_ = kept_fov;
            breath_phase_ = kept_bp; stride_phase_ = kept_sp; breath_amp_ = kept_ba; stride_amp_ = kept_sa;
            (void)clock_.step(now, false);
        } else {
            dt = clock_.step(now, true);
            if (dt > 0.0005f) {
            // Rotate displacement only. Rotating absolute coordinates would turn a
            // gravity change into a large apparent velocity far from the world origin.
            const auto [dx,dy,dz]=wuwa_head_rotation::rotate(wuwa_head_rotation::inverse(gravity_rotation),
                {pivot[0]-prev_pivot_[0],pivot[1]-prev_pivot_[1],pivot[2]-prev_pivot_[2]});
            const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
            const float dist_xy = std::hypot(dx, dy);
            if (std::isfinite(dist) && dist < 2500.0f) {
                const float inv_dt = 1.0f / std::max(dt, 0.006f);
                if (dist > 0.5f) {
                    speed_xy_ = wuwa_traversal_camera::ease(speed_xy_, dist_xy * inv_dt, dt, 0.14f);
                    vz_ = wuwa_traversal_camera::ease(vz_, dz * inv_dt, dt, 0.14f);
                    az_ = std::clamp((vz_ - prev_vz_) * inv_dt, -1800.0f, 1800.0f);
                    const float yaw = yaw_deg * .01745329252f;
                    lateral_speed_ = wuwa_traversal_camera::ease(lateral_speed_, (-dx * std::sin(yaw) + dy * std::cos(yaw)) * inv_dt, dt, 0.14f);
                } else {
                    const float decay = std::exp(-dt / 0.14f);
                    speed_xy_ *= decay; vz_ *= decay; az_ *= decay; lateral_speed_ *= decay;
                }
                if (dist_xy > 2.5f) {
                    const float heading = std::atan2(dy, dx) * 57.295779513f;
                    const float raw_hr = prev_heading_valid_ ? std::clamp(wrap(heading - prev_heading_) * inv_dt, -160.0f, 160.0f) : 0.0f;
                    const float clean_hr = std::abs(raw_hr) < 4.0f ? 0.0f : raw_hr;
                    heading_rate_ = wuwa_traversal_camera::ease(heading_rate_, clean_hr, dt, 0.22f);
                    prev_heading_ = heading; prev_heading_valid_ = true;
                } else {
                    heading_rate_ *= std::exp(-dt / 0.16f);
                }
            }
            const float raw_yr = std::clamp(wrap(yaw_deg - prev_yaw_) / std::max(dt, 0.006f), -180.0f, 180.0f);
            yaw_rate_ = wuwa_traversal_camera::ease(yaw_rate_, raw_yr, dt, 0.14f);
            tick_ = now; prev_pivot_ = pivot; prev_yaw_ = yaw_deg; prev_vz_ = vz_;
            }
        }
        const bool signals_valid=signals.status==1;
        const int position_state=signals.position,move_state=signals.move;
        const bool ground=signals_valid&&position_state==0;
        const bool traversal=signals_valid&&(position_state==5||signals.vehicle_type==6||
            (position_state==2&&(move_state==28||wuwa_traversal_camera::ignored_air_mode(move_state))));
        const float pivot_speed=std::hypot(speed_xy_,vz_);
        const float speed=(signals.dynamic_flags&wuwa_traversal_camera::vehicle_vel_valid)?
            signals.vehicle_speed:pivot_speed;
        const wuwa_traversal_camera::Frame frame{position_state,move_state,signals.vehicle_type,signals.motor_sub_state,
            signals.dynamic_flags,signals.soar_up_down,signals.vehicle_type==6,signals.look_yaw!=0||signals.look_pitch!=0,
            speed,vz_,az_,yaw_rate_,lateral_speed_,pitch_deg,signals.vehicle_turn_rate,signals.soar_turn_angle,heading_rate_,0.0f,dt};
        const auto soar=soaring_.update(frame,signals_valid&&settings.soaring_camera,settings.soaring_intensity,true,true);
        const auto motor=motor_.update(frame,signals_valid&&settings.motorcycle_camera,settings.motorcycle_intensity,true,
            signals_valid&&settings.soaring_camera,settings.soaring_intensity,true);
        const auto& effect=soar.active?soar:motor;
        const bool airborne=signals_valid&&!traversal&&(position_state==2||position_state==7);
        if(traversal){dip_.reset();was_airborne_=false;fov_offset_=0;}
        if (airborne) {
            min_air_vz_ = was_airborne_ ? std::min(min_air_vz_, vz_) : vz_;
        } else if (was_airborne_ && ground && min_air_vz_ < -260.0f) {
            const float dip = std::clamp((-min_air_vz_ - 260.0f) / 680.0f, 0.0f, 1.0f) * 3.5f + 2.0f;
            dip_.velocity -= dip * 15.0f;
            min_air_vz_ = 0.0f;
        } else if (!airborne) {
            min_air_vz_ = 0.0f;
        }
        was_airborne_ = airborne;
        const bool run_active = allow_look_shift && ground && !traversal &&
            !signals.skill && !signals.state_skill &&
            (move_state == 4 || move_state == 6 || speed_xy_ > 180.0f);
        const float run_t = run_active ? smooth((speed_xy_ - 140.0f) / 360.0f) : 0.0f;
        const float max_pull = settings.eye_custom_offset
            ? (settings.eye_forward_tenths_cm <= -10 ? 1.5f : (settings.eye_forward_tenths_cm >= 20 ? 1.2f : 1.8f))
            : 1.8f;
        const float target_pull = max_pull * run_t;
        const float run_dip_scale = settings.eye_custom_offset
            ? (settings.eye_forward_tenths_cm > 20 ? 0.0f : (std::abs(settings.eye_vertical_tenths_cm) <= 10 ? 1.0f : 0.0f))
            : 0.0f;
        const float target_run_dip = (-0.4f * run_dip_scale) * run_t;
        if (!allow_look_shift || traversal) {
            run_pull_ = 0.0f;
            run_dip_ = 0.0f;
        } else if (dt > 0.0005f) {
            const float pull_tau = target_pull > run_pull_ ? 0.22f : 0.28f;
            run_pull_ += (target_pull - run_pull_) * (-std::expm1(-dt / pull_tau));
            if (target_pull == 0.0f && run_pull_ < 0.01f) run_pull_ = 0.0f;
            const float dip_tau = std::abs(target_run_dip) > std::abs(run_dip_) ? 0.22f : 0.28f;
            run_dip_ += (target_run_dip - run_dip_) * (-std::expm1(-dt / dip_tau));
            if (target_run_dip == 0.0f && std::abs(run_dip_) < 0.005f) run_dip_ = 0.0f;
        }
        // Subtle breathing (idle) + velocity-integrated 8-figure stride rhythm (ground walk/run/sprint).
        constexpr float kTwoPi = 6.283185307f;
        const bool bob_allowed = allow_roll && ground && !traversal && !effect.active &&
            !signals.skill && !signals.state_skill && !signals.performance && settings.fp_headbob_strength > 0;
        const float bob_strength = static_cast<float>(std::clamp(settings.fp_headbob_strength, 0, 100)) * 0.01f;
        const float pitch_atten = 1.0f - 0.5f * smooth((-pitch_deg - 35.0f) / 25.0f);
        const float aim_atten = settings.dot_crosshair ? 0.5f : 1.0f;
        const float atten = bob_allowed ? (bob_strength * pitch_atten * aim_atten) : 0.0f;
        const float breath_target = (1.0f - smooth((speed_xy_ - 10.0f) / 25.0f)) * atten;
        const float stride_target = smooth((speed_xy_ - 35.0f) / 360.0f) * atten;
        if (dt > 0.0005f) {
            const float b_tau = bob_allowed ? 0.25f : 0.12f;
            const float s_tau = bob_allowed ? (stride_target > stride_amp_ ? 0.16f : 0.20f) : 0.12f;
            breath_amp_ += (breath_target - breath_amp_) * (-std::expm1(-dt / b_tau));
            stride_amp_ += (stride_target - stride_amp_) * (-std::expm1(-dt / s_tau));
            if (breath_target == 0.0f && breath_amp_ < 0.001f) breath_amp_ = 0.0f;
            if (stride_target == 0.0f && stride_amp_ < 0.001f) stride_amp_ = 0.0f;
            if (breath_amp_ > 0.0f) {
                breath_phase_ = std::fmod(breath_phase_ + kTwoPi * 0.26f * dt, kTwoPi);
            }
            if (stride_amp_ > 0.0f) {
                const float step_hz = std::clamp(1.35f + speed_xy_ * 0.0026f, 1.35f, 3.15f);
                stride_phase_ = std::fmod(stride_phase_ + kTwoPi * (step_hz * 0.5f) * dt, kTwoPi);
            }
        }
        const float breath_z = std::sin(breath_phase_) * 0.35f * breath_amp_;
        const float breath_pitch = std::sin(breath_phase_ - 0.35f) * 0.08f * breath_amp_;
        const float stride_z = std::sin(2.0f * stride_phase_) * 1.10f * stride_amp_;
        const float stride_roll = std::sin(stride_phase_) * 0.55f * stride_amp_;
        const float stride_pitch = std::cos(2.0f * stride_phase_) * 0.25f * stride_amp_;

        const float out_dip=traversal?effect.height:std::clamp(dip_.step(0.0f,dt,.16f)+run_dip_+breath_z+stride_z,-6.5f,2.5f);
        const bool sprint_now = ground && move_state == 6 && speed_xy_ > 220.0f;
        if (sprint_now) { if (!sprinting_) { sprinting_ = true; sprint_since_ = now; } }
        else { sprinting_ = false; sprint_since_ = 0; }
        const bool sustained_sprint = sprint_now && now >= sprint_since_ && now - sprint_since_ >= 150;
        const float target_fov=sustained_sprint?5.0f:0.0f;
        const float fov_tau=target_fov>fov_offset_?.24f:.48f;
        fov_offset_ += (target_fov - fov_offset_) * (-std::expm1(-dt / fov_tau));
        if (target_fov == 0.0f && fov_offset_ < 0.01f) fov_offset_ = 0.0f;
        const float out_fov=traversal?effect.fov:fov_offset_;

        // Look-down neck clearance is now computed without spring lag in wuwa_body_look::place_model_eye.
        (void)effective_fov;
        look_fwd_.reset();
        traversal_effect_=effect.active;
        const float out_fwd = 0.0f;
        const float out_pull = allow_look_shift && !traversal ? std::clamp(run_pull_, 0.0f, 2.5f) : 0.0f;
        const float out_roll = allow_roll ? (effect.active ? effect.roll : stride_roll) : 0.0f;
        const float out_pitch = allow_roll ? (effect.active ? effect.pitch : (breath_pitch + stride_pitch)) : 0.0f;
        const float out_roll_limit = allow_roll ? (effect.active ? effect.roll_limit : (std::abs(stride_roll) > 0.0005f ? 1.5f : 0.0f)) : 0.0f;

        last_config_=config;
        last_result_={out_fov,out_roll,out_pitch,out_dip,out_fwd,out_roll_limit,out_pull};
        return last_result_;
    }
};
}
