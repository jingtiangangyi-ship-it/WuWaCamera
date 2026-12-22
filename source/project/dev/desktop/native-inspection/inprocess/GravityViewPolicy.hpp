#pragma once
#include "ActorHeading.hpp"
#include "SelfClearance.hpp"
namespace wuwa_gravity_view {
using namespace wuwa_self;
struct Frame { Vec up{0,0,1},forward{1,0,0};bool active{};wuwa_head_rotation::Quat rotation{0,0,0,1}; };
inline Frame read(const wuwa_anchor::Snapshot& anchor,wuwa_anchor::Reader reader){
    Frame out;const auto actor=wuwa_actor_heading::read(anchor,reader);
    if(actor.valid){out.up=wuwa_head_rotation::rotate(actor.world.rotation,{0,0,1});
        out.forward=wuwa_head_rotation::rotate(actor.world.rotation,{1,0,0});out.active=out.up[2]<0.999f;
        // Animation filters need gravity axes without inheriting the body's instantaneous heading reset.
        out.rotation={-out.up[1],out.up[0],0,1+out.up[2]};
        float norm{};for(float value:out.rotation)norm+=value*value;
        if(norm<1e-8f)out.rotation={1,0,0,0};
        else for(auto& value:out.rotation)value/=std::sqrt(norm);
    }
    return out;
}
inline Basis axes(const wuwa_native::Pose& pose){View view;view.pitch=pose.rotation[0];view.yaw=pose.rotation[1];view.roll=pose.rotation[2];view.full_rotation=true;return basis(view);}
inline Vec local(const Vec& point,const Vec& root,const Frame& frame){return wuwa_head_rotation::rotate(wuwa_head_rotation::inverse(frame.rotation),sub(point,root));}
inline Vec world(const Vec& point,const Vec& root,const Frame& frame){return add(root,wuwa_head_rotation::rotate(frame.rotation,point));}
inline Vec local_angles(const Vec& rotation,const Frame& frame){
    if(!frame.active)return rotation;
    return wuwa_head_rotation::angles(wuwa_head_rotation::multiply(
        wuwa_head_rotation::inverse(frame.rotation),wuwa_head_rotation::quaternion(rotation)));
}
inline Vec local_angles(const wuwa_native::Pose& pose,const Frame& frame){
    return local_angles(Vec{pose.rotation[0],pose.rotation[1],pose.rotation[2]},frame);
}
inline Vec world_angles(const Vec& rotation,const Frame& frame){
    if(!frame.active)return rotation;
    return wuwa_head_rotation::angles(wuwa_head_rotation::multiply(frame.rotation,wuwa_head_rotation::quaternion(rotation)));
}
inline wuwa_head_rotation::Quat world_frame(const wuwa_head_rotation::Quat& rotation,const Frame& frame){
    return frame.active?wuwa_head_rotation::multiply(frame.rotation,rotation):rotation;
}
inline Geometry local_geometry(Geometry geometry,const Vec& root,const Frame& frame){
    for(size_t i=0;i<geometry.count;++i){geometry.parts[i].a=local(geometry.parts[i].a,root,frame);geometry.parts[i].b=local(geometry.parts[i].b,root,frame);}
    geometry.chest_rotation=wuwa_head_rotation::multiply(wuwa_head_rotation::inverse(frame.rotation),geometry.chest_rotation);return geometry;
}
inline Vec flat_forward(const Frame& frame,const wuwa_native::Pose& pose){
    const auto forward=axes(pose).forward;const auto flat=sub(forward,mul(frame.up,dot(forward,frame.up)));
    const float size=length(flat);return size>0.001f?mul(flat,1/size):frame.forward;
}
inline void first_person(wuwa_native::Pose& solved,const wuwa_native::Pose& stock,const Vec& eye,const Frame& frame,float forward){
    const auto position=add(eye,mul(flat_forward(frame,stock),forward));
    std::copy(position.begin(),position.end(),solved.location);std::copy_n(stock.rotation,3,solved.rotation);
}
inline float pivot_height(const wuwa_native::Pose& stock,const Vec& root,const Frame& frame){
    const auto delta=sub({stock.location[0],stock.location[1],stock.location[2]},root),forward=axes(stock).forward;
    const auto flat=flat_forward(frame,stock);const float horizontal=dot(forward,flat);
    const float height=dot(delta,frame.up),back=horizontal>0.001f?-dot(delta,flat)/horizontal:0;
    const float neutral=height+back*dot(forward,frame.up);
    return std::isfinite(neutral)&&std::abs(neutral)<=1000?neutral:height;
}
inline void shoulder(wuwa_native::Pose& solved,const wuwa_native::Pose& stock,const Vec& root,const Frame& frame,float height,float distance,float lateral){
    const auto camera=axes(stock);
    const auto position=add(add(root,mul(frame.up,height)),add(mul(camera.forward,-distance),mul(camera.right,lateral)));
    std::copy(position.begin(),position.end(),solved.location);std::copy_n(stock.rotation,3,solved.rotation);
}
inline void takeoff(wuwa_native::Pose& pose,const Vec& head,const Frame& frame,float distance,float lateral,float weight){
    auto angles=local_angles(pose,frame);
    const float yaw=angles[1]*0.01745329252f;
    const Vec offset{-distance*std::cos(yaw)-lateral*std::sin(yaw),
                     -distance*std::sin(yaw)+lateral*std::cos(yaw),-36.0f};
    const auto target=world(offset,head,frame);
    for(size_t i=0;i<3;++i)pose.location[i]=std::lerp(pose.location[i],target[i],weight);
    // Aim 26 cm below the head, 10 cm above the shot's local horizontal plane.
    const float pitch=std::atan2(10.0f,std::hypot(distance,lateral))*57.295779513f;
    angles[0]=std::clamp(std::lerp(angles[0],pitch,weight),-84.0f,84.0f);
    angles[1]=std::remainder(angles[1]-std::atan2(lateral,distance)*57.295779513f*weight,360.0f);
    const auto output=world_angles(angles,frame);
    std::copy(output.begin(),output.end(),pose.rotation);
}
}
