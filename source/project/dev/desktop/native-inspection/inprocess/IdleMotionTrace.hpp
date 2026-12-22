#pragma once
#include "FollowTrace.hpp"
#include "AnimationSampleClock.hpp"
#include <iomanip>

namespace wuwa_idle_trace {
struct Entry {
    wuwa_follow_trace::Entry frame;
    wuwa_animation_clock::Reading clock;
    wuwa_eye::Vec raw_eye{},filtered_eye{},render_eye{},render_angles{};
    double delta_ms{};
    float alpha{};
    bool native_eye{},requested{};
};
class Trace {
    std::array<Entry,128> samples_{};
    Entry previous_{};
    uint64_t count_{};
    double stationary_ms_{};
    bool previous_valid_{};
public:
    void reset_tracking(){previous_valid_=false;stationary_ms_=0;}
    void record(const Entry& value){
        const auto& a=previous_.frame;const auto& b=value.frame;
        const auto elapsed=wuwa_animation_clock::elapsed_ms(previous_.clock,value.clock);
        bool stationary=previous_valid_&&elapsed&&*elapsed>0&&*elapsed<=100&&
            a.actor==b.actor&&a.mesh==b.mesh&&a.asset==b.asset&&a.generation==b.generation&&
            b.kind==static_cast<unsigned>(wuwa_action_anchor::Kind::ground)&&
            wuwa_collision::distance(a.root,b.root)<=0.02f;
        for(size_t i=0;i<3&&stationary;++i)stationary=std::abs(std::remainder(b.control[i]-a.control[i],360.0f))<=0.02f;
        stationary_ms_=stationary?stationary_ms_+*elapsed:0;
        if(stationary_ms_>=300){const auto slot=count_<128?count_:32+(count_-32)%96;samples_[slot]=value;++count_;}
        previous_=value;previous_valid_=true;
    }
    void report(std::ostream& out)const{
        const auto precision=out.precision();out<<std::setprecision(9);
        const auto vec=[&](const auto& v){out<<'[';bool comma{};for(const auto x:v){if(comma)out<<',';comma=true;if(std::isfinite(x))out<<x;else out<<"null";}out<<']';};
        out<<"\"idle_motion_trace\":{\"capacity\":128,\"captured\":"<<count_<<",\"classification\":\"STATIONARY_ROOT_AND_CONTROL_NOT_ANIMATION_ID\",\"samples\":[";
        for(size_t i=0;i<(std::min)(count_,uint64_t{128});++i){const auto& s=samples_[i];const auto& f=s.frame;if(i)out<<',';
            out<<"{\"tick\":"<<f.tick<<",\"qpc\":"<<s.clock.counter<<",\"frequency\":"<<s.clock.frequency
               <<",\"actor\":"<<f.actor<<",\"mesh\":"<<f.mesh<<",\"asset\":"<<f.asset<<",\"generation\":"<<f.generation
               <<",\"delta_ms\":"<<s.delta_ms<<",\"alpha\":"<<s.alpha<<",\"native_eye\":"<<(s.native_eye?"true":"false")
               <<",\"mask_requested\":"<<(s.requested?"true":"false")<<",\"hands_valid\":"<<(f.hands_valid?"true":"false");
            out<<",\"root\":";vec(f.root);out<<",\"control\":";vec(f.control);out<<",\"mesh_quaternion\":";vec(f.mesh_quaternion);
            out<<",\"raw_eye\":";vec(s.raw_eye);out<<",\"filtered_eye\":";vec(s.filtered_eye);out<<",\"render_eye\":";vec(s.render_eye);
            out<<",\"render_angles\":";vec(s.render_angles);out<<",\"raw_head\":";vec(f.raw_head);
            out<<",\"hands\":[";vec(f.hands[0]);out<<',';vec(f.hands[1]);out<<']';
            out<<",\"chest_pose_valid\":"<<(f.chest_pose_valid?"true":"false")<<",\"raw_chest\":";vec(f.raw_chest);
            out<<",\"raw_neck\":";vec(f.raw_neck);out<<",\"chest_quaternion\":";vec(f.chest_quaternion);
            out<<",\"shoulders_valid\":"<<(f.shoulders_valid?"true":"false")<<",\"shoulders\":[";vec(f.shoulders[0]);out<<',';vec(f.shoulders[1]);out<<"]}";
        }out<<"]},";out.precision(precision);
    }
};
}
