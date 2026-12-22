#pragma once
#include "AnimatedEyeAnchor.hpp"
#include "HeadRotation.hpp"

namespace wuwa_character_view {
using wuwa_eye::Vec;
using wuwa_eye::Transform;
inline Vec difference(const Vec& a,const Vec& b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
inline float dot(const Vec& a,const Vec& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
inline Vec cross(const Vec& a,const Vec& b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
inline std::optional<Vec> unit(Vec v){
    const float length=std::sqrt(dot(v,v));
    if(!wuwa_eye::finite(v)||!std::isfinite(length)||length<0.001f)return {};
    for(auto& n:v)n/=length;return v;
}
inline Vec rotate(const Transform& pose,const Vec& v){
    Transform rotation;rotation.rotation=pose.rotation;return wuwa_eye::apply(rotation,v);
}
inline std::optional<Vec> angles(const Vec& forward,float vertical_yaw=0){
    const auto direction=unit(forward);if(!direction)return {};
    const float horizontal=std::hypot((*direction)[0],(*direction)[1]);
    constexpr float degrees=57.29577951308232f;
    return Vec{std::clamp(std::atan2((*direction)[2],horizontal)*degrees,-85.0f,85.0f),
        horizontal<0.001f?std::remainder(vertical_yaw,360.0f):std::atan2((*direction)[1],(*direction)[0])*degrees,0};
}
struct View {Vec position{},rotation{},body_rotation{};bool valid{};Vec full_rotation{},body_full_rotation{};bool upright_reference{};};
class Axis {
    Vec local_forward_{},component_forward_{};
    Vec local_up_{},component_up_{};
    mutable float last_yaw_{},last_body_yaw_{};
    mutable bool yaw_ready_{};
    bool ready_{};
    bool calibrate_up(const Transform& head,const Vec& up){
        auto projected=up;const auto amount=dot(up,component_forward_);
        for(size_t i=0;i<3;++i)projected[i]-=amount*component_forward_[i];
        const auto normalized=unit(projected);if(!normalized)return false;
        component_up_=*normalized;Transform inverse=head;
        for(size_t i=0;i<3;++i)inverse.rotation[i]=-inverse.rotation[i];
        local_up_=rotate(inverse,component_up_);return true;
    }
public:
    void reset(){ready_=yaw_ready_=false;}
    bool ready()const{return ready_;}
    bool calibrate_torso(const Transform& head,const Vec& chest,const Vec& neck,const Vec& left,const Vec& right){
        reset();if(!wuwa_eye::valid(head)||!wuwa_eye::finite(chest)||!wuwa_eye::finite(neck)||!wuwa_eye::finite(left)||!wuwa_eye::finite(right))return false;
        const auto across=difference(right,left),up=difference(neck,chest);
        const float width=std::sqrt(dot(across,across)),height=std::sqrt(dot(up,up));
        const auto normal=cross(across,up);
        if(width<4||width>120||height<1||height>80||std::sqrt(dot(normal,normal))<width*height*0.25f)return false;
        const auto forward=unit(normal);if(!forward)return false;
        Transform inverse=head;for(size_t i=0;i<3;++i)inverse.rotation[i]=-inverse.rotation[i];
        local_forward_=rotate(inverse,*forward);component_forward_=*forward;ready_=calibrate_up(head,up);return ready_;
    }
    bool calibrate_body(const Transform& head,const Vec& neck,const Vec& left,const Vec& right){
        reset();if(!wuwa_eye::valid(head)||!wuwa_eye::finite(neck)||!wuwa_eye::finite(left)||!wuwa_eye::finite(right))return false;
        const auto across=difference(right,left),up=difference(head.translation,neck);
        const float width=std::sqrt(dot(across,across)),height=std::sqrt(dot(up,up));
        const auto normal=cross(across,up);
        if(width<4||width>80||height<1||height>40||std::sqrt(dot(normal,normal))<width*height*0.25f)return false;
        const auto forward=unit(normal);if(!forward)return false;
        Transform inverse=head;for(size_t i=0;i<3;++i)inverse.rotation[i]=-inverse.rotation[i];
        local_forward_=rotate(inverse,*forward);component_forward_=*forward;ready_=calibrate_up(head,up);return ready_;
    }
    bool calibrate(const Transform& head,const Vec& left,const Vec& right,const Vec& mouth){
        reset();if(!wuwa_eye::valid(head)||!wuwa_eye::finite(left)||!wuwa_eye::finite(right)||!wuwa_eye::finite(mouth))return false;
        const Vec middle{(left[0]+right[0])*0.5f,(left[1]+right[1])*0.5f,(left[2]+right[2])*0.5f};
        const auto across=difference(right,left),up=difference(middle,mouth),out=difference(middle,head.translation);
        const float width=std::sqrt(dot(across,across)),height=std::sqrt(dot(up,up)),depth=std::sqrt(dot(out,out));
        if(width<2||width>30||height<0.5f||height>20||depth<1||depth>30)return false;
        const Vec cross{across[1]*up[2]-across[2]*up[1],across[2]*up[0]-across[0]*up[2],across[0]*up[1]-across[1]*up[0]};
        auto normal=unit(cross);
        if(!normal||std::sqrt(dot(cross,cross))<width*height*0.25f||std::abs(dot(*normal,out))<1)return false;
        if(dot(*normal,out)<0)for(auto& n:*normal)n=-n;
        // Face landmarks establish the axis once; expression animation never steers later frames.
        Transform inverse=head;for(size_t i=0;i<3;++i)inverse.rotation[i]=-inverse.rotation[i];
        const auto local=unit(rotate(inverse,*normal));if(!local)return false;
        local_forward_=*local;component_forward_=*normal;ready_=calibrate_up(head,up);return ready_;
    }
    View sample(const Transform& mesh,const Transform& head,float fallback_yaw=0)const{
        View out;if(!ready_||!wuwa_eye::valid(mesh)||!wuwa_eye::valid(head))return out;
        auto forward=rotate(head,local_forward_);
        for(size_t i=0;i<3;++i)forward[i]*=mesh.scale[i];
        auto body=component_forward_;for(size_t i=0;i<3;++i)body[i]*=mesh.scale[i];
        const auto direction=angles(rotate(mesh,forward),yaw_ready_?last_yaw_:fallback_yaw);
        const auto body_direction=angles(rotate(mesh,body),yaw_ready_?last_body_yaw_:fallback_yaw);
        if(!direction||!body_direction)return out;
        out.rotation=*direction;out.body_rotation=*body_direction;
        auto up=rotate(head,local_up_),body_up=component_up_;
        for(size_t i=0;i<3;++i){up[i]*=mesh.scale[i];body_up[i]*=mesh.scale[i];}
        out.full_rotation=wuwa_head_rotation::angles(rotate(mesh,forward),rotate(mesh,up),last_yaw_);
        out.body_full_rotation=wuwa_head_rotation::angles(rotate(mesh,body),rotate(mesh,body_up),last_body_yaw_);
        const auto world_body_up=unit(rotate(mesh,body_up));
        out.upright_reference=world_body_up&&(*world_body_up)[2]>0.7f;
        last_yaw_=out.rotation[1];last_body_yaw_=out.body_rotation[1];yaw_ready_=true;
        out.position=wuwa_eye::apply(mesh,head.translation);out.valid=wuwa_eye::finite(out.position)&&wuwa_eye::finite(out.rotation);
        return out;
    }
};

// The game's view remains the movement reference. Head animation adds bounded pitch only;
// yaw must never drift away from the direction used by the game's movement controls.
class Look {
    Vec offset_{};
    uint64_t tick_{};
    bool ready_{};
public:
    void reset(){ready_=false;offset_={};}
    void recenter(){reset();}
    Vec offset()const{return offset_;}
    Vec apply(const Vec& head,const Vec& input,const Vec& mesh,uint64_t now,bool,int stability=60,double delta_ms=-1.0){
        if(!wuwa_eye::finite(head)||!wuwa_eye::finite(input)||!wuwa_eye::finite(mesh)){reset();return input;}
        const float level=static_cast<float>(std::clamp(stability,0,100))/100.0f;
        const float target=std::clamp(std::remainder(head[0]-mesh[0],360.0f),-12.0f,12.0f)*(1-level);
        if(!ready_||now<tick_||now-tick_>250){offset_={};ready_=true;}
        else {
            const float dt=static_cast<float>((delta_ms>=0.0&&std::isfinite(delta_ms))?std::min(delta_ms,250.0):static_cast<double>(now-tick_));
            const float alpha=-std::expm1(-dt/(20+level*200));
            offset_[0]+=(target-offset_[0])*alpha;
        }
        if(stability>=100)offset_={};
        tick_=now;
        return {std::clamp(input[0]+offset_[0],-85.0f,85.0f),std::remainder(input[1],360.0f),0};
    }
};

// Ordinary follow adds pitch only; gameplay and rendered yaw share the mouse direction.
class FaceLook {
    Vec offset_{};
    uint64_t tick_{},invalid_since_{};
    bool ready_{};
public:
    void reset(){offset_={};tick_=invalid_since_=0;ready_=false;}
    Vec offset()const{return offset_;}
    Vec apply(const Vec& head,const Vec& input,const Vec& body,uint64_t now,bool valid,int stability=60,int motion=-1,double delta_ms=-1.0){
        if(!wuwa_eye::finite(input)){reset();return input;}
        const bool usable=valid&&wuwa_eye::finite(head)&&wuwa_eye::finite(body);
        const float level=static_cast<float>(std::clamp(stability,0,100))/100.0f;
        const float amount=motion<0?1-level:static_cast<float>(std::clamp(motion,0,100))/100.0f;
        if(!ready_){offset_={};ready_=true;tick_=now;invalid_since_=0;return input;}
        const bool gap=now<tick_||now-tick_>600;
        const float dt=gap?16.0f:static_cast<float>((delta_ms>=0.0&&std::isfinite(delta_ms))?std::min(delta_ms,250.0):static_cast<double>(now-tick_));
        tick_=now;
        if(!usable){
            if(!invalid_since_)invalid_since_=now;
            if(now>=invalid_since_&&now-invalid_since_<250){
                return {std::clamp(input[0]+offset_[0],-85.0f,85.0f),std::remainder(input[1],360.0f),0};
            }
        }else invalid_since_=0;
        const float target=usable?std::clamp(std::remainder(head[0]-body[0],360.0f),-85.0f,85.0f)*amount:0;
        const float alpha=-std::expm1(-dt/(usable?60.0f+level*180.0f:220.0f));
        const float limit=dt*(240.0f-level*160.0f)/1000.0f;
        offset_[0]+=std::clamp((target-offset_[0])*alpha,-limit,limit);
        return {std::clamp(input[0]+offset_[0],-85.0f,85.0f),std::remainder(input[1],360.0f),0};
    }
};
}
