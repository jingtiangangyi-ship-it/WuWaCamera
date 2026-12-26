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
constexpr float bank_limit=18.5f;
struct Effect {
    float fov{},roll{},lift{},retreat{},pitch{},yaw{};
    Vec offset{};
};

class Director {
    uintptr_t pawn_{};
    uint64_t tick_{},generation_{};
    Vec root_{},velocity_{},baseline_{},spring_velocity_{};
    float phase_{},flight_{};
    Effect effect_{};

    static float dot(const Vec& a,const Vec& b){
        return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
    }
    static float length(const Vec& v){return std::sqrt(dot(v,v));}
public:
    Effect update(uintptr_t pawn,uint64_t generation,uint64_t now,const Vec& root,const Vec& up,
                  const Vec& view_right,Motion in,int strength){
        if(!pawn||!strength||in.guided){*this={};return {};}
        if(pawn!=pawn_||generation!=generation_||now<tick_||now-tick_>200){
            *this={};pawn_=pawn;generation_=generation;tick_=now;root_=root;return {};
        }
        if(now==tick_)return effect_;
        const float dt=static_cast<float>(now-tick_)*.001f;
        Vec sample{};
        for(size_t i=0;i<3;++i)sample[i]=(root[i]-root_[i])/dt;
        tick_=now;root_=root;
        const float speed=length(sample);
        if(!std::isfinite(speed)||speed>30000.f){*this={};return {};}
        const auto smooth=[dt](float& value,float goal,float rate){
            value+=(goal-value)*(1.f-std::exp(-dt*rate));
        };
        // Two velocity time scales reject frame jitter and retain the approach
        // direction during a hard stop. Looking around never steers the craft.
        Vec delta{};
        for(size_t i=0;i<3;++i){
            smooth(velocity_[i],sample[i],20.f);
            smooth(baseline_[i],sample[i],4.f);
            delta[i]=velocity_[i]-baseline_[i];
        }
        const float airspeed=length(velocity_);
        const float approach=length(baseline_);
        const Vec right{up[1]*baseline_[2]-up[2]*baseline_[1],
                        up[2]*baseline_[0]-up[0]*baseline_[2],
                        up[0]*baseline_[1]-up[1]*baseline_[0]};
        const auto unit=[](float value){return std::clamp(value,-1.f,1.f);};
        const float turn=unit(dot(delta,right)/(std::max(650.f,length(right))*620.f));
        const float surge=unit((airspeed-approach)/900.f);
        const float vertical=unit(dot(delta,up)/800.f);
        const bool jet=in.move==40;
        const bool trick=(in.flags&stunt)!=0;
        const bool precise=(in.flags&(focus|passage))!=0;
        const bool hovering=in.move==39||in.move==44||in.move==45;
        // Keep the braking impulse when jet flight switches directly to hover.
        smooth(flight_,jet||trick?1.f:0.f,jet||trick?30.f:5.f);
        const float k=strength*.01f*((in.flags&water)?.65f:1.f);
        const float damping=precise?.12f:in.attack?.22f:(in.flags&fight)?.6f:1.f;
        const float load=k*damping*flight_;
        const float cruise=std::clamp((airspeed-350.f)/1850.f,0.f,1.f);
        const float travel=cruise*(jet?1.f:hovering?.3f:.55f);
        const float dive=std::clamp(-dot(velocity_,up)/2200.f,0.f,1.f);
        phase_=std::fmod(phase_+dt*2.4f,6.2831853f);
        const float bob=hovering?.42f*std::sin(phase_):0.f;
        smooth(effect_.lift,k*damping*bob-6.f*load*vertical,12.f);
        smooth(effect_.roll,std::clamp(-25.f*load*turn,-bank_limit,bank_limit),9.f);
        smooth(effect_.fov,k*(precise?.25f:in.attack?.4f:1.f)*
            (8.f*travel+flight_*(6.f*cruise+6.f*surge+3.f*dive)+(trick?2.f:0.f)),10.f);
        smooth(effect_.retreat,k*(precise?0.f:trick?34.f:in.attack?9.f:24.f*travel+13.f*flight_*surge),10.f);

        // Critically damped world-space eye displacement, integrated analytically.
        const float longitudinal=unit(dot(delta,baseline_)/(std::max(approach,1.f)*900.f));
        const float decay=std::exp(-26.f*dt);
        const float delta_scale=5.f/std::max(800.f,length(delta));
        const float along_scale=3.f*longitudinal/std::max(1.f,approach);
        for(size_t i=0;i<3;++i){
            const float horizontal=delta_scale*(delta[i]-dot(delta,up)*up[i])+
                along_scale*(baseline_[i]-dot(baseline_,up)*up[i]);
            const float goal=-load*horizontal;
            const float error=effect_.offset[i]-goal;
            const float slope=spring_velocity_[i]+26.f*error;
            effect_.offset[i]=goal+(error+slope*dt)*decay;
            spring_velocity_[i]=(spring_velocity_[i]-26.f*slope*dt)*decay;
        }
        smooth(effect_.pitch,load*std::clamp(4.f*surge-6.f*vertical,-6.f,6.f),13.f);
        smooth(effect_.yaw,-4.f*load*unit(dot(delta,view_right)/800.f),13.f);
        return effect_;
    }
};
}
