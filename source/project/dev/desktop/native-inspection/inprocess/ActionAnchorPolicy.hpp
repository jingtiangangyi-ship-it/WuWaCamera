#pragma once
#include "SelfClearance.hpp"
#include <cstring>

namespace wuwa_action_anchor {
using Vec=wuwa_self::Vec;
enum class Kind {unknown,ground,climb,swim,other,dive};
struct Identity {uintptr_t actor{},mesh{},asset{};uint64_t generation{};};
inline bool same(const Identity& a,const Identity& b){
    return a.actor==b.actor&&a.mesh==b.mesh&&a.asset==b.asset&&a.generation==b.generation;
}
struct Result {Vec reference{};bool used{},bounded{};const char* reason{"ACTION_ANCHOR_NOT_ACTIVE"};};
class Policy {
    Identity owner_{};
    uint64_t tick_{};
    float height_{};
    Vec bias_{};
    Vec filtered_chest_{};
    bool chest_filtered_{};
    bool calibrated_{},active_{},recovering_{};
public:
    uint64_t calibrations{},entry_calibrations{},climb_frames{},swim_frames{},recovery_frames{},bounded_frames{};
    float maximum_head_deviation{};
    uint64_t chest_filtered_frames{};
    const char* reason{"ACTION_ANCHOR_NOT_ACTIVE"};
    void reset(){owner_={};tick_=0;calibrated_=active_=recovering_=chest_filtered_=false;bias_={};}
    Result update(const Identity& id,Kind kind,const Vec& head,const wuwa_self::Geometry& g,uint64_t now,const Vec* root=nullptr,double delta_ms=-1.0){
        Result out{head};
        const bool action=kind==Kind::climb||kind==Kind::swim;
        Vec chest{};bool chest_found{};
        if(!id.actor||g.actor!=id.actor||g.mesh!=id.mesh||g.asset!=id.asset||!g.valid||
           !wuwa_collision::finite(head)||g.count>g.parts.size()){reset();reason="ACTION_GEOMETRY_UNAVAILABLE";return out;}
        for(size_t i=0;i<g.count;++i)if(std::strcmp(g.parts[i].label,"NECK_CHEST")==0){
            chest=g.parts[i].a;chest_found=wuwa_collision::finite(chest);break;
        }
        if(!chest_found){reset();reason="ACTION_CHEST_REFERENCE_UNAVAILABLE";return out;}
        if(!same(id,owner_)||now<tick_||(tick_&&now-tick_>250)){reset();owner_=id;}
        const float step_dt=tick_&&now>=tick_?static_cast<float>(std::min((delta_ms>=0.0&&std::isfinite(delta_ms))?delta_ms:static_cast<double>(now-tick_),100.0)):0.0f;
        const auto head_bias=wuwa_self::sub(head,chest);
        const float measured=head_bias[2];
        if(kind==Kind::ground&&!active_&&!recovering_&&measured>=8&&measured<=80){
            height_=calibrated_?height_+0.05f*(measured-height_):measured;
            if(!calibrated_)++calibrations;calibrated_=true;
        }
        const auto raw_chest=chest;
        if(root&&(action||active_||recovering_)&&wuwa_collision::finite(*root)&&wuwa_collision::distance(chest,*root)<=300){
            const auto offset=wuwa_self::sub(chest,*root);
            if(!chest_filtered_||wuwa_collision::distance(offset,filtered_chest_)>48){filtered_chest_=offset;chest_filtered_=true;}
            else{
                const float alpha=-std::expm1(-step_dt/(action?120.0f:80.0f));
                for(size_t i=0;i<3;++i)filtered_chest_[i]+=alpha*(offset[i]-filtered_chest_[i]);
            }
            chest=wuwa_self::add(*root,filtered_chest_);++chest_filtered_frames;
        }else chest_filtered_=false;
        if(action){
            if(!calibrated_){
                if(measured<8||measured>80){reason="ACTION_ENTRY_HEIGHT_UNVERIFIED";return out;}
                height_=measured;calibrated_=true;++entry_calibrations;
            }
            if(!active_){bias_=head_bias;active_=true;recovering_=false;}
            const float alpha=-std::expm1(-step_dt/100.0f);
            const Vec target{0,0,height_};
            for(size_t i=0;i<3;++i)bias_[i]+=alpha*(target[i]-bias_[i]);
            out.reference=wuwa_self::add(chest,bias_);out.used=true;
            reason=kind==Kind::climb?"CLIMB_CHEST_TRANSLATION_ANCHOR":"SWIM_CHEST_TRANSLATION_ANCHOR";
            if(kind==Kind::climb)++climb_frames;else ++swim_frames;
        }else if(active_||recovering_){
            active_=false;recovering_=true;
            const float alpha=-std::expm1(-step_dt/80.0f);
            for(size_t i=0;i<3;++i)bias_[i]+=alpha*(head_bias[i]-bias_[i]);
            out.reference=wuwa_self::add(chest,bias_);out.used=true;++recovery_frames;
            reason="ACTION_RETURN_TO_CURRENT_HEAD";
            if(wuwa_collision::distance(bias_,head_bias)<0.05f&&wuwa_collision::distance(chest,raw_chest)<0.05f){recovering_=false;out.reference=head;}
        }else reason="CURRENT_HEAD_UNCHANGED";
        // The chest is current-frame data. Limit disagreement with the current head
        // instead of carrying a calibrated eye height to a detached body or old actor.
        auto offset=wuwa_self::sub(out.reference,head);const float distance=wuwa_self::length(offset);
        if(distance>16){out.reference=wuwa_self::add(head,wuwa_self::mul(offset,16/distance));
            bias_=wuwa_self::sub(out.reference,chest);out.bounded=true;++bounded_frames;}
        maximum_head_deviation=std::max(maximum_head_deviation,wuwa_collision::distance(out.reference,head));
        tick_=now;out.reason=reason;return out;
    }
};
}
