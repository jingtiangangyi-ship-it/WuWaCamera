#pragma once
#include "SoftBodyTurnPolicy.hpp"
#include <array>
#include <iomanip>
#include <ostream>

namespace wuwa_soft_body_turn {
struct Event {
    uint64_t tick{},pawn{},generation{};wuwa_animation_clock::Reading clock;
    float live{},control{},vx{},vy{},target{},step{},speed{},error{};
    bool apply{},rebased{};const char* reason{"NOT_SAMPLED"};
};
class Evidence {
    std::array<Event,64> events_{};uint64_t count_{};
public:
    void record(Event value){const auto slot=count_<64?count_:16+(count_-16)%48;events_[slot]=value;++count_;}
    void report(std::ostream& out)const{
        const auto precision=out.precision();out<<std::setprecision(9);
        out<<"{\"free_degrees\":"<<Policy::free_degrees<<",\"settle_degrees\":"<<Policy::settle_degrees
           <<",\"max_degrees_per_second\":"<<Policy::max_speed<<",\"acceleration_degrees_per_second_squared\":"<<Policy::acceleration
           <<",\"capacity\":64,\"count\":"<<count_<<",\"events\":[";
        for(size_t i=0;i<(std::min)(count_,uint64_t{64});++i){const auto& e=events_[i];if(i)out<<',';
            out<<"{\"tick\":"<<e.tick<<",\"qpc\":"<<e.clock.counter<<",\"frequency\":"<<e.clock.frequency<<",\"pawn\":"<<e.pawn<<",\"generation\":"<<e.generation
               <<",\"live_yaw\":"<<e.live<<",\"control_yaw\":"<<e.control<<",\"target_yaw\":"<<e.target<<",\"step\":"<<e.step
               <<",\"speed\":"<<e.speed<<",\"relative_error\":"<<e.error<<",\"vx\":"<<e.vx<<",\"vy\":"<<e.vy
               <<",\"applied\":"<<(e.apply?"true":"false")<<",\"rebased\":"<<(e.rebased?"true":"false")<<",\"reason\":\""<<e.reason<<"\"}";
        }out<<"]}";out.precision(precision);
    }
};
}
