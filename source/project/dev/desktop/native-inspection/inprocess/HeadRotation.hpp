#pragma once
#include "AnimatedEyeAnchor.hpp"
#include <algorithm>

namespace wuwa_head_rotation {
using Vec=wuwa_eye::Vec;
using Quat=std::array<float,4>;
inline Quat multiply(const Quat& a,const Quat& b){
    return {a[3]*b[0]+a[0]*b[3]+a[1]*b[2]-a[2]*b[1],
        a[3]*b[1]-a[0]*b[2]+a[1]*b[3]+a[2]*b[0],
        a[3]*b[2]+a[0]*b[1]-a[1]*b[0]+a[2]*b[3],
        a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2]};
}
inline Quat inverse(Quat q){for(size_t i=0;i<3;++i)q[i]=-q[i];return q;}
inline Quat quaternion(const Vec& rotation){
    constexpr float half=0.008726646259971648f;
    const float p=-rotation[0]*half,y=rotation[1]*half,r=-rotation[2]*half;
    return multiply(multiply({0,0,std::sin(y),std::cos(y)},{0,std::sin(p),0,std::cos(p)}),
        {std::sin(r),0,0,std::cos(r)});
}
inline Vec rotate(const Quat& q,const Vec& v){wuwa_eye::Transform t;t.rotation=q;return wuwa_eye::apply(t,v);}
inline Vec angles(const Vec& forward,const Vec& up,float fallback_yaw=0){
    constexpr float degrees=57.29577951308232f,radians=0.017453292519943295f;
    const float horizontal=std::hypot(forward[0],forward[1]);
    const float p=std::atan2(forward[2],horizontal),
        y=horizontal<0.00001f?fallback_yaw*radians:std::atan2(forward[1],forward[0]);
    const Vec right{-std::sin(y),std::cos(y),0},level_up{-std::sin(p)*std::cos(y),-std::sin(p)*std::sin(y),std::cos(p)};
    auto dot=[](const Vec& a,const Vec& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
    return {p*degrees,std::remainder(y*degrees,360.0f),std::atan2(dot(up,right),dot(up,level_up))*degrees};
}
inline Vec angles(const Quat& q,float fallback_yaw=0){return angles(rotate(q,{1,0,0}),rotate(q,{0,0,1}),fallback_yaw);}
inline Quat blend(Quat a,Quat b,float amount){
    float dot{};for(size_t i=0;i<4;++i)dot+=a[i]*b[i];
    if(dot<0){for(auto& x:b)x=-x;dot=-dot;}
    const float angle=std::acos(std::clamp(dot,0.0f,1.0f)),sine=std::sin(angle);
    const float left=sine>0.0001f?std::sin((1-amount)*angle)/sine:1-amount,
        right=sine>0.0001f?std::sin(amount*angle)/sine:amount;
    Quat result{};float length{};
    for(size_t i=0;i<4;++i){result[i]=a[i]*left+b[i]*right;length+=result[i]*result[i];}
    if(length<0.0001f)return {0,0,0,1};
    for(auto& x:result)x/=std::sqrt(length);return result;
}
class Follow {
    Quat offset_{0,0,0,1};
    Quat neutral_{0,0,0,1};
    uint64_t tick_{};
    bool ready_{};
    float last_yaw_{};
public:
    void reset(){offset_=neutral_={0,0,0,1};tick_=0;ready_=false;last_yaw_=0;}
    Quat face_frame(float control_yaw)const{
        const float safe_yaw=std::isfinite(control_yaw)?control_yaw:0.0f;
        const auto heading=quaternion({0,safe_yaw,0});
        return ready_?multiply(heading,offset_):heading;
    }
    Vec apply(const Vec& head,const Vec& body,const Vec& control,uint64_t now,bool valid,int stability,int motion,bool neutral=false,bool direct_head=false){
        if(!wuwa_eye::finite(control)){reset();return control;}
        Quat target{0,0,0,1};
        if(valid&&wuwa_eye::finite(head)&&wuwa_eye::finite(body)){
            // Remove the bind orientation on the right, then express world motion
            // in the actor's horizontal frame. A tilted bind frame is not a camera axis.
            const auto heading=quaternion({0,body[1],0});
            target=multiply(multiply(multiply(inverse(heading),quaternion(head)),inverse(quaternion(body))),heading);
            // Renew neutral as a quiet standing pose settles after an entry blend.
            if(neutral)neutral_=target;
            target=multiply(target,inverse(neutral_));
            const auto forward=rotate(target,{1,0,0});
            if(forward[0]>.8f){
                auto relative=angles(target);
                const float roll=std::abs(relative[2]);
                if(roll<16.0f){
                    relative[2]*=std::clamp((roll-4.0f)/12.0f,0.0f,1.0f);
                    target=quaternion(relative);
                }
            }
            float amount=static_cast<float>(std::clamp(motion,0,100))/100;
            if(direct_head&&amount>0&&amount<1){
                // Dampen small movements, but reach the actual pose before the identity
                // interpolation changes its shortest arc at a half-turn.
                constexpr float radians_to_degrees=57.29577951308232f;
                const float excursion=2*std::acos(std::clamp(std::abs(target[3]),0.0f,1.0f))*radians_to_degrees;
                const float t=std::clamp((excursion-25.0f)/95.0f,0.0f,1.0f);
                amount=std::lerp(amount,1.0f,t*t*(3.0f-2.0f*t));
            }
            target=blend({0,0,0,1},target,amount);
        }
        if(!ready_||now<tick_||now-tick_>250){
            offset_=direct_head?target:Quat{0,0,0,1};tick_=now;ready_=true;last_yaw_=control[1];
            const auto heading=quaternion({0,control[1],0});
            const auto look=quaternion({control[0],0,control[2]});
            const auto result=angles(multiply(multiply(heading,offset_),look),last_yaw_);
            last_yaw_=result[1];return result;
        }
        const float level=static_cast<float>(std::clamp(stability,0,100))/100;
        const float dt=static_cast<float>(now-tick_);
        const float tau=valid?(direct_head?12.0f:(5+level*60)):150.0f;
        const float alpha=-std::expm1(-dt/tau);
        float dot{};for(size_t i=0;i<4;++i)dot+=offset_[i]*target[i];
        const float angle=2*std::acos(std::clamp(std::abs(dot),0.0f,1.0f));
        // Bound the animation delta; direct full-head mode tracks rapid swings closely while filtering single-frame noise.
        const float rate=direct_head?0.0314159f:0.01256637f;
        const float amount=angle>0?std::min(alpha,dt*rate/angle):alpha;
        offset_=blend(offset_,target,amount);tick_=now;
        // Animation turns in the body's frame; player pitch follows that turn.
        // Applying animation yaw after player pitch manufactures a camera bank.
        const auto heading=quaternion({0,control[1],0});
        const auto look=quaternion({control[0],0,control[2]});
        const auto result=angles(multiply(multiply(heading,offset_),look),last_yaw_);
        last_yaw_=result[1];return result;
    }
};
class Position {
    Vec delta_{};
    uint64_t tick_{};
    bool ready_{};
public:
    void reset(){delta_={};tick_=0;ready_=false;}
    Vec apply(const Vec& reference,const Vec& animated,uint64_t now,const Quat& frame=Quat{0,0,0,1}){
        if(!wuwa_eye::finite(reference)||!wuwa_eye::finite(animated)){reset();return reference;}
        Vec target{};float length{};
        for(size_t i=0;i<3;++i){target[i]=animated[i]-reference[i];length+=target[i]*target[i];}
        target=rotate(inverse(frame),target);
        if(length>64){const float scale=8/std::sqrt(length);for(auto& v:target)v*=scale;}
        if(!ready_||now<tick_||now-tick_>250){reset();ready_=true;tick_=now;return reference;}
        const float dt=static_cast<float>(now-tick_),alpha=-std::expm1(-dt/65.0f);tick_=now;
        Vec change{};float step{};
        for(size_t i=0;i<3;++i){change[i]=(target[i]-delta_[i])*alpha;step+=change[i]*change[i];}
        const float budget=dt*0.12f,scale=step>budget*budget&&step>0?budget/std::sqrt(step):1;
        for(size_t i=0;i<3;++i)delta_[i]+=change[i]*scale;
        const auto world_delta=rotate(frame,delta_);Vec result=reference;
        for(size_t i=0;i<3;++i)result[i]+=world_delta[i];
        return result;
    }
};
}
