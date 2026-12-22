#pragma once
#include "HeadRotation.hpp"

namespace wuwa_climb_view {
class Stability {
    std::array<uint64_t,5> identity_{};
    wuwa_head_rotation::Vec local_{};
    uint64_t tick_{};
    bool active_{},ready_{};
public:
    uint64_t filtered_frames{},bounded_frames{};
    void reset(){identity_={};local_={};tick_=0;active_=ready_=false;}
    wuwa_head_rotation::Vec apply(const wuwa_head_rotation::Vec& head,const wuwa_head_rotation::Vec& root,
        const wuwa_head_rotation::Quat& frame,const std::array<uint64_t,5>& identity,uint64_t now,bool climbing,
        bool airborne=false){
        using namespace wuwa_head_rotation;
        if(!wuwa_eye::finite(head)||!wuwa_eye::finite(root)){reset();return head;}
        Vec relative{};for(size_t i=0;i<3;++i)relative[i]=head[i]-root[i];
        const auto target=rotate(inverse(frame),relative);
        const bool continuous=ready_&&identity==identity_&&now>=tick_&&now-tick_<=250;
        if(!continuous){local_=target;active_=false;}
        if(!climbing&&!active_){local_=target;}
        else{
            const auto dt=continuous?static_cast<float>(now-tick_):0.0f;
            float smoothing_ms=climbing?120.f:80.f;
            if(airborne){
                // Preserve small alternating animation motion filtering. Catch
                // up faster only when the local eye travels beyond that band.
                float gap2{};
                for(size_t i=0;i<3;++i){const float delta=target[i]-local_[i];gap2+=delta*delta;}
                smoothing_ms=std::lerp(52.f,42.f,std::clamp(std::sqrt(gap2)-2.5f,0.f,1.f));
            }
            const auto alpha=-std::expm1(-dt/smoothing_ms);
            float difference2{};
            for(size_t i=0;i<3;++i){local_[i]+=alpha*(target[i]-local_[i]);const float delta=local_[i]-target[i];difference2+=delta*delta;}
            // Filter only animation relative to the current root; never hold an old world position.
            if(difference2>64){const float scale=8/std::sqrt(difference2);
                for(size_t i=0;i<3;++i)local_[i]=target[i]+(local_[i]-target[i])*scale;++bounded_frames;}
            if(!climbing&&difference2<0.0025f){local_=target;active_=false;}
            ++filtered_frames;
        }
        if(climbing)active_=true;
        identity_=identity;tick_=now;ready_=true;
        const auto offset=rotate(frame,local_);Vec output=root;
        for(size_t i=0;i<3;++i)output[i]+=offset[i];
        return output;
    }
};
}
