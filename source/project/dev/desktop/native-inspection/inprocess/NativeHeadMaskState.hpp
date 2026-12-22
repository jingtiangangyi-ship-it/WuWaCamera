#pragma once
#include <Windows.h>
#include <atomic>
#include <cstdint>

namespace wuwa_native_mask {
class State {
    std::atomic<bool> requested_{};
    std::atomic<int> feedback_{};
    std::atomic<uint64_t> revision_{1},applied_revision_{},pawn_{},mesh_{},asset_{},tick_{};
    mutable std::atomic<uint64_t> newer_ack_rechecks_{};
    std::atomic<unsigned> hidden_parts_{7};
public:
    enum Part:unsigned {head=1,hair=2,complete=4,all=head|hair|complete};
    bool requested()const{return requested_.load();}
    int feedback()const{return feedback_;}
    void feedback(int value){feedback_=value;}
    uint64_t revision()const{return revision_.load();}
    uint64_t newer_ack_rechecks()const{return newer_ack_rechecks_.load();}
    void request(bool value){if(requested_.exchange(value)!=value)++revision_;}
    void acknowledge(uint64_t revision,uint64_t pawn,uint64_t mesh,uint64_t asset,uint64_t tick,unsigned parts=all){
        hidden_parts_=parts;
        pawn_=pawn;mesh_=mesh;asset_=asset;tick_=tick;applied_revision_=revision;
    }
    void clear_applied(){applied_revision_=0;}
    bool active(uint64_t pawn,uint64_t mesh,uint64_t asset,uint64_t now,unsigned required=all)const{
        const auto revision=revision_.load();const auto tick=tick_.load();
        if(!requested_||applied_revision_!=revision||!pawn||!mesh||!asset||pawn_!=pawn||mesh_!=mesh||asset_!=asset)return false;
        if((hidden_parts_.load()&required)!=required)return false;
        // Render publication can be newer than the camera callback's captured time.
        // Validate it against uptime read after publication, retaining the same 500ms lease.
        if(tick>now){++newer_ack_rechecks_;now=GetTickCount64();}
        return now>=tick&&now-tick<=500&&revision_.load()==revision;
    }
    bool any_active(uint64_t now)const{return active(pawn_,mesh_,asset_,now);}
};
inline State state;
}
