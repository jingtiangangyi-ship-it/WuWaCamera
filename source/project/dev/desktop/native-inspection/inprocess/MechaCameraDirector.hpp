#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace wuwa_mecha {
using Vec=std::array<float,3>;
// Shared with TraversalCameraSignals. These are distinct from the low traversal bits.
enum Flag : int { water=512,focus=1024,passage=2048,stunt=4096,fight=8192 };
struct Motion { int move{},flags{};bool attack{},guided{}; };
struct Effect {float fov{},roll{},lift{},retreat{};};
class Director {
    uintptr_t pawn_{};
    uint64_t tick_{},generation_{};
    Vec root_{};
    float speed_{},yaw_{},phase_{};
    Effect effect_{};
public:
    Effect update(uintptr_t pawn,uint64_t generation,uint64_t now,const Vec& root,const Vec& up,
                  float yaw,Motion in,int strength){
        if(!pawn||!strength||in.guided){*this={};return {};}
        if(pawn!=pawn_||generation!=generation_||now<tick_||now-tick_>200){
            *this={};pawn_=pawn;generation_=generation;tick_=now;root_=root;yaw_=yaw;return {};
        }
        if(now==tick_)return effect_;
        const float dt=static_cast<float>(now-tick_)*.001f;
        float vertical=0,square=0;
        for(size_t i=0;i<3;++i){
            const float v=(root[i]-root_[i])/dt;
            vertical+=v*up[i];square+=v*v;
        }
        const float speed=std::sqrt(square);
        const float turn=std::remainder(yaw-yaw_,360.f)/dt;
        tick_=now;root_=root;yaw_=yaw;
        if(!std::isfinite(speed)||speed>30000.f){speed_=0;effect_={};return {};}
        const auto smooth=[dt](float& value,float goal,float rate){
            value+=(goal-value)*(1.f-std::exp(-dt*rate));
        };
        smooth(speed_,speed,6.f);
        const bool jet=in.move==40;
        const bool trick=(in.flags&stunt)!=0;
        const bool precise=(in.flags&(focus|passage))!=0;
        const bool hovering=in.move==39||in.move==44||in.move==45;
        const float k=strength*.01f*((in.flags&water)?.65f:1.f);
        const float cruise=std::clamp((speed_-350.f)/1850.f,0.f,1.f);
        const float thrust=std::clamp((speed-speed_)/1200.f,-1.f,1.f);
        const float travel=cruise*(jet?1.f:hovering?.3f:.55f);
        const float damping=precise?.12f:in.attack?.22f:(in.flags&fight)?.6f:1.f;
        phase_=std::fmod(phase_+dt*2.4f,6.2831853f);
        const float bob=hovering?.42f*std::sin(phase_):0.f;
        smooth(effect_.lift,k*damping*(bob-std::clamp(vertical*.0018f,-1.4f,1.4f)),9.f);
        smooth(effect_.roll,k*damping*std::clamp(-turn/110.f,-1.f,1.f)*(trick?10.f:8.f*travel),7.f);
        smooth(effect_.fov,k*(precise?.25f:in.attack?.4f:1.f)*(8.f*travel+1.6f*thrust+(trick?2.f:0.f)),6.f);
        smooth(effect_.retreat,k*(precise?0.f:trick?34.f:in.attack?9.f:24.f*travel+5.f*thrust),8.f);
        return effect_;
    }
};
}
