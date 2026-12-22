#pragma once
#include "AnimatedEyeAnchor.hpp"

namespace wuwa_parent_head {
struct Identity {
    uint64_t asset{};
    int32_t head{-1},neck{-1},count{};
    bool named_chain_verified{},component_space_verified{};
};
inline bool valid(const Identity& id) {
    return id.asset && id.named_chain_verified && id.component_space_verified && id.neck>=0 &&
        id.head>id.neck && id.head<id.count && id.count<=512;
}
class Anchor {
    Identity identity_{};
    wuwa_eye::Vec offset_{};
    bool ready_{};
public:
    void reset(){ready_=false;}
    bool calibrate(const Identity& id,const wuwa_eye::Transform& neck,const wuwa_eye::Transform& head) {
        reset();
        if(!valid(id) || !wuwa_eye::valid(neck) || !wuwa_eye::valid(head))return false;
        auto inverse=neck;
        inverse.rotation={-neck.rotation[0],-neck.rotation[1],-neck.rotation[2],neck.rotation[3]};
        inverse.scale={1,1,1};inverse.translation={0,0,0};
        wuwa_eye::Vec delta{};
        for(size_t i=0;i<3;++i)delta[i]=head.translation[i]-neck.translation[i];
        offset_=wuwa_eye::apply(inverse,delta);
        float distance2=0;
        for(size_t i=0;i<3;++i){offset_[i]/=neck.scale[i];distance2+=offset_[i]*offset_[i];}
        if(!wuwa_eye::finite(offset_) || distance2>10000)return false;
        identity_=id;ready_=true;return true;
    }
    std::optional<wuwa_eye::Vec> predict(const Identity& id,const wuwa_eye::Transform& neck) {
        if(!ready_ || !valid(id) || id.asset!=identity_.asset || id.head!=identity_.head ||
           id.neck!=identity_.neck || id.count!=identity_.count || !wuwa_eye::valid(neck)) {
            reset();return std::nullopt;
        }
        // Read the unhidden parent only; neither a hidden head pose nor its rotation drives the camera.
        const auto position=wuwa_eye::apply(neck,offset_);
        if(!wuwa_eye::finite(position)){reset();return std::nullopt;}
        return position;
    }
};
}
