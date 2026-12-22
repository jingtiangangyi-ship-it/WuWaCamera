#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <mutex>
namespace wuwa_interaction_view {
struct Director {
    std::mutex mutex;
    uint64_t session{},pawn{},tick{},last{},applied{};
    int side{},options{};
    float target[5]{},pose[5]{},originPitch{},originYaw{};
    int submit(uint64_t generation,uint64_t owner,int choice,int flags,const float* data,uint64_t now){
        std::lock_guard lock(mutex);
        if(!generation||!owner||choice<1||choice>2||!data||
           !std::all_of(data,data+5,[](float v){return std::isfinite(v);})){
            side=0;last=applied=0;return 0;
        }
        if(session!=generation||pawn!=owner||side!=choice||now-tick>120)last=applied=0;
        session=generation;pawn=owner;tick=now;side=choice;options=flags;
        std::copy_n(data,5,target);
        return applied&&now-applied<90?side:0;
    }
    template<class Pose,class Root>
    int compose(Pose& out,const Pose& stock,const Root& root,uint64_t owner,uint64_t now){
        std::lock_guard lock(mutex);
        if(!side||pawn!=owner||now<tick||now-tick>120)return 0;
        float distance=0;
        for(int i=0;i<3;++i){
            const float d=target[i]-root[i];distance+=d*d;
        }
        if(!(distance<750.f*750.f))return 0;
        const bool cut=!last||now-last>120;
        if(cut){
            originPitch=stock.rotation[0];originYaw=stock.rotation[1];
            std::copy_n(target,5,pose);
        }
        const bool comfort=(options&2)!=0;
        const float blend=cut?1.f:1.f-std::exp(-float(now-last)/(comfort?34.f:10.f));
        for(int i=0;i<3;++i){
            pose[i]+=(target[i]-pose[i])*blend;
            out.location[i]=pose[i]+std::clamp(target[i]-pose[i],-2.f,2.f);
        }
        pose[3]+=(target[3]-pose[3])*blend;
        pose[4]+=std::remainder(target[4]-pose[4],360.f)*blend;
        const float turn=(options&1)?std::clamp(std::remainder(stock.rotation[1]-originYaw,360.f),-80.f,80.f):0.f;
        const float tilt=(options&1)?std::clamp(stock.rotation[0]-originPitch,-60.f,60.f):0.f;
        out.rotation[0]=std::clamp((comfort?.55f:1.f)*pose[3]+tilt,-82.f,82.f);
        out.rotation[1]=std::remainder(pose[4]+turn,360.f);
        out.rotation[2]=0;
        last=now;
        return (options&4)?2:1;
    }
    void confirm(uint64_t now){
        std::lock_guard lock(mutex);
        if(last==now)applied=now;
    }
};
inline Director director;
}
