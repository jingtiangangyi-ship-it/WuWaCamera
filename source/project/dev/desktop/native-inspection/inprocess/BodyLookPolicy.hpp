#pragma once
#include "FirstPersonClearance.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace wuwa_body_look {
inline constexpr float neck_safe_forward_cm=4.8f;
inline constexpr float neck_arc_knee_cm=2.0f;
inline constexpr float max_model_eye_forward_cm=11.5f;
inline constexpr float idle_hair_clear_forward_cm=10.0f;
inline constexpr float motion_eye_drop_cm=5.0f;

inline float air_dodge_forward(float ordinary,uint64_t now,uint64_t last_dodge){
    constexpr uint64_t release_ms=120;
    constexpr float clear_forward_cm=10.0f;
    if(!last_dodge||now<last_dodge||now-last_dodge>=release_ms)return ordinary;
    const float t=static_cast<float>(now-last_dodge)/release_ms;
    return std::lerp((std::max)(ordinary,clear_forward_cm),ordinary,t*t*(3.0f-2.0f*t));
}

// Smoothly blends between a static upright hair-free eye pose (+10 cm forward when hair is visible)
// and a lowered, retracted motion/climb pose (0 cm forward, -5 cm vertical drop) where body-follow
// keeps hair clear while bringing arms, shoulders, and limbs prominently into frame.
class IdleHairClearance {
    bool ready_{};
    uint64_t tick_{},last_motion_tick_{};
    float motion_weight_{};
    float forward_cm_{};
public:
    struct State {
        float idle_forward_cm{};
        float motion_drop_cm{};
        float motion_weight{};
    };
    void reset() noexcept { ready_=false;tick_=0;last_motion_tick_=0;motion_weight_=0.0f;forward_cm_=0.0f; }
    float value() const noexcept { return forward_cm_; }
    float motion_weight() const noexcept { return motion_weight_; }
    State update_pose(uint64_t now,bool pose_enabled,bool hair_forward_enabled,bool in_motion) noexcept {
        if(!pose_enabled){
            if(!ready_||now<tick_||now-tick_>250){reset();return {};}
            const float dt=std::clamp(static_cast<float>(now-tick_)*0.001f,0.0f,0.05f);
            const float alpha=-std::expm1(-dt/0.22f);
            motion_weight_+=(0.0f-motion_weight_)*alpha;
            forward_cm_+=(0.0f-forward_cm_)*alpha;
            if(motion_weight_<0.002f)motion_weight_=0.0f;
            if(forward_cm_<0.01f)forward_cm_=0.0f;
            tick_=now;
            return {forward_cm_,-motion_eye_drop_cm*motion_weight_,motion_weight_};
        }
        if(in_motion)last_motion_tick_=now;
        const bool hold_motion=in_motion||(last_motion_tick_!=0&&now>=last_motion_tick_&&now-last_motion_tick_<200);
        const float target_motion=hold_motion?1.0f:0.0f;
        const float target_fwd=hair_forward_enabled?(idle_hair_clear_forward_cm*(1.0f-target_motion)):0.0f;
        if(!ready_||now<tick_||now-tick_>250){
            motion_weight_=target_motion;forward_cm_=target_fwd;ready_=true;tick_=now;
            return {forward_cm_,-motion_eye_drop_cm*motion_weight_,motion_weight_};
        }
        const float dt=std::clamp(static_cast<float>(now-tick_)*0.001f,0.0f,0.05f);
        const float m_tau=target_motion>motion_weight_?0.26f:0.42f;
        motion_weight_+=(target_motion-motion_weight_)*(-std::expm1(-dt/m_tau));
        if(std::abs(target_motion-motion_weight_)<0.002f)motion_weight_=target_motion;
        if(hair_forward_enabled){
            forward_cm_=idle_hair_clear_forward_cm*(1.0f-motion_weight_);
        }else{
            forward_cm_+=(0.0f-forward_cm_)*(-std::expm1(-dt/0.22f));
            if(forward_cm_<0.01f)forward_cm_=0.0f;
        }
        tick_=now;
        return {forward_cm_,-motion_eye_drop_cm*motion_weight_,motion_weight_};
    }
    float update(uint64_t now,bool enabled,bool in_motion) noexcept {
        return update_pose(now,enabled,enabled,in_motion).idle_forward_cm;
    }
};

inline float smooth_max(float a,float b,float k) noexcept {
    if(k<=1e-4f)return (std::max)(a,b);
    const float h=(std::max)(k-std::abs(a-b),0.0f)/k;
    return (std::max)(a,b)+h*h*k*0.25f;
}

