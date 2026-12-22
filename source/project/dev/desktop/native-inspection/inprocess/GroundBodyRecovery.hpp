#pragma once
#include "GroundBodyFraming.hpp"

namespace wuwa_ground_recovery {
using Vec=wuwa_eye::Vec;
using Identity=wuwa_ground_framing::Identity;
class Policy {
    Identity owner_{};Vec root_{},output_{},offset_{};
    float mesh_yaw_{},pitch_{},yaw_{};uint64_t tick_{};bool ready_{};
    uint64_t triggers_{},frames_{},limited_{};float maximum_{};
public:
    void reset(){ready_=false;offset_={};}
    Vec apply(const Identity& owner,const wuwa_self::View& view,const wuwa_self::Geometry& geometry,
              const Vec& root,const std::array<float,4>& rotation,uint64_t now,bool scope,double delta_ms=-1.0){
        const auto eye=view.position;
        float norm{};for(const auto value:rotation)norm+=value*value;
        if(!scope||!geometry.head_masked||!wuwa_self::valid(view,geometry)||!std::isfinite(norm)||std::abs(norm-1)>0.01f||
           !std::all_of(root.begin(),root.end(),[](float value){return std::isfinite(value);})||
           !std::all_of(owner.begin(),owner.end(),[](auto value){return value!=0;})||
           geometry.actor!=owner[0]||geometry.mesh!=owner[2]||geometry.asset!=owner[3]){reset();return eye;}
        const float mesh_yaw=std::atan2(2*(rotation[3]*rotation[2]+rotation[0]*rotation[1]),1-2*(rotation[1]*rotation[1]+rotation[2]*rotation[2]))*57.2957795f;
        const bool same=ready_&&owner_==owner&&now>=tick_;
        const double elapsed_ms=same?((delta_ms>=0.0&&std::isfinite(delta_ms))?delta_ms:static_cast<double>(now-tick_)):0.0;
        if(!same||wuwa_self::length(wuwa_self::sub(root,root_))>100)offset_={};
        else offset_=wuwa_self::mul(offset_,std::exp(-static_cast<float>((std::min)(elapsed_ms,50.0))/120.0f));
        // Only bridge an abrupt in-place body turn while the player's downward look stays fixed.
        if(same&&elapsed_ms>0.0&&elapsed_ms<=100.0&&view.pitch<-45&&std::abs(view.pitch-pitch_)<=0.1f&&
           std::abs(std::remainder(view.yaw-yaw_,360.0f))<=0.1f&&wuwa_self::length(wuwa_self::sub(root,root_))<=0.05f&&
           std::abs(std::remainder(mesh_yaw-mesh_yaw_,360.0f))>=15){
            auto bridge=wuwa_self::sub(wuwa_self::add(output_,wuwa_self::sub(root,root_)),eye);bridge[2]=0;
            const float size=wuwa_self::length(bridge);
            if(size>=0.25f){offset_=wuwa_self::mul(bridge,(std::min)(1.0f,6.0f/size));++triggers_;}
        }
        const auto point=[&](float fraction){return wuwa_self::add(eye,wuwa_self::mul(offset_,fraction));};
        const auto clear=[&](float fraction){const auto position=point(fraction);
            for(size_t i=0;i<geometry.count;++i){const auto& part=geometry.parts[i];
                if(std::strcmp(part.label,"HEAD")==0||std::strcmp(part.label,"HAIR")==0)continue;
                if(wuwa_self::length(wuwa_self::sub(position,wuwa_self::nearest(part,position)))<wuwa_eye_clearance::effective_radius(part,position,geometry.head_masked)+3.0f)return false;
            }return true;
        };
        if(wuwa_self::length(offset_)>0.001f&&!clear(1)){
            float low=0,high=1;
            if(clear(0))for(unsigned i=0;i<7;++i){const float middle=(low+high)*0.5f;if(clear(middle))low=middle;else high=middle;}
            offset_=wuwa_self::mul(offset_,low);++limited_;
        }
        maximum_=(std::max)(maximum_,wuwa_self::length(offset_));frames_+=wuwa_self::length(offset_)>0.01f;
        output_=wuwa_self::add(eye,offset_);owner_=owner;root_=root;mesh_yaw_=mesh_yaw;pitch_=view.pitch;yaw_=view.yaw;tick_=now;ready_=true;
        return output_;
    }
    void report(std::ostream& out)const{
        out<<"\"ground_body_recovery\":{\"version\":1,\"trigger\":\"STATIONARY_MESH_YAW_STEP_NOT_ANIMATION_ID\",\"triggers\":"<<triggers_
           <<",\"adjusted_frames\":"<<frames_<<",\"body_limited_frames\":"<<limited_<<",\"maximum_cm\":"<<maximum_
           <<",\"current_cm\":"<<wuwa_self::length(offset_)<<",\"max_allowed_cm\":6,\"release_tau_ms\":120"
           <<",\"actor_or_bones_written\":false,\"eye_height_changed\":false,\"fov_changed\":false},";
    }
};
}
