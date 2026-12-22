#pragma once
#include "HeadRotation.hpp"
#include "SelfClearance.hpp"
#include <cstring>
#include <ostream>

namespace wuwa_torso_eye {
using Vec=wuwa_eye::Vec;
using Identity=std::array<uint64_t,5>;
struct Result {Vec position{};bool valid{},applied{};Vec chest{};float before{},shift{},weight{};};
class Policy {
    Identity owner_{};Vec local_{};uint64_t tick_{};bool valid_{};
    uint64_t samples_{},corrections_{},bounded_{},rejected_{};
    float before_{},after_{},shift_{},weight_{};Vec chest_{},input_{},output_{};
    const char* reason_{"WAITING_FOR_STABLE_FIRST_PERSON"};
public:
    bool active()const{return valid_;}
    void reset(){valid_=false;owner_={};tick_=0;}
    Result apply(const Identity& owner,const Vec& root,const wuwa_head_rotation::Quat& frame,
                 const wuwa_self::Geometry& geometry,const Vec& eye,float pitch,float yaw,uint64_t now,double delta_ms){
        const auto reject=[&](const char* reason){reset();++rejected_;reason_=reason;return Result{eye,false};};
        if(!std::all_of(owner.begin(),owner.end(),[](auto n){return n!=0;})||!geometry.valid||
           geometry.actor!=owner[0]||geometry.mesh!=owner[2]||geometry.asset!=owner[3]||geometry.count>geometry.parts.size()||
           !wuwa_eye::finite(root)||!wuwa_eye::finite(eye)||!std::isfinite(pitch)||!std::isfinite(yaw)||
           std::abs(pitch)>90||std::abs(yaw)>1e6f||!std::isfinite(delta_ms)||delta_ms<0)return reject("IDENTITY_OR_VIEW_INVALID");
        wuwa_eye::Transform orientation;orientation.rotation=frame;
        if(!wuwa_eye::valid(orientation))return reject("MESH_ORIENTATION_INVALID");
        const wuwa_self::Capsule* torso{};
        for(size_t i=0;i<geometry.count;++i)if(geometry.parts[i].label&&std::strcmp(geometry.parts[i].label,"NECK_CHEST")==0){
            if(torso)return reject("TORSO_REFERENCE_AMBIGUOUS");torso=&geometry.parts[i];
        }
        if(!torso||!wuwa_eye::finite(torso->a)||!wuwa_eye::finite(torso->b)||!std::isfinite(torso->radius)||torso->radius<=0)return reject("TORSO_REFERENCE_MISSING");
        const auto up=wuwa_self::sub(torso->b,torso->a);const float length=wuwa_self::length(up);
        if(length<1)return reject("TORSO_REFERENCE_DEGENERATE");
        const auto relative=wuwa_self::sub(torso->a,root);
        if(wuwa_self::length(relative)>600)return reject("TORSO_REFERENCE_OUT_OF_BOUNDS");
        const auto target=relative;
        if(!valid_||owner_!=owner||now<tick_||now-tick_>250||delta_ms>250){
            local_=target;valid_=true;
        }else{
            // Root-relative axes keep a mesh-buffer reset from rotating the filtered chest in one frame.
            const float alpha=-std::expm1(-static_cast<float>(delta_ms)/35.0f);
            for(size_t i=0;i<3;++i)local_[i]+=alpha*(target[i]-local_[i]);
        }
        owner_=owner;tick_=now;
        chest_=wuwa_self::add(root,local_);
        constexpr float radians=0.017453292519943295f;
        const float angle=std::remainder(yaw,360.0f)*radians;const Vec right{-std::sin(angle),std::cos(angle),0};
        before_=wuwa_self::dot(wuwa_self::sub(eye,chest_),right);
        const float t=std::clamp((-pitch-25.0f)/40.0f,0.0f,1.0f);weight_=t*t*(3-2*t);
        const float limit=std::min(8.0f,torso->radius);
        const float desired=-before_*weight_;shift_=std::clamp(desired,-limit,limit);
        auto result=eye;for(size_t i=0;i<2;++i)result[i]+=right[i]*shift_;
        after_=before_+shift_;input_=eye;output_=result;++samples_;
        if(std::abs(desired)>limit)++bounded_;
        const bool changed=std::abs(shift_)>0.001f;
        if(changed)++corrections_;
        reason_=weight_==0?"LEVEL_VIEW_UNCHANGED":std::abs(desired)>limit?"LATERAL_SHIFT_BOUNDED":"CHEST_CENTERED_BEFORE_BODY_AND_WORLD_SOLVE";
        return {result,true,changed,chest_,before_,shift_,weight_};
    }
    void report(std::ostream& out)const{
        const auto vector=[&](const Vec& v){out<<'['<<v[0]<<','<<v[1]<<','<<v[2]<<']';};
        out<<"{\"samples\":"<<samples_<<",\"corrections\":"<<corrections_<<",\"bounded\":"<<bounded_<<",\"rejected\":"<<rejected_
           <<",\"lateral_before_cm\":"<<before_<<",\"lateral_after_cm\":"<<after_<<",\"shift_cm\":"<<shift_<<",\"weight\":"<<weight_
           <<",\"chest\":";vector(chest_);out<<",\"input_eye\":";vector(input_);out<<",\"candidate_eye\":";vector(output_);
        out<<",\"reason\":\""<<reason_<<"\",\"yaw_or_roll_modified\":false,\"actor_or_bone_modified\":false,\"game_visual_verified\":false}";
    }
};
}
