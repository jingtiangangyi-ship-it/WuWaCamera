#pragma once
#include "ActionAnchorPolicy.hpp"
#include <algorithm>
#include <cmath>

namespace wuwa_sprint {
struct State { bool verified{}, ground_sprint{}; };
class Lowering {
    wuwa_action_anchor::Identity owner_{};
    uint64_t tick_{};
    bool initialized_{};
    float down_{};
public:
    static constexpr float maximum_cm=3.0f;
    void reset(){owner_={};tick_=0;initialized_=false;down_=0;}
    float update(const wuwa_action_anchor::Identity& identity,wuwa_action_anchor::Kind kind,
                 const State& state,uint64_t now){
        if(!identity.actor||!identity.mesh||!identity.asset||kind!=wuwa_action_anchor::Kind::ground||!state.verified){
            reset();return 0;
        }
        if(!initialized_||!wuwa_action_anchor::same(identity,owner_)||now<tick_||now-tick_>250){
            reset();owner_=identity;tick_=now;initialized_=true;return 0;
        }
        const auto elapsed=now-tick_;tick_=now;
        const float target=state.ground_sprint?maximum_cm:0.0f;
        // Move only the root-relative vertical offset; world travel and mouse look remain immediate.
        const float step=maximum_cm*static_cast<float>(elapsed)/250.0f;
        down_+=std::clamp(target-down_,-step,step);
        return down_;
    }
};
}
