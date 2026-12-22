#pragma once
#include "HeadRotation.hpp"
#include "NativeViewpoint.hpp"
#include <ostream>

namespace wuwa_full_camera {
using Identity=std::array<uint64_t,5>;
enum class Phase { off,tracking,fallback,recovering };
class Controller {
    Identity owner_{};
    uint64_t tick_{};
    Phase phase_{Phase::off};
    uint64_t targets_{},fallbacks_{},recoveries_{};
public:
    void reset(){owner_={};tick_=0;phase_=Phase::off;}
    Phase phase()const{return phase_;}
    void place(const Identity& owner,wuwa_native::Pose& target,const wuwa_eye::Vec& eye,float forward,uint64_t now,const wuwa_head_rotation::Quat* placement_frame=nullptr){
        if(owner!=owner_||now<tick_||now-tick_>250)reset();
        owner_=owner;tick_=now;++targets_;
        // Use the continuous 3D head face frame (excludes player look-down pitch so looking down stays horizontal,
        // while following 180-degree turns, rolls, and flips without any Euler singularity or pole flip).
        const auto frame=placement_frame?*placement_frame:wuwa_head_rotation::quaternion({target.rotation[0],target.rotation[1],target.rotation[2]});
        const auto direction=wuwa_head_rotation::rotate(frame,{1,0,0});
        for(size_t i=0;i<3;++i)target.location[i]=eye[i]+forward*direction[i];
    }
    bool resolved(bool valid){
        if(!valid){phase_=Phase::fallback;++fallbacks_;return false;}
        if(phase_==Phase::fallback){phase_=Phase::recovering;++recoveries_;return true;}
        if(phase_==Phase::off)phase_=Phase::tracking;
        return false;
    }
    void committed(bool blending){if(phase_==Phase::recovering&&!blending)phase_=Phase::tracking;}
    void report(std::ostream& out)const{
        constexpr const char* names[]{"OFF","TRACKING","FALLBACK","RECOVERING"};
        out<<"\"full_rotation_camera\":{\"version\":4,\"phase\":\""<<names[static_cast<size_t>(phase_)]
           <<"\",\"targets\":"<<targets_<<",\"fallbacks\":"<<fallbacks_<<",\"recoveries\":"<<recoveries_
           <<",\"model_eye_uses_player_placement\":true,\"generic_clearance_uses_final_orientation\":false,\"collision_mutates_animation\":false},";
    }
};
}
