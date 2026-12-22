#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace wuwa_view_angle {
struct Limits {float body_follow_yaw{90},pitch_min{-75},pitch_max{75};bool action_yaw{};};
inline float wrap(float angle){return std::remainder(angle,360.0f);}
inline bool finite(float value){return std::isfinite(value)&&std::abs(value)<=1.0e6f;}
inline float pitch(float requested,const Limits& limits){return std::clamp(wrap(requested),limits.pitch_min,limits.pitch_max);}
inline float yaw(float requested,float body,float half){return wrap(body+std::clamp(wrap(requested-body),-half,half));}
inline bool neck_safe_yaw(float eye_x,float eye_y,float neck_x,float neck_y,float& center){
    const float x=eye_x-neck_x,y=eye_y-neck_y;
    const float distance=std::hypot(x,y);
    if(!std::isfinite(distance)||distance<3||distance>35)return false;
    center=std::atan2(y,x)*57.295779513f;
    return true;
}
inline float limit_toward_neck(float previous,float requested,float safe_center){
    const float offset=wrap(previous-safe_center);
    const float delta=wrap(requested-previous);
    const float accepted=std::clamp(delta,-std::max(0.0f,90+offset),std::max(0.0f,90-offset));
    return accepted==delta?requested:wrap(previous+accepted);
}
class IdleObservation {
    bool active_{};
    float center_{},last_{};
public:
    static constexpr float half_angle=90,soft_start=75;
    void reset(){active_=false;}
    bool active()const{return active_;}
    float last()const{return last_;}
    void commit(float view){last_=view;}
    float constrain(float view,float half=half_angle)const{return yaw(view,center_,half);}
    void enter(float body,float view){if(!active_){center_=body;last_=view;active_=true;}}
    void track(float body,float view){enter(body,view);center_=body;}
    float accept(float requested,bool constrain=true,float half=half_angle,float soft=soft_start){
        if(!active_||!constrain){last_=requested;return requested;}
        const float original=wrap(last_-center_),offset=original,delta=wrap(requested-last_);
        // Integrate outward motion through a soft stop; inward motion stays immediate.
        const float sign=delta>=0?1.0f:-1.0f,current=sign*offset,travel=std::abs(delta);
        float next=current;
        if(current<half){
            const float linear=std::min(travel,std::max(0.0f,soft-current));
            next+=linear;
            const float remaining=travel-linear;
            if(remaining>0)next=half-(half-next)*std::exp(-remaining/(half-soft));
            if(half-next<0.01f)next=half;
        }
        next*=sign;
        if(std::abs(next-original-delta)<0.00001f){last_=requested;return requested;}
        last_=wrap(last_+next-original);return last_;
    }
};
}
