#pragma once
#include "SoaringCameraDirector.hpp"
#include <cstdint>

namespace wuwa_motor_camera {
inline bool matches_any(int position,bool riding,int vehicle_type){
    return (position==5||riding)&&vehicle_type==6;
}
inline bool matches(int position,bool riding,int vehicle_type,int motor_sub_state){
    return matches_any(position,riding,vehicle_type)&&motor_sub_state!=5;
}
class Follow {
    uint64_t observe_until_{};
    float yaw_{},target_yaw_{},resume_age_{};
    bool ready_{},target_ready_{};
public:
    void reset(){*this={};}
    float update(uint64_t now,float dt,bool gamepad,bool manual,float camera_yaw,float vehicle_yaw,
        float speed,bool yaw_valid,bool drift,bool enabled){
        if(!enabled){reset();return camera_yaw;}
        if(manual){
            observe_until_=now+(gamepad?1200U:1600U);ready_=false;target_ready_=false;resume_age_=0;return camera_yaw;
        }
        if(now<observe_until_||!yaw_valid||speed<=150){ready_=false;target_ready_=false;resume_age_=0;return camera_yaw;}
        const float step_dt=std::clamp(dt,0.0f,.1f);
        if(!ready_){yaw_=camera_yaw;ready_=true;resume_age_=0;}
        if(!target_ready_){target_yaw_=vehicle_yaw;target_ready_=true;}
        else if(step_dt>0){
            // Low-pass filter chassis yaw first so uneven-terrain ±2 deg bumps never whip the chase camera.
            const float target_err=std::remainder(vehicle_yaw-target_yaw_,360.0f);
            target_yaw_=std::remainder(target_yaw_+target_err*(-std::expm1(-step_dt/.25f)),360.0f);
        }
        resume_age_=std::min(1.0f,resume_age_+step_dt);
        const float resume_w=wuwa_traversal_camera::smooth(resume_age_/.40f);
        const float speed_weight=wuwa_traversal_camera::smooth((speed-150)/1600);
        const float delta=std::remainder(target_yaw_-yaw_,360.0f);
        const float dead_zone=drift?20.0f:3.0f;
        const float excess=delta-std::clamp(delta,-dead_zone,dead_zone);
        if(std::abs(excess)<.001f||step_dt<=0)return yaw_;
        // Exponential proportional follow avoids single-frame full-delta snaps while smoothly tracking corners.
        const float tau=drift?1.05f:std::lerp(.65f,.42f,speed_weight);
        const float desired_step=excess*(-std::expm1(-step_dt/tau))*resume_w;
        const float limit=std::lerp(28.0f,95.0f,speed_weight)*step_dt*(drift?.45f:1.0f)*resume_w;
        yaw_=std::remainder(yaw_+std::clamp(desired_step,-limit,limit),360.0f);
        return yaw_;
    }
};
// Unified motorcycle camera director handling BOTH ground riding AND motorcycle wing-flight (substate 5)
// through a single continuous set of filters so ground <-> air transitions never snap or reset!
class Director {
    bool active_{},boosting_{},airborne_{},flying_{},cancel_shot_{};
    float speed_f_{},prev_speed_f_{},accel_f_{},vz_f_{},turn_f_{};
    float boost_age_{1},landing_age_{1},landing_gain_{},air_time_{},peak_air_time_{},wheelie_time_{},fly_age_{},fly_grace_{},shot_fade_{};
    float dist_f_{},height_f_{},fov_f_{},swing_f_{},bank_f_{},pitch_f_{},roll_cap_f_{};
public:
    void reset(){*this={};}
    wuwa_traversal_camera::Effect update(const wuwa_traversal_camera::Frame& in,
        bool motor_enabled,int motor_intensity,bool first_person,
        bool soar_enabled=false,int soar_intensity=0,bool soar_takeoff_shot=true){
        using namespace wuwa_traversal_camera;
        if(!matches_any(in.position,in.riding,in.vehicle_type)||ignored_air_mode(in.move)){
            reset();return {};
        }
        const float dt=std::clamp(in.dt,0.0f,.25f);
        // Hysteresis prevents substate 5 <-> 3 flicker when gliding/soaring on the motorcycle.
        bool is_fly=(in.motor_sub_state==5);
        if(!is_fly&&flying_&&in.motor_sub_state==3){
            fly_grace_+=dt;
            is_fly=fly_grace_<=.28f;
        }else if(is_fly){
            fly_grace_=0;
        }else{
            fly_grace_=0;
        }

        const bool ground_active=motor_enabled&&motor_intensity>0;
        const bool fly_active=soar_enabled&&soar_intensity>0;
        if(!ground_active&&!fly_active){
            reset();return {};
        }

        const float motor_s=ground_active?scale(motor_intensity):0.0f;
        const float soar_s=fly_active?scale(soar_intensity):0.0f;
        if(!active_){
            speed_f_=prev_speed_f_=in.speed;
            vz_f_=in.vertical_speed;
            accel_f_=0;turn_f_=0;
            active_=true;
            flying_=is_fly;
            if(is_fly&&fly_active){
                fly_age_=0;cancel_shot_=false;shot_fade_=soar_takeoff_shot&&!in.manual_look?1.0f:0.0f;
            }
        }else{
            if(is_fly&&!flying_){
                fly_age_=0;cancel_shot_=false;
                shot_fade_=fly_active&&soar_takeoff_shot&&!in.manual_look?1.0f:0.0f;
            }else if(is_fly){
                fly_age_=std::fmod(fly_age_+dt,4096.0f);
            }else{
                shot_fade_=0;
            }
            flying_=is_fly;
            if(dt>0){
                speed_f_=ease(speed_f_,in.speed,dt,.18f);
                vz_f_=ease(vz_f_,in.vertical_speed,dt,.16f);
                const float raw_accel=std::clamp((speed_f_-prev_speed_f_)/std::max(dt,.008f),-2200.0f,2200.0f);
                accel_f_=ease(accel_f_,raw_accel,dt,.24f);
                prev_speed_f_=speed_f_;
            }
        }

        if(is_fly&&(in.manual_look||!soar_takeoff_shot))cancel_shot_=true;
        if(cancel_shot_)shot_fade_=std::max(0.0f,shot_fade_-std::max(dt,.001f)/.18f);
        if(fly_age_>=1.55f)shot_fade_=0;

        const bool boost=(in.flags&(motor_boost|soar_boost))!=0;
        const bool raw_air=in.motor_sub_state==3&&!is_fly;
        if(raw_air){
            air_time_+=dt;
            peak_air_time_=std::max(peak_air_time_,air_time_);
        }else{
            if(airborne_&&!is_fly&&peak_air_time_>=.28f){
                landing_age_=0.0f;
                landing_gain_=smooth((peak_air_time_-.28f)/.40f);
            }
            air_time_=0.0f;
            peak_air_time_=0.0f;
        }
        // Filter out brief wheel hops (<240ms) and single-frame wheelie lifts (<160ms) over bumpy terrain so bumps never jolt the camera.
        const float air_weight=raw_air?smooth((air_time_-.24f)/.22f):0.0f;
        wheelie_time_=(in.motor_sub_state==2&&!is_fly)?(wheelie_time_+dt):0.0f;
        const float wheelie_weight=smooth((wheelie_time_-.16f)/.18f);
        const bool drift=(in.flags&motor_drifting)!=0||in.motor_sub_state==4;
        const bool braking=(in.flags&motor_braking)!=0&&!is_fly;
        boost_age_=boost&&!boosting_?0.0f:std::min(1.0f,boost_age_+dt);
        landing_age_=std::min(1.0f,landing_age_+dt);
        boosting_=boost;airborne_=raw_air;

        const float surge=pulse(boost_age_,.14f,.85f);
        const float landing=(1-smooth(landing_age_/.32f))*landing_gain_;
        const float speed=smooth((speed_f_-80)/1500);
        // Acceleration deadzone eliminates steady high-speed cruise micro-jitter while preserving crisp throttle punch.
        const float throttle=smooth((accel_f_-140)/1150);
        const float brake=braking?.85f:0.0f;

        // Continuous weighted steering blend (never max-magnitude sign-flipping between competing signals!).
        const float from_input=std::clamp(in.turn_rate/42.0f,-1.0f,1.0f);
        const float from_heading=std::clamp(in.heading_rate/65.0f,-1.0f,1.0f);
        const float from_slip=std::clamp(in.slip_angle/34.0f,-1.0f,1.0f);
        const float from_yaw=std::clamp(in.yaw_rate/90.0f,-1.0f,1.0f);
        float raw_turn=is_fly?
            std::clamp(0.55f*from_yaw+0.45f*from_input,-1.0f,1.0f):
            std::clamp(0.95f*from_heading+0.68f*from_input+(drift?0.35f*from_slip:0.0f),-1.0f,1.0f);
        // Gentle straight-line deadzone swallows micro chassis wobble on rough terrain.
        if(std::abs(raw_turn)<.06f)raw_turn=0.0f;
        else raw_turn=(raw_turn>0?1.0f:-1.0f)*((std::abs(raw_turn)-.06f)/.94f);
        turn_f_=ease(turn_f_,std::clamp(raw_turn,-1.0f,1.0f),dt,.18f);

        // Compute target outputs for either ground racing OR motorcycle wing flight (0 when that mode is off),
        // then feed into the SAME continuous smoothers so ground <-> flight transition is 100% butter-smooth!
        float d_target=0,h_target=0,fov_target=0,lat_target=0,pitch_target=0,bank_target=0,cap_target=0;
        float shot_w=0;

        if(is_fly){
            if(fly_active){
                cap_target=bank_limit(soar_s,first_person?8.5f:14.0f,first_person?11.0f:18.0f);
                const float down=1-smooth((-in.pitch-26)/48);
                bank_target=std::clamp(-turn_f_*cap_target,-cap_target,cap_target)*(first_person?down:1.0f);
                const float dive=smooth((-vz_f_-150)/900);
                const float climb=smooth((vz_f_-150)/900);
                const float charge=smooth(fly_age_/.18f);
                const float release=smooth((fly_age_-.55f)/.30f);
                const float settle=smooth((fly_age_-.85f)/.70f);
                shot_w=shot_fade_*charge*(1.0f-settle);
                auto shot=[&](float base,float charging,float burst){
                    return std::lerp(base,std::lerp(charging*charge,burst,release),shot_w);
                };
                if(first_person){
                    h_target=std::clamp(shot(0.0f,-2.6f*soar_s,1.4f*soar_s),-3.2f,2.0f);
                    fov_target=shot((4.5f+8.5f*speed+6.0f*surge)*soar_s,-4.5f*soar_s,14.0f*soar_s);
                    pitch_target=std::clamp(shot((1.2f*climb-1.4f*dive)*soar_s,2.0f*soar_s,-1.6f*soar_s),-6.0f,6.0f);
                }else{
                    // Full-vehicle wing deployment close-up -> surge -> soaring cruise on the SAME vehicle rig!
                    d_target=shot((10.0f+32.0f*speed+18.0f*dive+28.0f*surge)*soar_s,-42.0f*soar_s,52.0f*soar_s);
                    h_target=shot((12.0f*dive-6.0f*climb)*soar_s,-14.0f*soar_s,6.0f*soar_s);
                    fov_target=shot((5.0f+8.5f*speed+6.0f*surge)*soar_s,-4.0f*soar_s,14.5f*soar_s);
                    lat_target=-16.0f*turn_f_*soar_s;
                }
            }
        }else if(ground_active){
            cap_target=bank_limit(motor_s,first_person?10.0f:8.0f,first_person?13.0f:11.0f);
            const float turn_activity=drift?1.25f:(0.32f+0.68f*speed);
            bank_target=std::clamp(-turn_f_*turn_activity*cap_target,-cap_target,cap_target);
            if(first_person){
                fov_target=(14.5f*speed+6.5f*surge-2.2f*brake*speed)*motor_s;
                h_target=std::clamp((-1.8f*throttle-1.2f*brake-3.0f*landing+.8f*air_weight)*motor_s,-3.2f,2.0f);
                pitch_target=std::clamp((-1.8f*throttle-2.0f*surge+2.4f*brake+1.8f*landing-1.4f*air_weight)*motor_s,-6.0f,6.0f);
            }else{
                // Delta applied directly on top of the game's full-vehicle native chase camera:
                // hugs the whole motorcycle slightly closer at rest (-24cm), stretches vividly on throttle/nitro,
                // swings smoothly to the outside on turns & drifts while keeping the ENTIRE bike heroically framed!
                d_target=(-24.0f+24.0f*speed+(26.0f+34.0f*speed)*throttle+44.0f*surge-18.0f*brake+28.0f*air_weight)*motor_s;
                h_target=(4.0f+22.0f*air_weight-10.0f*wheelie_weight-4.0f*brake-8.0f*landing)*motor_s;
                fov_target=((12.0f-2.5f*brake)*speed+2.5f*throttle+6.5f*surge)*motor_s;
                lat_target=-(drift?54.0f:24.0f)*turn_f_*turn_activity*motor_s;
            }
        }

        const float smooth_t=is_fly&&shot_w>.05f?.12f:.24f;
        dist_f_=ease(dist_f_,d_target,dt,smooth_t);
        height_f_=ease(height_f_,h_target,dt,smooth_t);
        fov_f_=ease(fov_f_,fov_target,dt,.18f);
        swing_f_=ease(swing_f_,lat_target,dt,drift?.15f:.18f);
        bank_f_=ease(bank_f_,bank_target,dt,.16f);
        pitch_f_=ease(pitch_f_,pitch_target,dt,.18f);
        roll_cap_f_=ease(roll_cap_f_,cap_target,dt,.22f);

        Effect out;
        const bool any_enabled_for_state=(is_fly?fly_active:ground_active);
        const bool still_settling=std::abs(dist_f_)>.1f||std::abs(height_f_)>.1f||std::abs(fov_f_)>.05f||std::abs(bank_f_)>.05f||std::abs(swing_f_)>.1f;
        if(!any_enabled_for_state&&!still_settling){
            return {};
        }
        out.active=true;
        out.roll_limit=std::max(roll_cap_f_,std::abs(bank_f_)+.25f);
        out.roll=std::clamp(bank_f_,-out.roll_limit,out.roll_limit);
        out.fov=fov_f_;
        out.height=first_person?std::clamp(height_f_,-3.2f,2.0f):height_f_;
        out.pitch=first_person?std::clamp(pitch_f_,-6.0f,6.0f):0.0f;
        out.distance=first_person?0.0f:dist_f_;
        out.lateral=first_person?0.0f:swing_f_;
        out.shot_weight=shot_w;
        out.lag_limit=0;
        return out;
    }
};
}
