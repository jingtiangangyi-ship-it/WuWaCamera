#pragma once
#include "BodyMoveIntent.hpp"
#include <array>
#include <iomanip>
#include <limits>
#include <ostream>

namespace wuwa_body_stop {
struct Sample {
    uint64_t tick{};
    float forward{},right{},world_x{},world_y{},x{},y{},vx{},vy{},yaw{},control{};
    uint8_t keys{};
    bool action{},applied{};
    const char* reason{"NONE"};
};
class Evidence {
    struct Stop {std::array<Sample,40> samples{};size_t count{};uint64_t released{},generation{},epoch{};uintptr_t pawn{};};
    std::array<Stop,16> stops_{};
    std::array<Sample,8> before_{};
    size_t next_{},total_{},before_next_{},before_count_{};
    uint64_t last_sample_{},generation_{},epoch_{};
    uintptr_t pawn_{};
    bool backward_{},sideways_{},active_{};
public:
    void sample(uintptr_t pawn,uint64_t generation,uint64_t epoch,const Sample& value){
        if(pawn_!=pawn||generation_!=generation||epoch_!=epoch||value.tick<last_sample_||
           (last_sample_&&value.tick-last_sample_>250)){
            active_=false;backward_=false;sideways_=false;before_count_=0;before_next_=0;last_sample_=0;
        }
        pawn_=pawn;generation_=generation;epoch_=epoch;
        const bool back=value.forward< -0.0001f;
        const bool side=std::abs(value.forward)<=0.0001f&&std::abs(value.right)>0.0001f;
        const bool release=(backward_&&!back)||(sideways_&&!side&&std::abs(value.forward)<=0.0001f&&std::abs(value.right)<=0.0001f);
        backward_=back;sideways_=side;
        if(release){
            auto& stop=stops_[next_];stop=Stop{};stop.released=value.tick;stop.pawn=pawn;stop.generation=generation;stop.epoch=epoch;
            for(size_t i=0;i<before_count_;++i)stop.samples[stop.count++]=before_[(before_next_+8-before_count_+i)%8];
            next_=(next_+1)%stops_.size();++total_;active_=true;
        }
        if(!release&&last_sample_&&value.tick-last_sample_<16)return;
        last_sample_=value.tick;
        if(active_){
            auto& stop=stops_[(next_+stops_.size()-1)%stops_.size()];
            if(value.tick>=stop.released&&value.tick-stop.released<=500&&stop.count<stop.samples.size())stop.samples[stop.count++]=value;
            else active_=false;
        }
        before_[before_next_]=value;before_next_=(before_next_+1)%before_.size();before_count_=(std::min)(before_count_+1,before_.size());
    }
    void report(std::ostream& out)const{
        const auto precision=out.precision();out<<std::setprecision(std::numeric_limits<float>::max_digits10);
        out<<"{\"read_only\":true,\"stop_count\":"<<total_<<",\"capacity\":16,"
           <<"\"columns\":[\"tick\",\"forward_axis\",\"right_axis\",\"committed_world_x\",\"committed_world_y\","
           <<"\"root_x\",\"root_y\",\"velocity_x\",\"velocity_y\",\"root_yaw\",\"control_yaw\",\"keyboard_mask\",\"action\",\"policy_apply\",\"reason\"],\"events\":[";
        const auto count=(std::min)(total_,stops_.size());
        for(size_t i=0;i<count;++i){
            if(i)out<<',';const auto& stop=stops_[(next_+stops_.size()-count+i)%stops_.size()];
            out<<"{\"released\":"<<stop.released<<",\"pawn\":"<<stop.pawn<<",\"generation\":"<<stop.generation
               <<",\"input_epoch\":"<<stop.epoch<<",\"samples\":[";
            for(size_t j=0;j<stop.count;++j){
                if(j)out<<',';const auto& s=stop.samples[j];
                out<<'['<<s.tick<<','<<s.forward<<','<<s.right<<','<<s.world_x<<','<<s.world_y<<','<<s.x<<','<<s.y<<','
                   <<s.vx<<','<<s.vy<<','<<s.yaw<<','<<s.control<<','<<unsigned(s.keys)<<','<<s.action<<','<<s.applied<<",\""<<s.reason<<"\"]";
            }
            out<<"]}";
        }
        out<<"]}";out.precision(precision);
    }
};
}
