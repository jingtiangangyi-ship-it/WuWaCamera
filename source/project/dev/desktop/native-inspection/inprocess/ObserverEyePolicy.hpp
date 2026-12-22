#pragma once
#include "AnimatedEyeAnchor.hpp"
#include <ostream>

namespace wuwa_observer_eye {
using Vec=wuwa_eye::Vec;
using Identity=std::array<uint64_t,5>;
class Policy {
    Identity owner_{};Vec relative_{};uint64_t tick_{};bool active_{};
    uint64_t updates_{},resets_{},bounded_{};float radius_{},max_center_lag_{};
    Vec last_center_{},last_reference_{};
public:
    void reset(){if(active_)++resets_;active_=false;owner_={};tick_=0;}
    bool active()const{return active_;}
    std::optional<Vec> update(const Identity& owner,const Vec& root,const Vec& center,const Vec& model_eye,
                             float yaw,uint64_t now,double delta_ms,bool tight_follow=false){
        const float radius=std::hypot(model_eye[0]-center[0],model_eye[1]-center[1]);
        if(!std::all_of(owner.begin(),owner.end(),[](auto v){return v!=0;})||
           !wuwa_eye::finite(root)||!wuwa_eye::finite(center)||!wuwa_eye::finite(model_eye)||
           !std::isfinite(yaw)||std::abs(yaw)>1e6f||!std::isfinite(delta_ms)||delta_ms<0||radius<1||radius>24){reset();return {};}
        Vec target{};float distance2{};
        for(size_t i=0;i<3;++i){target[i]=center[i]-root[i];distance2+=target[i]*target[i];}
        if(distance2>600*600){reset();return {};}
        if(!active_||owner_!=owner||now<tick_||now-tick_>250||delta_ms>250){
            relative_=target;relative_[2]=model_eye[2]-root[2];radius_=radius;owner_=owner;active_=true;
        }else{
            // Filter animation in unrotated root-relative world axes. Root translation and mouse yaw stay immediate.
            // Shorten tau smoothly during large torso lean/stop swings, and lock tightly during airborne/gliding drops.
            const float raw_lag=std::hypot(target[0]-relative_[0],target[1]-relative_[1]);
            const float t=std::clamp((raw_lag-2.0f)/6.0f,0.0f,1.0f);
            const float smooth_t=t*t*(3.0f-2.0f*t);
            const float tau=tight_follow?(10.0f-4.0f*smooth_t):(35.0f-21.0f*smooth_t);
            const float alpha=-std::expm1(-static_cast<float>(delta_ms)/tau);
            for(size_t i=0;i<2;++i)relative_[i]+=alpha*(target[i]-relative_[i]);
            // Filter the current world-space pose once, including mesh offsets, rather than filtering a delayed eye again.
            relative_[2]+=alpha*(model_eye[2]-root[2]-relative_[2]);
            radius_+=alpha*(radius-radius_);
        }
        const float lag=std::hypot(relative_[0]-target[0],relative_[1]-target[1]);
        const float limit=tight_follow?1.5f:std::min(8.0f,radius_+4.0f);
        if(lag>limit){
            for(size_t i=0;i<2;++i)relative_[i]=target[i]+(relative_[i]-target[i])*limit/lag;
            ++bounded_;
        }
        max_center_lag_=std::max(max_center_lag_,std::min(lag,limit));
        constexpr float radians=0.017453292519943295f;const float angle=std::remainder(yaw,360.0f)*radians;
        const float z_limit=tight_follow?1.5f:8.0f;
        relative_[2]=std::clamp(relative_[2],model_eye[2]-root[2]-z_limit,model_eye[2]-root[2]+z_limit);
        Vec result{root[0]+relative_[0]+radius_*std::cos(angle),root[1]+relative_[1]+radius_*std::sin(angle),root[2]+relative_[2]};
        if(!wuwa_eye::finite(result)){reset();return {};}
        last_center_={root[0]+relative_[0],root[1]+relative_[1],center[2]};last_reference_=result;
        tick_=now;++updates_;return result;
    }
    void report(std::ostream& out)const{
        out<<"{\"active\":"<<(active_?"true":"false")<<",\"updates\":"<<updates_<<",\"resets\":"<<resets_
           <<",\"bounded_center_frames\":"<<bounded_<<",\"eye_radius_cm\":"<<radius_<<",\"max_center_lag_cm\":"<<max_center_lag_
           <<",\"center\":["<<last_center_[0]<<','<<last_center_[1]<<','<<last_center_[2]<<"],\"reference\":["
           <<last_reference_[0]<<','<<last_reference_[1]<<','<<last_reference_[2]
           <<"],\"yaw_source\":\"PLAYER_CONTROL\",\"height_source\":\"CURRENT_MODEL_EYE_SINGLE_FILTER\",\"movement_or_actor_writes\":false,\"game_visual_verified\":false}";
    }
};
}
