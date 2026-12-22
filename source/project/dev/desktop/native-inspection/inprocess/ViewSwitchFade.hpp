#pragma once
#include <mutex>
#include <algorithm>
#include <cstdint>
#include <ostream>
#include <array>
#include <string>

namespace wuwa_switch_fade {
class State {
    std::mutex mutex_;
    bool available_{},pending_{},black_{},committed_{},rendered_{};
    int mode_{};uint64_t started_{},revealed_{},opaque_tick_{};
    uint64_t requests_{},cuts_{},completed_{},timeouts_{};
    struct Observation {uint64_t tick{},elapsed{},request{};std::string asset;bool profile{},mask{},fallback{},ready{};};
    std::array<Observation,24> observations_{};uint64_t observation_count_{};
public:
    void available(bool value){std::scoped_lock lock(mutex_);available_=value;if(!value)pending_=false;}
    bool request(int from,int to,uint64_t now){
        std::scoped_lock lock(mutex_);
        if(!available_||from==to||(from!=3&&to!=3))return false;
        ++requests_;mode_=to;started_=now;revealed_=opaque_tick_=0;pending_=true;black_=committed_=rendered_=false;return true;
    }
    int commit(uint64_t now){std::scoped_lock lock(mutex_);
        if(!pending_||!black_||committed_||now<=opaque_tick_)return -1;
        committed_=true;++cuts_;return mode_;
    }
    bool cutting(){std::scoped_lock lock(mutex_);return pending_&&committed_;}
    bool pending(){std::scoped_lock lock(mutex_);return pending_;}
    int target_or(int selected){
        std::scoped_lock lock(mutex_);
        return pending_&&!committed_?mode_:selected;
    }
    void rendered(int mode,bool ready,uint64_t now,const std::string& asset,bool profile,bool mask,bool fallback){std::scoped_lock lock(mutex_);
        if(!pending_||!committed_||mode!=mode_)return;
        if(mode==3){const auto elapsed=now>=started_?now-started_:0;const auto* last=observation_count_?&observations_[(observation_count_-1)%observations_.size()]:nullptr;
            if(!last||last->request!=requests_||last->asset!=asset||last->profile!=profile||last->mask!=mask||last->fallback!=fallback||last->ready!=ready)
                observations_[observation_count_++%observations_.size()]={now,elapsed,requests_,asset,profile,mask,fallback,ready};
        }
        if(ready)rendered_=true;
    }
    float opacity(uint64_t now){std::scoped_lock lock(mutex_);
        if(!pending_)return 0;
        if(now<started_||now-started_>1500){pending_=false;++timeouts_;return 0;}
        if(!black_){const float a=std::clamp(float(now-started_)/65.0f,0.0f,1.0f);if(a==1){black_=true;opaque_tick_=now;}return a;}
        // A completely covered frame precedes the camera cut; reveal only after the new render succeeds.
        if(!rendered_)return 1;
        if(!revealed_){revealed_=now;return 1;}
        const float a=std::clamp(1.0f-float(now-revealed_)/85.0f,0.0f,1.0f);
        if(a==0){pending_=false;++completed_;}return a;
    }
    void clear(){std::scoped_lock lock(mutex_);pending_=false;}
    void report(std::ostream& out){std::scoped_lock lock(mutex_);
        out<<"\"view_switch_fade\":{\"available\":"<<(available_?"true":"false")<<",\"pending\":"<<(pending_?"true":"false")
           <<",\"requests\":"<<requests_<<",\"cuts\":"<<cuts_<<",\"completed\":"<<completed_<<",\"timeouts\":"<<timeouts_<<",\"observations\":[";
        const auto count=std::min<uint64_t>(observation_count_,observations_.size());
        for(uint64_t i=0;i<count;++i){if(i)out<<',';const auto& item=observations_[(observation_count_-count+i)%observations_.size()];
            out<<"{\"tick\":"<<item.tick<<",\"elapsed_ms\":"<<item.elapsed<<",\"request\":"<<item.request<<",\"asset\":\""<<item.asset<<"\",\"profile\":"<<(item.profile?"true":"false")<<",\"mask\":"<<(item.mask?"true":"false")<<",\"fallback\":"<<(item.fallback?"true":"false")<<",\"ready\":"<<(item.ready?"true":"false")<<'}';
        }out<<"]},";
    }
};
inline State state;
}
