#pragma once
#include "AnimationSampleClock.hpp"
#include "BodyMoveInput.hpp"
#include <algorithm>
#include <cmath>

namespace wuwa_soft_body_turn {
struct Decision {
    float yaw{},error{},step{},velocity{};
    bool apply{},rebased{},turning{};
    const char* reason{"SOFT_TURN_GAME_OWNS_POSE"};
};
class Policy {
    wuwa_animation_clock::Reading clock_{};
    uint64_t generation_{},epoch_{},action_{},tick_{};
    float velocity_{},live_{},control_{},error_{},residue_{};
    double stationary_ms_{};
    bool ready_{},turning_{};
public:
    static constexpr float free_degrees=60,settle_degrees=52,max_speed=180,acceleration=720;
    void reset(){*this=Policy{};}
    Decision update(float live,float control,float vx,float vy,const wuwa_body_input::Frame& input,
                    uint64_t generation,uint64_t now,wuwa_animation_clock::Reading clock,bool allowed,
                    float free_angle=free_degrees,float settle_angle=settle_degrees,float response=1,
                    double settle_wait_ms=200.0){
        Decision out;out.yaw=live;
        const bool finite=std::isfinite(live)&&std::isfinite(control)&&std::isfinite(vx)&&std::isfinite(vy);
        const bool moving=input.forward||input.backward||input.left||input.right||!finite||std::hypot(vx,vy)>2;
        if(!allowed||!input.valid||input.action||moving){reset();out.reason=moving?"SOFT_TURN_MOVEMENT_PASSTHROUGH":"SOFT_TURN_ACTION_OR_SCOPE_PASSTHROUGH";return out;}
        const auto elapsed=wuwa_animation_clock::elapsed_ms(clock_,clock);
        const bool continuous=ready_&&generation_==generation&&epoch_==input.epoch&&action_==input.action_revision&&
            now>=tick_&&now-tick_<=100&&elapsed&&*elapsed<=100;
        const auto seed=[&]{clock_=clock;tick_=now;generation_=generation;epoch_=input.epoch;action_=input.action_revision;
            live_=live;control_=control;error_=std::remainder(control-live,360.0f);velocity_=residue_=0;stationary_ms_=0;turning_=false;ready_=true;};
        if(!continuous){seed();out.reason="SOFT_TURN_NEW_SCOPE_SETTLING";return out;}
        if(*elapsed==0){out.turning=turning_;out.velocity=velocity_;out.reason="SOFT_TURN_SAME_PRECISE_SAMPLE";return out;}
        const float dt=static_cast<float>(*elapsed/1000.0),speed=max_speed*response;
        const float live_delta=std::remainder(live-live_,360.0f),control_delta=std::remainder(control-control_,360.0f);
        if(turning_&&std::abs(live_delta)>speed*dt+2){seed();out.reason="SOFT_TURN_ENGINE_POSE_HANDOFF";return out;}
        // Preserve turn direction across +/-180 while keeping a bounded relative
        // demand. Fast camera turns do not queue multiple full body revolutions.
        error_+=control_delta-live_delta;
        if(std::abs(error_)>210)error_=std::remainder(control-live,360.0f);
        out.error=error_;clock_=clock;tick_=now;live_=live;control_=control;stationary_ms_+=*elapsed;
        if(!turning_&&std::abs(error_)<=free_angle){velocity_=residue_=0;out.reason="SOFT_TURN_FREE_LOOK_BAND";return out;}
        if(stationary_ms_<settle_wait_ms){out.reason="SOFT_TURN_WAIT_FOR_STATIONARY_BODY";return out;}
        if(turning_&&std::abs(error_)<=settle_angle+0.2f){
            velocity_=residue_=0;turning_=false;out.rebased=true;out.reason="SOFT_TURN_SETTLED_CURRENT_POSE";return out;
        }
        turning_=true;const float direction=error_>=0?1.0f:-1.0f;
        const float gap=(std::max)(0.0f,std::abs(error_)-settle_angle);
        const float desired=direction*(std::min)(speed,4*response*gap),previous_velocity=velocity_;
        velocity_+=std::clamp(desired-velocity_,-acceleration*response*dt,acceleration*response*dt);
        if(direction*residue_<0)residue_=0;
        const float pending=direction*residue_+(std::max)(0.0f,direction*(previous_velocity+velocity_)*0.5f*dt);
        const float distance=(std::min)({gap,speed*dt,pending});
        residue_=direction*(distance>=0.005f?pending-distance:pending);
        out.step=direction*distance;out.yaw=std::remainder(live+out.step,360.0f);
        out.velocity=velocity_;out.turning=true;out.apply=distance>=0.005f;
        out.reason=out.apply?"SOFT_TURN_PROGRESSIVE_IDLE_TARGET":"SOFT_TURN_SUB_QUANTUM_STEP";return out;
    }
};
}
