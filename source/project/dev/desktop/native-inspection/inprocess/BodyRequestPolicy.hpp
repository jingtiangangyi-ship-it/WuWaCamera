#pragma once
#include <cmath>
#include <cstdint>

namespace wuwa_body_request {
struct Decision {
    float yaw{}, delta{};
    bool apply{}, reverse{}, held{}, recovering{};
};
class Policy {
    float control_{};
    uint64_t tick_{};
    bool ready_{}, moving_{}, reverse_{}, recovering_{};
public:
    void reset(){*this=Policy{};}
    void handoff(){ready_=moving_=reverse_=false;recovering_=true;}
    Decision update(float root,float control,float vx,float vy,float incoming,bool native_yaw,
                    uint64_t now){
        Decision out;out.yaw=root;
        if(!std::isfinite(root)||!std::isfinite(control)||!std::isfinite(vx)||
           !std::isfinite(vy)||!std::isfinite(incoming)){handoff();out.recovering=true;return out;}
        const bool continuous=ready_&&now>=tick_&&now-tick_<=100;
        const float delta=continuous?std::remainder(control-control_,360.0f):0;
        const float speed=std::hypot(vx,vy);
        const bool moving=speed>(moving_?2.0f:5.0f);
        const float angle=control*0.017453292519943295f;
        const float backwards=-(vx*std::cos(angle)+vy*std::sin(angle));
        const bool reverse=moving&&backwards>(reverse_?0.5f:2.0f);
        // A return from an action establishes a new origin. Continued velocity
        // alone is not new player intent and must not replay an absolute yaw.
        if(recovering_&&continuous&&moving&&!moving_)recovering_=false;
        if(!continuous){
            out.recovering=recovering_;out.held=reverse_;
            out.apply=recovering_&&native_yaw&&
                std::abs(std::remainder(incoming-root,360.0f))>0.02f;
        }else if(reverse&&!recovering_){
            out.yaw=std::remainder(control,360.0f);out.apply=true;
        }else if(moving&&std::abs(delta)>0.00001f){
            out.yaw=std::remainder(root+delta,360.0f);out.apply=true;
        }else if(recovering_&&native_yaw&&
                 std::abs(std::remainder(incoming-root,360.0f))>0.02f){
            out.apply=true;
        }else if(!moving&&reverse_&&native_yaw&&
                 std::abs(std::remainder(incoming-root,360.0f))>0.02f){
            out.apply=true;
        }
        if(moving)reverse_=reverse;
        moving_=moving;control_=control;tick_=now;ready_=true;
        out.delta=std::remainder(out.yaw-root,360.0f);
        out.reverse=reverse;out.held=reverse_;out.recovering=recovering_;
        return out;
    }
};
}
