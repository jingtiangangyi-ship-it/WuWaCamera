#pragma once
#include "ViewAnglePolicy.hpp"
#include <array>

namespace wuwa_water_view {
using Vec=std::array<float,3>;
struct Pose {
    float pitch{},retreat{},drop{},extended{};
    // The upright neck estimate assumes the chest is directly below the head.
    // Keep actual joint, hair and scene clearance downstream for every pose.
    float forward(float upright,bool custom,float offset)const{
        return std::lerp(upright,custom?std::clamp(offset,-2.5f,10.f):0.f,extended);
    }
    // Shift along the swimming axis before self/world clearance.
    void place(Vec& eye,float yaw)const{
        const float heading=yaw*.01745329252f,tilt=pitch*.01745329252f;
        const float back=retreat*std::cos(tilt)-drop*std::sin(tilt);
        eye[0]-=back*std::cos(heading);
        eye[1]-=back*std::sin(heading);
        eye[2]-=drop*std::cos(tilt)+retreat*std::sin(tilt);
    }
};
inline wuwa_view_angle::Limits limits(float tilt){
    return {75.f,std::max(-75.f,tilt-55.f),std::min(80.f,tilt+65.f),true};
}
// Use the chest-to-neck axis only while extended. A vertical idle pose is
// not an upward dive. Hands never drive the lens during alternating strokes.
class Framing {
    uintptr_t mesh_{};
    uint64_t generation_{},tick_{};
    Pose pose_{};
public:
    void reset(){*this={};}
    Pose sample(uintptr_t mesh,uint64_t generation,uint64_t now,bool dive,
                const Vec& chest,const Vec& neck,const Vec& left,const Vec& right){
        const float width=std::hypot(left[0]-right[0],left[1]-right[1],left[2]-right[2]);
        const float run=std::hypot(neck[0]-chest[0],neck[1]-chest[1]),z=neck[2]-chest[2];
        if(!(width>=10&&width<=75&&run<=65&&std::abs(z)<=65)){reset();return {};}
        const float prone=std::clamp((run/width-.12f)*4.f,0.f,1.f);
        const float tilt=dive?prone*std::clamp(std::atan2(z,run)*57.29578f,-38.f,38.f):0.f;
        const float scale=std::clamp(width/36.f,.7f,1.25f);
        const bool same=mesh==mesh_&&generation==generation_&&now>=tick_&&now-tick_<=250;
        if(!same)pose_={};
        const float gain=same?-std::expm1(-float(now-tick_)/135.f):0.f;
        pose_.pitch+=gain*(tilt-pose_.pitch);
        pose_.extended+=gain*((dive?prone:0.f)-pose_.extended);
        pose_.retreat+=gain*((7.f+(dive?2.f*prone:0.f))*scale-pose_.retreat);
        pose_.drop+=gain*((dive?4.f+2.f*prone:2.f)*scale-pose_.drop);
        mesh_=mesh;generation_=generation;tick_=now;
        return pose_;
    }
};
}
