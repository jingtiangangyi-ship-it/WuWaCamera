#pragma once
#ifdef WUWA_DEVELOPER
#include "DeveloperSettings.hpp"
#include "SelfClearance.hpp"
#include "HeadRotation.hpp"

namespace wuwa_developer {
class Camera {
    std::array<uint64_t,4> owner_{};uint64_t revision_{},tick_{};
    wuwa_eye::Vec neutral_{},filtered_{};wuwa_head_rotation::Quat rotation_{0,0,0,1};bool valid_{};
public:
    void reset(){valid_=false;}
    wuwa_self::View apply(wuwa_self::View view,const wuwa_eye::Vec& root,const wuwa_eye::Vec& eye,const wuwa_eye::Vec& neck,
                         const wuwa_eye::Vec& input,const std::array<uint64_t,4>& owner,uint64_t now,const Values& v,uint64_t revision){
        if(!v[enabled]){reset();return view;}
        const bool moved=v[forward]||v[right]||v[up]||v[anchor]||v[position_amount]!=100||v[smooth_xy]||v[smooth_z];
        const bool rotated=v[pitch]!=100||v[yaw]!=100||v[roll]!=100||v[smooth_rotation];
        if(!moved&&!rotated){reset();return view;}
        using namespace wuwa_head_rotation;
        const auto player=quaternion(input),heading=quaternion({0,input[1],0});
        const auto target=v[anchor]==1?eye:v[anchor]==2?neck:view.position;
        wuwa_eye::Vec relative{};for(size_t i=0;i<3;++i)relative[i]=target[i]-root[i];relative=rotate(inverse(heading),relative);
        const auto animation=multiply(inverse(player),quaternion({view.pitch,view.yaw,view.roll}));
        if(!valid_||owner_!=owner||revision_!=revision||now<tick_||now-tick_>250){neutral_=filtered_=relative;rotation_=animation;valid_=true;}
        const float elapsed=static_cast<float>(now>=tick_?now-tick_:0);
        if(moved){
            for(size_t i=0;i<3;++i){const float target_component=neutral_[i]+(relative[i]-neutral_[i])*v[position_amount]/100.0f;
                const int tau=i==2?v[smooth_z]:v[smooth_xy];const float alpha=tau?-std::expm1(-elapsed/tau):1;
                filtered_[i]+=alpha*(target_component-filtered_[i]);}
            const auto world=rotate(heading,filtered_);for(size_t i=0;i<3;++i)view.position[i]=root[i]+world[i];
        }
        if(rotated){
            auto delta=angles(animation);delta[0]*=v[pitch]/100.0f;delta[1]*=v[yaw]/100.0f;delta[2]*=v[roll]/100.0f;
            const auto requested=quaternion(delta);const float alpha=v[smooth_rotation]?-std::expm1(-elapsed/v[smooth_rotation]):1;
            rotation_=blend(rotation_,requested,alpha);const auto look=angles(multiply(player,rotation_),input[1]);view.pitch=look[0];view.yaw=look[1];view.roll=look[2];
        }
        const auto axes=v[offset_space]?quaternion({view.pitch,view.yaw,view.roll}):heading;
        const auto offset=rotate(axes,{v[forward]/10.0f,v[right]/10.0f,v[up]/10.0f});
        for(size_t i=0;i<3;++i)view.position[i]+=offset[i];
        owner_=owner;revision_=revision;tick_=now;return view;
    }
};
}
#endif
