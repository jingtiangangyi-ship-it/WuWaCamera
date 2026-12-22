#pragma once
#include <array>
#include <cstdint>
#include <mutex>
#include <algorithm>

namespace wuwa_render_witness {
struct Frame {
    uint64_t tick{},seq{},generation{},pawn{},mesh{},asset{},view_info{};
    int mode{};
    int asset_family{};
    std::array<float,3> root{},eye{},rotation{},head{};
    std::array<float,12> mesh_transform{};
    bool head_valid{};
    bool first_person_output{},high_eye{};
    float fov{};
    // Exit coverage is rendering-only. Never grant camera or body control.
    bool exit_head_mask{};
    bool mask_output()const{return (mode==3&&first_person_output)||exit_head_mask;}
};
class Bus {
    std::mutex mutex_;
    Frame frame_;
    std::array<Frame,64> history_{};
    size_t count_{};uint64_t scope_epoch_{},publish_seq_{};
public:
    struct Snapshot {Frame current;std::array<Frame,64> frames;size_t count;uint64_t scope_epoch;};
    // A ViewHeader output address is a temporary destination, not a camera ID.
    static bool same_scope(const Frame& a,const Frame& b){return a.pawn==b.pawn&&a.mesh==b.mesh&&a.asset==b.asset&&a.generation==b.generation&&a.mode==b.mode&&a.asset_family==b.asset_family&&a.exit_head_mask==b.exit_head_mask;}
    void publish(const Frame& value){std::scoped_lock lock(mutex_);
        if(!same_scope(value,frame_)||value.tick<frame_.tick||!value.pawn){count_=0;history_={};++scope_epoch_;}
        frame_=value;
        frame_.seq=value.tick&&value.pawn?++publish_seq_:0;
        if(!value.tick||!value.pawn||(value.mode==3&&!value.first_person_output))return;
        if(count_&&history_[0].tick==value.tick&&history_[0].mesh_transform==value.mesh_transform&&history_[0].eye==value.eye&&history_[0].rotation==value.rotation&&history_[0].fov==value.fov&&history_[0].high_eye==value.high_eye){history_[0]=frame_;return;}
        for(size_t i=(std::min)(count_,history_.size()-1);i>0;--i)history_[i]=history_[i-1];
        history_[0]=frame_;count_=(std::min)(count_+1,history_.size());
    }
    Frame read(){std::scoped_lock lock(mutex_);return frame_;}
    Snapshot snapshot(){std::scoped_lock lock(mutex_);return {frame_,history_,count_,scope_epoch_};}
    void clear(){publish({});}
};
inline Bus bus;
// Keep bounded completed-frame history across ordinary camera updates. A failed
// update still revokes the whole scope before returning to the caller.
class MainUpdate {
    Bus* bus_{};
    bool accepted_{};
public:
    explicit MainUpdate(Bus* target):bus_(target){}
    MainUpdate(const MainUpdate&)=delete;
    MainUpdate& operator=(const MainUpdate&)=delete;
    void accept(){accepted_=true;}
    ~MainUpdate(){if(bus_&&!accepted_)bus_->clear();}
};
}
