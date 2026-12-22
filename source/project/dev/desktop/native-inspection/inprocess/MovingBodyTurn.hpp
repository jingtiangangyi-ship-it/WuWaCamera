#pragma once
#include <cmath>
#include "NativeTickBodyFollowProfile.hpp"

namespace wuwa_moving_body {
struct Profile {uintptr_t registration{},name{},getter{};};
inline constexpr char getter_hex[]="488b42204533c94885c0410f95c14c03c84c894a20f20f10811c0400008b8124040000f2410f110041894008c3";
inline const char* current_getter_hex(){
    return wuwa_client::update38()?
        "488b42204533c94885c0410f95c14c03c84c894a20f20f10813c0400008b8144040000f2410f110041894008c3":getter_hex;
}
inline size_t velocity_offset(){return wuwa_client::update38()?0x43c:0x41c;}
inline Profile profile(){
    switch(wuwa_client::selected.load()){
    case wuwa_client::Build::cn_20261018:case wuwa_client::Build::bilibili_20261018:return {0x8622fd0,0x7bf9158,0x57bad80};
    case wuwa_client::Build::global_20261018:return {0x85ae790,0x7b8bd88,0x57a88f0};
    case wuwa_client::Build::portable:return {wuwa_client::from_cn(0x8622fd0),wuwa_client::from_cn(0x7bf9158),wuwa_client::from_cn(0x57bad80)};
    default:return {};
    }
}
struct Decision {float delta{};bool moving{},turn{},fresh{};};
class Intent {
    float yaw_{},sample_yaw_{};uint64_t tick_{};bool ready_{},moving_{};
public:
    void reset(){ready_=moving_=false;tick_=0;}
    void seed(float yaw,uint64_t now){yaw_=sample_yaw_=yaw;tick_=now;ready_=true;moving_=false;}
    Decision update(float yaw,float speed,uint64_t now){
        const bool continuous=ready_&&now>=tick_&&now-tick_<=100;
        const float delta=continuous?std::remainder(yaw-yaw_,360.0f):0;
        const bool fresh=continuous&&std::abs(std::remainder(yaw-sample_yaw_,360.0f))>0.00001f;
        moving_=std::isfinite(speed)&&speed>(moving_?2.0f:5.0f);
        const bool turn=moving_&&continuous&&std::abs(delta)>0.1f;
        // Standing never accumulates a turn to be applied when walking resumes.
        if(!moving_||!continuous||turn)yaw_=yaw;
        sample_yaw_=yaw;tick_=now;ready_=true;return {turn?delta:0,moving_,turn,fresh};
    }
};
}
