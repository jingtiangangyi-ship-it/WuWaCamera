#pragma once
#include "FirstPersonEyeClearance.hpp"
#include <ostream>

namespace wuwa_ground_framing {
using Vec=wuwa_eye::Vec;
using Identity=std::array<uint64_t,5>;
class Policy {
    Identity owner_{};uint64_t tick_{},swap_tick_{};float pull_{},swap_pull_{};bool ready_{};
    uint64_t frames_{},adjusted_{},resets_{},body_limited_{},soft_restores_{},long_gaps_{};float maximum_{},max_step_{},limit_{};
public:
    void reset(){if(ready_)++resets_;ready_=false;pull_=0;tick_=0;swap_pull_=0;swap_tick_=0;}
    void arm_swap_pull(float pull,uint64_t now){
        if(std::isfinite(pull)&&pull>0.0f){swap_pull_=std::clamp(pull,0.0f,2.0f);swap_tick_=now;}
    }
    float pull()const{return pull_;}
    Vec apply(const Identity& owner,const wuwa_self::View& view,const wuwa_self::Geometry& geometry,uint64_t now,bool scope,bool enabled,double delta_ms=-1.0){
        const auto eye=view.position;
        if(!scope||!geometry.head_masked||!wuwa_self::valid(view,geometry)||geometry.actor!=owner[0]||geometry.mesh!=owner[2]||geometry.asset!=owner[3]||
           !std::all_of(owner.begin(),owner.end(),[](auto value){return value!=0;})){reset();return eye;}
        const bool same=ready_&&owner_==owner&&now>=tick_;
        const bool live_swap=(ready_&&!same&&now>=tick_&&now-tick_<=250)||
            (!ready_&&swap_tick_&&now>=swap_tick_&&now-swap_tick_<=250&&swap_pull_>0.0f);
        if(!same){
            if(live_swap&&!ready_)pull_=swap_pull_;
            else if(!live_swap)pull_=0;
        }
        swap_pull_=0;swap_tick_=0;
        const float previous=pull_;
        long_gaps_+=same&&now-tick_>250;
        const double raw_dt=(delta_ms>=0.0&&std::isfinite(delta_ms))?delta_ms:static_cast<double>(now-tick_);
        const float dt=same?static_cast<float>((std::min)(raw_dt,50.0)):0.0f;
        const auto forward=wuwa_self::basis(view).flat_forward;
        const auto point=[&](float amount){return wuwa_self::sub(eye,wuwa_self::mul(forward,amount));};
        const auto clear=[&](float amount){
            const auto position=point(amount);
            for(size_t i=0;i<geometry.count;++i){const auto& part=geometry.parts[i];
                if(std::strcmp(part.label,"HEAD")==0||std::strcmp(part.label,"HAIR")==0)continue;
                if(wuwa_self::length(wuwa_self::sub(position,wuwa_self::nearest(part,position)))<wuwa_eye_clearance::effective_radius(part,position,geometry.head_masked)+3.0f)return false;
            }return true;
        };
        limit_=0;
        if(clear(0)){
            if(clear(2))limit_=2;
            else {float low=0,high=2;for(unsigned i=0;i<6;++i){const float middle=(low+high)*0.5f;if(clear(middle))low=middle;else high=middle;}limit_=low;}
        }
        if(live_swap&&enabled)pull_=std::min(pull_,limit_);
        const float target=enabled?limit_:0;
        soft_restores_+=!enabled&&pull_>0.01f;
        const float alpha=-std::expm1(-dt/(target>pull_?80.0f:180.0f));
        pull_+=(target-pull_)*alpha;
        if(pull_>limit_){
            // The 3 cm framing margin can shrink while the actual 2 cm body
            // clearance remains valid. Release that spare margin smoothly.
            auto candidate=view;candidate.position=point(pull_);
            if(wuwa_eye_clearance::physical_contact(candidate,geometry).depth>0.01f){pull_=limit_;++body_limited_;}
        }
        owner_=owner;tick_=now;ready_=true;++frames_;adjusted_+=pull_>0.01f;maximum_=std::max(maximum_,pull_);
        if(same)max_step_=std::max(max_step_,std::abs(pull_-previous));
        return point(pull_);
    }
    void report(std::ostream& out)const{
        out<<"\"ground_body_framing\":{\"version\":2,\"eligible_frames\":"<<frames_<<",\"adjusted_frames\":"<<adjusted_
           <<",\"resets\":"<<resets_<<",\"current_pull_cm\":"<<pull_<<",\"max_pull_cm\":"<<maximum_
           <<",\"max_allowed_cm\":2,\"motion_independent\":true,\"body_limit_cm\":"<<limit_<<",\"body_limited_frames\":"<<body_limited_
           <<",\"soft_restore_frames\":"<<soft_restores_<<",\"long_gap_frames\":"<<long_gaps_<<",\"max_pull_step_cm\":"<<max_step_
           <<",\"eye_height_changed\":false,\"fov_changed\":false,\"actor_or_bones_written\":false},";
    }
};
}