// Prevent eye-smoothing filters (SwimEyeStability 140 ms, ClimbViewStability 120 ms, ObserverEye)
// from lagging behind the zero-lag live eye bone during sudden forward lunges (e.g. swim sprint),
// while preserving vertical/lateral bob damping.
inline std::array<float,3> clamp_live_eye_lag(const std::array<float,3>& candidate,
                                              const std::array<float,3>& live_eye,
                                              const std::array<float,3>& flat_fwd,
                                              const std::array<float,3>& up,
                                              float max_forward_lag_cm,
                                              float max_horizontal_lag_cm,
                                              float max_vertical_lag_cm) noexcept {
    auto out=candidate;
    const std::array<float,3> diff{live_eye[0]-out[0],live_eye[1]-out[1],live_eye[2]-out[2]};
    const float fwd_lag=diff[0]*flat_fwd[0]+diff[1]*flat_fwd[1]+diff[2]*flat_fwd[2];
    if(fwd_lag>max_forward_lag_cm){
        const float push=fwd_lag-max_forward_lag_cm;
        for(size_t i=0;i<3;++i)out[i]+=flat_fwd[i]*push;
    }
    const std::array<float,3> rem{live_eye[0]-out[0],live_eye[1]-out[1],live_eye[2]-out[2]};
    const float v_lag=rem[0]*up[0]+rem[1]*up[1]+rem[2]*up[2];
    const std::array<float,3> h_rem{rem[0]-up[0]*v_lag,rem[1]-up[1]*v_lag,rem[2]-up[2]*v_lag};
    const float h_len=std::sqrt(h_rem[0]*h_rem[0]+h_rem[1]*h_rem[1]+h_rem[2]*h_rem[2]);
    if(max_horizontal_lag_cm>=0.0f&&h_len>max_horizontal_lag_cm&&h_len>1e-5f){
        const float pull=(h_len-max_horizontal_lag_cm)/h_len;
        for(size_t i=0;i<3;++i)out[i]+=h_rem[i]*pull;
    }
    if(max_vertical_lag_cm>=0.0f&&std::abs(v_lag)>max_vertical_lag_cm){
        const float excess=v_lag>0.0f?(v_lag-max_vertical_lag_cm):(v_lag+max_vertical_lag_cm);
        for(size_t i=0;i<3;++i)out[i]+=up[i]*excess;
    }
    return out;
}

