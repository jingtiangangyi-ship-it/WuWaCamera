#pragma once
#include "ShoulderZoom.hpp"
#include <optional>
#include <limits>

namespace wuwa_swim_surface {
struct Scope : wuwa_shoulder_zoom::Scope { uintptr_t mesh{},asset{}; };
class State {
    std::mutex mutex_;Scope scope_{};DWORD thread_{};
    uint64_t tick_{},samples_{},used_{},rejected_{},cleared_{},missing_{},identity_rejected_{},time_rejected_{},scope_rejected_{};float height_{};bool valid_{};
    uintptr_t pending_water_{},water_{};uint64_t water_tick_{},water_samples_{};
    float pending_origin_{},origin_{};uint64_t origin_tick_{},origin_samples_{};bool pending_origin_valid_{},origin_valid_{};
public:
    void publish(const Scope& scope,bool swimming=true){
        std::scoped_lock lock(mutex_);
        // The game samples the surface before the render callback observes
        // swimming. Arm the next sample on land, never retain a past waterline.
        const bool changed=scope.pawn!=scope_.pawn||scope.controller!=scope_.controller||scope.generation!=scope_.generation||
            scope.owner!=scope_.owner||scope.mesh!=scope_.mesh||scope.asset!=scope_.asset;
        if(changed)thread_=0;
        if(!swimming||changed){
            valid_=false;pending_water_=water_=0;pending_origin_valid_=origin_valid_=false;
        }
        scope_=scope;
    }
    int water_actor(uintptr_t pawn,uintptr_t controller,uintptr_t actor,uint64_t now){
        std::scoped_lock lock(mutex_);const auto& s=scope_;
        if(!actor&&!pending_water_)return 0;
        if(!s.pawn||s.pawn!=pawn||s.controller!=controller||now<s.tick||now-s.tick>100||!s.permitted||
           !s.permitted(s.owner,now,s.generation)||(thread_&&thread_!=GetCurrentThreadId())||
           (actor&&(actor==pawn||actor<0x10000||actor>0x00007fffffff0000ULL||actor%8)))return 0;
        thread_=GetCurrentThreadId();pending_water_=actor;water_tick_=now;return 1;
    }
    int origin(uintptr_t pawn,uintptr_t controller,float above_root,float dt,uint64_t now){
        std::scoped_lock lock(mutex_);const auto& s=scope_;
        if(!s.pawn||s.pawn!=pawn||s.controller!=controller||now<s.tick||now-s.tick>100||!s.permitted||
           !s.permitted(s.owner,now,s.generation)||(thread_&&thread_!=GetCurrentThreadId())||
           !std::isfinite(above_root)||above_root<0||above_root>200||!std::isfinite(dt)||dt<=0||dt>0.25f)return 0;
        thread_=GetCurrentThreadId();pending_origin_=above_root;origin_tick_=now;pending_origin_valid_=true;return 1;
    }
    int sample(uintptr_t pawn,uintptr_t controller,float height,float dt,bool valid,uint64_t now){
        std::scoped_lock lock(mutex_);const auto& s=scope_;
        if(!valid&&!valid_&&!pending_origin_valid_&&!pending_water_)return 0;
        if(!s.pawn||s.pawn!=pawn||s.controller!=controller||now<s.tick||now-s.tick>100||!s.permitted||
           !s.permitted(s.owner,now,s.generation)||(thread_&&thread_!=GetCurrentThreadId())){++rejected_;return 0;}
        thread_=GetCurrentThreadId();valid_=false;water_=0;origin_valid_=false;
        if(!valid||!std::isfinite(height)||std::abs(height)>160||!std::isfinite(dt)||dt<=0||dt>0.25f){pending_water_=0;pending_origin_valid_=false;++cleared_;return 0;}
        if(now>=water_tick_&&now-water_tick_<=16)water_=pending_water_;
        pending_water_=0;water_samples_+=water_!=0;
        origin_valid_=pending_origin_valid_&&now>=origin_tick_&&now-origin_tick_<=16;
        if(origin_valid_){origin_=pending_origin_;++origin_samples_;}pending_origin_valid_=false;
        height_=height;tick_=now;valid_=true;++samples_;return 1;
    }
    std::optional<float> floor(uintptr_t pawn,uintptr_t controller,uintptr_t mesh,uintptr_t asset,uint64_t generation,uint64_t now,float root_z,uintptr_t* water_actor=nullptr,float* origin_z=nullptr){
        std::scoped_lock lock(mutex_);const auto& s=scope_;
        if(water_actor)*water_actor=0;
        if(origin_z)*origin_z=std::numeric_limits<float>::quiet_NaN();
        if(!valid_){++missing_;return std::nullopt;}
        if(s.pawn!=pawn||s.controller!=controller||s.mesh!=mesh||s.asset!=asset||s.generation!=generation){++identity_rejected_;return std::nullopt;}
        if(now<tick_||now-tick_>100){++time_rejected_;return std::nullopt;}
        if(!s.permitted||!s.permitted(s.owner,now,generation)||!std::isfinite(root_z)){++scope_rejected_;return std::nullopt;}
        // Managed double-world coordinates and render coordinates need not share an origin.
        if(water_actor)*water_actor=water_;
        if(origin_z&&origin_valid_)*origin_z=root_z+std::max(origin_,height_+8.0f);
        ++used_;return root_z+height_+8.0f;
    }
    void report(std::ostream& out){std::scoped_lock lock(mutex_);out<<"{\"samples\":"<<samples_<<",\"used\":"<<used_
        <<",\"rejected\":"<<rejected_<<",\"cleared\":"<<cleared_<<",\"valid\":"<<(valid_?"true":"false")
        <<",\"water_actor\":"<<water_<<",\"water_actor_samples\":"<<water_samples_<<",\"water_above_actor_cm\":"<<height_<<",\"sample_tick\":"<<tick_<<",\"eye_above_surface_cm\":8"
        <<",\"water_origin_samples\":"<<origin_samples_<<",\"water_start_above_root_cm\":"<<origin_
        <<",\"missing\":"<<missing_<<",\"identity_rejected\":"<<identity_rejected_<<",\"time_rejected\":"<<time_rejected_<<",\"scope_rejected\":"<<scope_rejected_<<"}";}
};
inline State state;
}
