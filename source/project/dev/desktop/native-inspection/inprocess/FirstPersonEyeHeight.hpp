#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace wuwa_eye_height {
class Transition {
    std::array<uint64_t,6> owner_{};
    uint64_t tick_{},special_tick_{};
    float weight_{1};
public:
    void reset(){owner_={};tick_=special_tick_=0;weight_=1;}
    float weight()const{return weight_;}
    float update(const std::array<uint64_t,6>& owner,uint64_t now,bool special){
        if(owner!=owner_||!tick_||now<tick_||now-tick_>250){
            owner_=owner;tick_=now;special_tick_=special?now:0;weight_=special?0.0f:1.0f;
        }
        if(special)special_tick_=now;
        // Retain the middle eye through the dismount/landing handoff before raising it.
        const bool middle=special||(special_tick_&&now-special_tick_<300);
        const float step=static_cast<float>(now-tick_)/(middle?180.0f:350.0f);
        weight_=std::clamp(weight_+(middle?-step:step),0.0f,1.0f);tick_=now;
        return weight_;
    }
};
}
