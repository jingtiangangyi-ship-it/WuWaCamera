#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>

namespace wuwa_traversal_camera {
enum Flag {
    soar_boost=1, soar_spline=2, motor_drifting=4, motor_boost=8, motor_braking=16,
    vehicle_vel_valid=32, vehicle_yaw_valid=64, soar_up_down_valid=128, camera_follow_only=256
};
struct Frame {
    int position{},move{},vehicle_type{},motor_sub_state{-1},flags{},soar_up_down{1};
    bool riding{},manual_look{};
    float speed{},vertical_speed{},vertical_accel{},yaw_rate{},lateral_speed{},pitch{};
    float turn_rate{},soar_turn_angle{},heading_rate{},slip_angle{},dt{};
};
struct Effect {
    bool active{};
    float distance{},height{},fov{},roll{},pitch{},orbit_yaw{},lateral{},lag_limit{},roll_limit{},shot_weight{};
    float side_scale{1};
};
inline float smooth(float x){
    const float t=std::clamp(x,0.0f,1.0f);
    return t*t*(3-2*t);
}
inline float scale(int intensity){return static_cast<float>(std::clamp(intensity,0,150))*.01f;}
inline float bank_limit(float strength,float nominal,float maximum){
    return strength<=1?strength*nominal:std::lerp(nominal,maximum,(strength-1)*2);
}
inline float ease(float value,float target,float delta,float time){
    if(delta<=0)return value;
    return std::lerp(value,target,-std::expm1(-delta/std::max(time,.001f)));
}
inline float pulse(float age,float attack,float end){
    return smooth(age/attack)*(1-smooth((age-attack)/(end-attack)));
}
inline bool ignored_air_mode(int move){return move==16||move==30;}
class PreciseClock {
    uint64_t last_tick_{};
    int64_t last_ns_{};
    bool ready_{};
public:
    void reset(){*this={};}
    float step(uint64_t now,bool continuous){
        const int64_t steady_ns=std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        if(!continuous||!ready_){
            last_tick_=now;last_ns_=steady_ns;ready_=true;return 0.0f;
        }
        const uint64_t tick_ms=now>=last_tick_?now-last_tick_:0;
        const int64_t elapsed_ns=steady_ns>last_ns_?steady_ns-last_ns_:0;
        const float qpc_dt=static_cast<float>(elapsed_ns)*1e-9f;
        const float tick_dt=static_cast<float>(tick_ms)*0.001f;
        last_tick_=now;last_ns_=steady_ns;
        if(std::abs(qpc_dt-tick_dt)<=0.035f&&qpc_dt>0.0005f){
            return std::clamp(qpc_dt,0.0005f,0.1f);
        }
        return std::clamp(tick_dt,0.0f,0.25f);
    }
    bool same_live_frame(uint64_t now)const{
        if(!ready_||now!=last_tick_)return false;
        const int64_t steady_ns=std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        return steady_ns>=last_ns_&&(steady_ns-last_ns_)<1500000LL;
    }
};
}

