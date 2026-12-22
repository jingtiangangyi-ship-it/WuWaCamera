#pragma once
#include "HeadRotation.hpp"
namespace wuwa_swim_eye {
class Filter {
    std::array<uint64_t,4> identity_{};wuwa_eye::Vec offset_{};uint64_t tick_{};bool ready_{};
public:
    void reset(){ready_=false;}
    wuwa_eye::Vec apply(const wuwa_eye::Vec& eye,const wuwa_eye::Vec& root,const wuwa_head_rotation::Quat& frame,
        const std::array<uint64_t,4>& identity,uint64_t now,int stability=100){
        if(stability==0){reset();return eye;}
        auto local=eye;for(size_t i=0;i<3;++i)local[i]-=root[i];
        local=wuwa_head_rotation::rotate(wuwa_head_rotation::inverse(frame),local);
        if(!ready_||identity_!=identity||now<tick_||now-tick_>250){offset_=local;ready_=true;}
        else{
            const float alpha=-std::expm1(-static_cast<float>(now-tick_)/(1.4f*stability));
            for(size_t i=0;i<3;++i)offset_[i]+=alpha*(local[i]-offset_[i]);
        }
        auto correction=offset_;float distance{};
        for(size_t i=0;i<3;++i){correction[i]-=local[i];distance+=correction[i]*correction[i];}
        const float scale=distance>32*32?32/std::sqrt(distance):1;
        for(size_t i=0;i<3;++i)local[i]+=correction[i]*scale;
        auto out=wuwa_head_rotation::rotate(frame,local);for(size_t i=0;i<3;++i)out[i]+=root[i];
        identity_=identity;tick_=now;return out;
    }
};
}