// Keep all 3 eye presets active across exploration, swimming, climbing, gliding, riding, and combat
// while advancing along a zero-lag pitch-and-FOV-coupled cervical arc when looking down so the neck
// cut rim stays below the bottom frustum edge without increasing the 2.0 cm near clip plane.
inline float model_eye_forward(float pitch_deg,int eye_height=1,float total_fov_deg=100.0f,
                               float aspect=16.0f/9.0f,float locomotion_pull_cm=0.0f,
                               float high_weight=1.0f,bool prone_swim=false,
                               bool custom_eye=false,float custom_forward_cm=0.0f,
                               float custom_vertical_cm=0.0f,float idle_hair_forward_cm=0.0f,
                               float motion_drop_cm=0.0f) noexcept {
    float base_fwd=0.0f,z_pos=8.5f,z_neg=10.5f;
    float pull=std::isfinite(locomotion_pull_cm)?std::clamp(locomotion_pull_cm,0.0f,2.5f):0.0f;
    auto apply_vertical_clearance=[&](float eff_vert) noexcept {
        if(eff_vert<0.0f){
            const float low_z_pos=prone_swim?7.5f:6.8f;
            const float t=-eff_vert/2.5f;
            z_pos=(std::max)(3.5f,8.5f-(8.5f-low_z_pos)*t);
            z_neg=(std::max)(5.5f,10.5f-(10.5f-9.0f)*t);
        }else if(eff_vert>0.0f){
            const float t=std::clamp(eff_vert/3.5f,0.0f,1.0f);
            z_pos=8.5f+(11.0f-8.5f)*t;
            z_neg=10.5f+(12.0f-10.5f)*t;
        }
    };
    if(custom_eye){
        const float fwd=std::isfinite(custom_forward_cm)?std::clamp(custom_forward_cm,-2.5f,10.0f):0.0f;
        const float raw_vert=std::isfinite(custom_vertical_cm)?std::clamp(custom_vertical_cm,-6.0f,3.5f):0.0f;
        const float hw=raw_vert>0.0f?std::clamp(high_weight,0.0f,1.0f):1.0f;
        const float eff_vert=raw_vert>0.0f?(raw_vert*hw):(prone_swim?raw_vert*0.4f:raw_vert);
        base_fwd=prone_swim?(std::max)(fwd,-1.0f):fwd;
        apply_vertical_clearance(eff_vert);
        // Fade locomotion pullback as the user dials forward toward the legacy eye zone
        // (+2.0 -> +4.0 cm) so legacy high (+4.0), middle (+6.0), and low (+16.5) stay exact.
        if(base_fwd>2.0f){
            pull*=std::clamp((4.0f-base_fwd)/2.0f,0.0f,1.0f);
        }
    }else{
        // Preset eye buttons control vertical height only; horizontal placement and motion drop
        // smoothly follow idle hair clearance (+10 cm stationary -> 0 cm & -5 cm drop in motion/climb).
        const int preset=std::clamp(eye_height,0,2);
        const float hw=preset==2?std::clamp(high_weight,0.0f,1.0f):0.0f;
        base_fwd=std::isfinite(idle_hair_forward_cm)?std::clamp(idle_hair_forward_cm,0.0f,idle_hair_clear_forward_cm):0.0f;
        const float drop=std::isfinite(motion_drop_cm)?std::clamp(motion_drop_cm,-motion_eye_drop_cm,0.0f):0.0f;
        const float base_vert=preset==0?-2.5f:(preset==2?(3.5f*hw):0.0f);
        const float raw_vert=std::clamp(base_vert+drop,-6.0f,3.5f);
        const float eff_vert=raw_vert<0.0f?(prone_swim?raw_vert*0.4f:raw_vert):raw_vert;
        apply_vertical_clearance(eff_vert);
        if(base_fwd>2.0f){
            pull*=std::clamp((4.0f-base_fwd)/2.0f,0.0f,1.0f);
        }
    }
    const float desired=base_fwd-pull;

    const float fov=std::isfinite(total_fov_deg)?std::clamp(total_fov_deg,50.0f,125.0f):100.0f;
    const float asp=std::isfinite(aspect)?std::clamp(aspect,1.25f,2.6f):(16.0f/9.0f);
    constexpr float deg_to_rad=0.017453292519943295f;
    const float v_half=std::atan(std::tan(fov*0.5f*deg_to_rad)/asp);
    const float pitch_rad=std::clamp(pitch_deg,-80.0f,80.0f)*deg_to_rad;
    const float alpha=v_half-pitch_rad;
    if(alpha<=0.20f)return desired;

    const float sin_a=std::sin(alpha);
    const float cot_a=sin_a>1e-4f?(std::cos(alpha)/sin_a):0.0f;
    const float reach=cot_a>=0.0f?(z_pos*cot_a):(z_neg*cot_a);
    const float needed=neck_safe_forward_cm-reach;
    const float max_fwd=custom_eye?(std::max)(max_model_eye_forward_cm,base_fwd):max_model_eye_forward_cm;
    return std::clamp(smooth_max(desired,needed,neck_arc_knee_cm),-5.5f,max_fwd);
}

// Looking around rotates the camera; unmasked/generic placement keeps safe head clearance.
inline std::optional<wuwa_first_person::Placement> place(float raw_pitch) noexcept {
    auto value=wuwa_first_person::place(raw_pitch);
    if(!value)return std::nullopt;
    float pitch=std::fmod(raw_pitch,360.0f);
    if(pitch>=180)pitch-=360;
    if(pitch< -180)pitch+=360;
    pitch=std::clamp(pitch,-85.0f,85.0f);
    value->pitch=pitch;
    value->forward=18.0f;
    return value;
}
inline std::optional<wuwa_first_person::Placement> place_model_eye(
    float raw_pitch,int eye_height=1,float total_fov_deg=100.0f,float aspect=16.0f/9.0f,
    float locomotion_pull_cm=0.0f,float high_weight=1.0f,bool prone_swim=false,
    bool custom_eye=false,float custom_forward_cm=0.0f,float custom_vertical_cm=0.0f,
    float idle_hair_forward_cm=0.0f,float motion_drop_cm=0.0f) noexcept {
    auto value=place(raw_pitch);if(!value)return std::nullopt;
    value->pitch=std::clamp(value->pitch,-75.0f,80.0f);
    value->forward=model_eye_forward(value->pitch,eye_height,total_fov_deg,aspect,locomotion_pull_cm,high_weight,prone_swim,custom_eye,custom_forward_cm,custom_vertical_cm,idle_hair_forward_cm,motion_drop_cm);
    return value;
}
}