namespace wuwa_soaring_camera {
// Character wing soaring only (Air=2, Move=28). Motorcycle wing soaring (VehicleType=6, SubState=5)
// is seamlessly handled inside MotorcycleCameraDirector on the same continuous vehicle rig.
inline bool matches(int position,int move,int vehicle_type,int motor_sub_state){
    (void)vehicle_type;(void)motor_sub_state;
    return !wuwa_traversal_camera::ignored_air_mode(move)&&(position==2&&move==28);
}
class Director {
    bool active_{},boosting_{},cancel_shot_{};
    float age_{},boost_age_{1},shot_fade_{1};
    float speed_f_{},vz_f_{},az_f_{},yaw_f_{},lat_f_{},turn_f_{};
    float dist_f_{},height_f_{},fov_f_{},bank_f_{},pitch_f_{},shot_w_f_{},side_f_{1};
public:
    void reset(){*this={};}
    wuwa_traversal_camera::Effect update(const wuwa_traversal_camera::Frame& in,
        bool enabled,int intensity,bool takeoff_shot,bool first_person){
        using namespace wuwa_traversal_camera;
        const float dt=std::clamp(in.dt,0.0f,.25f);
        if(!enabled||intensity<=0||!matches(in.position,in.move,in.vehicle_type,in.motor_sub_state)){
            reset();return {};
        }
        const float strength=scale(intensity);
        if(active_){
            age_=std::fmod(age_+dt,4096.0f);
        }else{
            shot_fade_=takeoff_shot&&!in.manual_look?1.0f:0.0f;
            speed_f_=in.speed;vz_f_=in.vertical_speed;az_f_=0;yaw_f_=0;lat_f_=0;turn_f_=in.soar_turn_angle;
            side_f_=1.0f;shot_w_f_=0;
        }
        active_=true;
        if(in.manual_look||!takeoff_shot)cancel_shot_=true;
        if(cancel_shot_)shot_fade_=std::max(0.0f,shot_fade_-std::max(dt,.001f)/.16f);
        const float hold_end=first_person?.45f:.72f;
        const float burst_end=first_person?1.40f:1.65f;
        if(age_>=burst_end)shot_fade_=0;

        speed_f_=ease(speed_f_,in.speed,dt,.10f);
        vz_f_=ease(vz_f_,in.vertical_speed,dt,.09f);
        az_f_=ease(az_f_,std::clamp(in.vertical_accel,-1600.0f,1600.0f),dt,.14f);
        yaw_f_=ease(yaw_f_,std::clamp(in.yaw_rate,-180.0f,180.0f),dt,.09f);
        lat_f_=ease(lat_f_,std::clamp(in.lateral_speed,-2000.0f,2000.0f),dt,.10f);
        turn_f_=ease(turn_f_,std::clamp(in.soar_turn_angle,-60.0f,60.0f),dt,.09f);

        const bool boost=(in.flags&soar_boost)!=0;
        boost_age_=boost&&!boosting_?0.0f:std::min(1.0f,boost_age_+dt);
        boosting_=boost;
        const float surge=pulse(boost_age_,.14f,.80f);
        const float speed=smooth((speed_f_-200)/1750);
        const bool vertical_valid=(in.flags&soar_up_down_valid)!=0;
        const float dive=vertical_valid?(in.soar_up_down==0?1.0f:0.0f):smooth((-vz_f_-150)/900);
        const float climb=vertical_valid?(in.soar_up_down==2?1.0f:0.0f):smooth((vz_f_-150)/900);
        const float side_signal=lat_f_*.005f-yaw_f_*.088f+turn_f_*.24f;
        const float down=1-smooth((-in.pitch-26)/48);

        Effect out;
        out.active=true;
        out.roll_limit=bank_limit(strength,first_person?8.0f:14.0f,first_person?10.5f:18.0f);
        const float bank_target=std::clamp(side_signal*strength*(first_person?.58f:1.0f),-out.roll_limit,out.roll_limit)*(first_person?down:1.0f);
        bank_f_=ease(bank_f_,bank_target,dt,.12f);
        out.roll=std::clamp(bank_f_,-out.roll_limit,out.roll_limit);

        const float charge=smooth(age_/.14f);
        const float release=smooth((age_-hold_end)/.38f);
        const float look_target=shot_fade_*charge*(1.0f-release);
        shot_w_f_=ease(shot_w_f_,look_target,dt,cancel_shot_?.035f:.06f);
        if(look_target<=0.0f&&shot_w_f_<.005f)shot_w_f_=0.0f;
        const float burst_pulse=shot_fade_*pulse(std::max(0.0f,age_-hold_end),.18f,burst_end-hold_end);
        out.shot_weight=shot_w_f_;

        if(first_person){
            const float g_height=std::clamp(-az_f_*.0014f,-2.4f,1.8f)*strength;
            const float h_target=std::clamp(std::lerp(g_height,-3.2f*strength,shot_w_f_)+1.5f*burst_pulse*strength,-3.4f,2.0f);
            const float fov_target=std::lerp((4.0f+8.5f*speed+6.5f*surge)*strength,-5.5f*strength,shot_w_f_)+12.0f*burst_pulse*strength;
            const float pitch_target=std::clamp(std::lerp((1.0f*climb-1.2f*dive)*strength,2.2f*strength,shot_w_f_)-1.5f*burst_pulse*strength,-6.0f,6.0f);
            const float fp_resp=shot_w_f_>.05f?.065f:.11f;
            height_f_=ease(height_f_,h_target,dt,fp_resp);
            fov_f_=ease(fov_f_,fov_target,dt,fp_resp);
            pitch_f_=ease(pitch_f_,pitch_target,dt,fp_resp);
            out.height=std::clamp(height_f_,-3.4f,2.0f);
            out.fov=fov_f_;
            out.pitch=std::clamp(pitch_f_,-6.0f,6.0f);
        }else{
            const float d_target=(6.0f+24.0f*speed+14.0f*dive+22.0f*surge+26.0f*burst_pulse)*strength;
            const float h_target=(12.0f*dive-5.0f*climb)*strength;
            const float fov_target=std::lerp((5.0f+9.0f*speed+6.0f*surge)*strength,-4.0f*strength,shot_w_f_)+12.0f*burst_pulse*strength;
            const float side_target=std::lerp(1.0f,.38f,shot_w_f_*std::min(1.0f,strength));
            dist_f_=ease(dist_f_,d_target,dt,.13f);
            height_f_=ease(height_f_,h_target,dt,.13f);
            fov_f_=ease(fov_f_,fov_target,dt,.11f);
            side_f_=ease(side_f_,side_target,dt,.11f);
            out.distance=dist_f_;
            out.height=height_f_;
            out.fov=fov_f_;
            out.side_scale=side_f_;
            out.lag_limit=0;
        }
        return out;
    }
};
}
