#pragma once
#include "AnimatedEyeAnchor.hpp"
#include "FreeLookGamepad.hpp"
#include "FirstPersonActionSignals.hpp"
#include "BonePoseCapture.hpp"
#include <atomic>
#include <cstdint>
#include <iomanip>
#include <mutex>
#include <ostream>

namespace wuwa_action_trace {
using Vec=wuwa_eye::Vec;
struct Pose {
    // Bone transforms are component-space; root and mesh are render-world transforms.
    std::array<wuwa_eye::Transform,6> transforms{};
    std::array<bool,6> valid{};
    bool coherent{};
};
struct Entry {
    uint64_t tick{},generation{},actor{},root{},mesh{},asset{},view_generation{};
    std::array<char,96> model{};
    Pose pose;
    std::vector<wuwa_bone_capture::RawPose> skin_pose;
    wuwa_action_signals::Sample signals;
    Vec stock_position{},stock_angles{},final_position{},final_angles{};
    // raw source, filtered source, fallback, calibrated, candidate, nominal,
    // pre/post torso, post framing, post recovery; absent stages are serialized as null.
    std::array<Vec,10> eyes{};
    std::array<bool,10> eye_valid{};
    bool profile{},native_eye{},mask_active{},mask_requested{},fallback{},transition{},full_rotation{};
    bool movement_valid{},mouse_recent{},keyboard_valid{},keyboard_action{};
    uint8_t movement_mode{},movement_custom{};
    int mode{},mask_feedback{},pad_source{};
    int idle_phase{-1};
    float idle_offset{},idle_heading{},idle_quality{};
    bool idle_reference{},idle_reliable{};
    uint64_t mask_revision{},keyboard_epoch{},keyboard_movement{},keyboard_actions{};
    std::array<float,2> pad_axes{};
    float fov{},filter_alpha{};
    double sample_delta_ms{};
    const char* self_reason{"NOT_SAMPLED"};
    const char* world_reason{"NOT_SAMPLED"};
};
class Trace {
    std::array<Entry,256> ring_{};
    mutable std::mutex mutex_;
    std::atomic<bool> enabled_{};
    std::atomic<bool> continuous_{};
    std::atomic<bool> capture_skin_{};
    std::atomic<bool> faulted_{};
    uint64_t tick_{},attempts_{},produced_{},read_{},dropped_{},suppressed_{},published_tick_{},motion_tick_{};
    Entry previous_;
    bool previous_valid_{};
    static constexpr uint64_t budget=8192;
    wuwa_free_look_pad::Source pad_;
    static bool displaced(const Vec& a,const Vec& b){float d{};for(size_t i=0;i<3;++i)d+=(a[i]-b[i])*(a[i]-b[i]);return d>.25f;}
    static bool changed(const Entry& a,const Entry& b){
        if(a.actor!=b.actor||a.mesh!=b.mesh||a.asset!=b.asset||a.generation!=b.generation||a.view_generation!=b.view_generation||a.mode!=b.mode||
           a.native_eye!=b.native_eye||a.mask_active!=b.mask_active||a.mask_revision!=b.mask_revision||a.fallback!=b.fallback||a.transition!=b.transition||
           a.pose.coherent!=b.pose.coherent||a.keyboard_movement!=b.keyboard_movement||a.keyboard_actions!=b.keyboard_actions||a.idle_phase!=b.idle_phase)return true;
        const auto& x=a.signals;const auto& y=b.signals;
        if(x.status!=y.status||x.performance!=y.performance||x.performance_index!=y.performance_index||x.skill!=y.skill||x.state_skill!=y.state_skill||
           x.state_stand!=y.state_stand||x.position!=y.position||x.move!=y.move||x.direction!=y.direction)return true;
        for(size_t i=0;i<a.pose.valid.size();++i){
            if(a.pose.valid[i]!=b.pose.valid[i])return true;if(!a.pose.valid[i])continue;
            const auto& p=a.pose.transforms[i];const auto& q=b.pose.transforms[i];
            if(displaced(p.translation,q.translation))return true;
            float dot{},pn{},qn{};for(size_t j=0;j<4;++j){dot+=p.rotation[j]*q.rotation[j];pn+=p.rotation[j]*p.rotation[j];qn+=q.rotation[j]*q.rotation[j];}
            // One degree of quaternion change selects denser logging, never a camera policy.
            if(dot*dot<pn*qn*.99992385f)return true;
        }
        for(size_t i=0;i<3;++i)if(std::abs(std::remainder(a.final_angles[i]-b.final_angles[i],360.0f))>.5f)return true;
        return displaced(a.final_position,b.final_position);
    }
    void enqueue(const Entry& value){
        if(!continuous_.load()&&produced_>=budget)return;
        if(produced_-read_==ring_.size()){++read_;++dropped_;}
        ring_[produced_++%ring_.size()]=value;published_tick_=value.tick;
    }
public:
    void enable(bool value,bool continuous=false,bool capture_skin=false){capture_skin_=capture_skin;continuous_=continuous;enabled_=value;}
    bool capture_skin()const{return capture_skin_;}
    void fault(){faulted_=true;enabled_=false;}
    bool due(uint64_t now){
        if(!enabled_.load())return false;
        std::scoped_lock lock(mutex_);
        if((!continuous_.load()&&produced_>=budget)||(attempts_&&now>=tick_&&now-tick_<50))return false;
        tick_=now;++attempts_;return true;
    }
    void record(Entry value){
        value.pad_axes=pad_.read(value.tick);value.pad_source=pad_.selected_source();
        std::scoped_lock lock(mutex_);
        const auto& s=value.signals;
        const bool input=value.mouse_recent||value.keyboard_action||value.pad_axes[0]!=0||value.pad_axes[1]!=0||
            (s.status==1&&(s.performance||s.skill||s.state_skill||s.forward!=0||s.right!=0||s.look_yaw!=0||s.look_pitch!=0));
        const bool motion=!previous_valid_||value.tick<previous_.tick||changed(value,previous_)||input;
        if(motion){
            if(previous_valid_&&previous_.tick>published_tick_&&value.tick>=previous_.tick&&value.tick-previous_.tick<=250)enqueue(previous_);
            motion_tick_=value.tick;
        }
        const bool tail=value.tick>=motion_tick_&&value.tick-motion_tick_<=1000;
        if(motion||tail||value.tick<published_tick_||value.tick-published_tick_>=500)enqueue(value);else ++suppressed_;
        previous_=value;previous_valid_=true;
    }
    static void write(std::ostream& out,const Entry& e){
        const auto precision=out.precision();out<<std::setprecision(9);
        const auto vec=[&](const auto& v){out<<'[';bool comma{};for(const auto x:v){if(comma)out<<',';comma=true;if(std::isfinite(x))out<<x;else out<<"null";}out<<']';};
        out<<"{\"schema\":1,\"tick\":"<<e.tick<<",\"actor\":"<<e.actor<<",\"root\":"<<e.root<<",\"mesh\":"<<e.mesh<<",\"asset\":"<<e.asset
           <<",\"generation\":"<<e.generation<<",\"view_generation\":"<<e.view_generation<<",\"model\":\""<<e.model.data()<<"\",\"mode\":"<<e.mode
           <<",\"pose_coherent\":"<<(e.pose.coherent?"true":"false")<<",\"transforms\":{";
        constexpr std::array<const char*,6> names{"root_world","mesh_world","pelvis_component","chest_component","neck_component","head_component"};
        for(size_t i=0;i<names.size();++i){if(i)out<<',';out<<'"'<<names[i]<<"\":";
            if(!e.pose.valid[i]){out<<"null";continue;}const auto& p=e.pose.transforms[i];
            out<<"{\"rotation\":";vec(p.rotation);out<<",\"position\":";vec(p.translation);out<<",\"scale\":";vec(p.scale);out<<'}';}
        out<<'}';
        if(!e.skin_pose.empty()){
            out<<",\"skin_component_raw48\":[";
            for(size_t i=0;i<e.skin_pose.size();++i){if(i)out<<',';wuwa_bone_capture::hex(out,e.skin_pose[i]);}
            out<<']';
        }
        out<<",\"stock_position\":";vec(e.stock_position);out<<",\"stock_angles\":";vec(e.stock_angles);
        out<<",\"final_position\":";vec(e.final_position);out<<",\"final_angles\":";vec(e.final_angles);
        constexpr std::array<const char*,10> stages{"raw_source","filtered_source","fallback_reference","calibrated_eye","candidate","nominal","pre_torso","post_torso","post_framing","post_recovery"};
        out<<",\"eyes\":{";for(size_t i=0;i<stages.size();++i){if(i)out<<',';out<<'"'<<stages[i]<<"\":";if(e.eye_valid[i])vec(e.eyes[i]);else out<<"null";}
        out<<"},\"profile_available\":"<<(e.profile?"true":"false")<<",\"native_eye_used\":"<<(e.native_eye?"true":"false")
           <<",\"mask_active_at_observation\":"<<(e.mask_active?"true":"false")<<",\"mask_requested\":"<<(e.mask_requested?"true":"false")
           <<",\"mask_revision\":"<<e.mask_revision<<",\"mask_feedback\":"<<e.mask_feedback<<",\"mask_lease_limit_ms\":500,\"mask_ack_age_ms\":null"
           <<",\"stock_fallback\":"<<(e.fallback?"true":"false")<<",\"transition\":"<<(e.transition?"true":"false")
           <<",\"full_rotation\":"<<(e.full_rotation?"true":"false")<<",\"fov\":"<<e.fov<<",\"filter_alpha\":"<<e.filter_alpha
           <<",\"sample_delta_ms\":"<<e.sample_delta_ms<<",\"movement_valid\":"<<(e.movement_valid?"true":"false")
           <<",\"movement_mode\":"<<unsigned(e.movement_mode)<<",\"movement_custom\":"<<unsigned(e.movement_custom)
           <<",\"action_signals\":{\"status\":"<<e.signals.status<<",\"performance\":"<<e.signals.performance<<",\"performance_index\":"<<e.signals.performance_index
           <<",\"skill_object\":"<<e.signals.skill<<",\"state_skill\":"<<e.signals.state_skill<<",\"state_stand\":"<<e.signals.state_stand
           <<",\"position\":"<<e.signals.position<<",\"move\":"<<e.signals.move<<",\"direction\":"<<e.signals.direction
           <<",\"forward\":"<<e.signals.forward<<",\"right\":"<<e.signals.right<<",\"look_yaw\":"<<e.signals.look_yaw<<",\"look_pitch\":"<<e.signals.look_pitch<<",\"errors\":"<<e.signals.errors<<'}'
           <<",\"idle_camera\":{\"phase\":"<<e.idle_phase<<",\"offset\":"<<e.idle_offset<<",\"heading\":"<<e.idle_heading
           <<",\"quality\":"<<e.idle_quality<<",\"reference\":"<<(e.idle_reference?"true":"false")<<",\"reliable\":"<<(e.idle_reliable?"true":"false")<<'}'
           <<",\"animation_phase\":null,\"animation_id\":null,\"input\":{\"mouse_recent\":"<<(e.mouse_recent?"true":"false")
           <<",\"keyboard_valid\":"<<(e.keyboard_valid?"true":"false")<<",\"keyboard_action\":"<<(e.keyboard_action?"true":"false")
           <<",\"keyboard_epoch\":"<<e.keyboard_epoch<<",\"movement_revision\":"<<e.keyboard_movement<<",\"action_revision\":"<<e.keyboard_actions
           <<",\"raw_pad_source\":"<<e.pad_source<<",\"raw_pad_axes\":";vec(e.pad_axes);
        out<<"},\"self_reason\":\""<<e.self_reason<<"\",\"world_reason\":\""<<e.world_reason<<"\"}\n";out.precision(precision);
    }
    void drain(std::ostream& out){
        // Only copy under the queue lock; serialization and disk IO stay on the worker.
        for(;;){if(!out){fault();return;}Entry entry;{std::scoped_lock lock(mutex_);if(read_==produced_)break;entry=ring_[read_++%ring_.size()];}write(out,entry);}
    }
    void report(std::ostream& out)const{
        std::scoped_lock lock(mutex_);out<<"\"action_pose_trace\":{\"schema\":1,\"enabled\":"<<(enabled_?"true":"false")
            <<",\"faulted\":"<<(faulted_?"true":"false")<<",\"interval_ms\":50,\"quiet_interval_ms\":500,\"motion_tail_ms\":1000,\"sample_budget\":"<<(continuous_?0:budget)
            <<",\"sampling_attempts\":"<<attempts_<<",\"quiet_suppressed\":"<<suppressed_<<",\"continuous\":"<<(continuous_?"true":"false")
            <<",\"budget_exhausted\":"<<(!continuous_.load()&&produced_>=budget?"true":"false")
            <<",\"produced\":"<<produced_<<",\"dropped\":"<<dropped_
            <<",\"camera_modified\":false,\"animation_phase_verified\":false},";
    }
};
inline Trace trace;
}
