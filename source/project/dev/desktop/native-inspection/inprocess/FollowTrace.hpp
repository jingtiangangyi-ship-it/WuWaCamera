#pragma once
#include "ActionAnchorPolicy.hpp"
#include "TorsoEyeAlignment.hpp"
#include <ostream>
#include <memory>

namespace wuwa_follow_trace {
using Vec=wuwa_self::Vec;
struct Entry {
    uint64_t tick{},generation{};
    uintptr_t actor{},mesh{},asset{};
    const char* model{"UNKNOWN"};
    unsigned kind{};
    int stability{};
    bool enabled{},head_valid{},custom{};
    bool attack{},sprint{};
    bool actor_heading_valid{},body_follow_active{},full_head_active{},full_head_waiting{};
    float actor_yaw{};
    Vec root{},head{},body{},control{},look{},reference{},candidate{},nominal{},final{};
    Vec raw_head{};std::array<Vec,2> hands{};
    bool torso_valid{};Vec torso_center{};float torso_shift{},torso_before{},torso_weight{};
    bool bilateral_applied{};
    bool chest_pose_valid{},shoulders_valid{};
    Vec raw_chest{},raw_neck{};std::array<Vec,2> shoulders{};
    std::array<float,4> chest_quaternion{0,0,0,1};
    bool raw_head_valid{},hands_valid{};
    std::array<float,4> mesh_quaternion{0,0,0,1};
    float step{},lowering{};
    bool surface_valid{};float surface_floor{};
};
class Trace {
    std::array<Entry,128> periodic_{};
    std::array<Entry,32> jumps_{};
    std::array<Entry,64> swim_{};
    std::array<Entry,16> swim_entry_{};
    uint64_t swim_count_{};
    uint64_t count_{},jump_count_{},sample_tick_{};
    Entry previous_{};
    struct Character {uintptr_t asset{};uint64_t count{},tick{};std::array<Entry,8> samples;};
    std::unique_ptr<std::array<Character,80>> characters_;
    uint64_t character_overflow_{};
public:
    void record(Entry value){
        if(value.custom&&value.shoulders_valid&&value.look[0]<=-40){
            if(!characters_)characters_=std::make_unique<std::array<Character,80>>();
            auto& characters=*characters_;
            auto found=std::find_if(characters.begin(),characters.end(),[&](const auto& c){return c.asset==value.asset;});
            if(found==characters.end())found=std::find_if(characters.begin(),characters.end(),[](const auto& c){return !c.asset;});
            if(found==characters.end())++character_overflow_;
            else if(!found->count||value.tick<found->tick||value.tick-found->tick>=250){
                found->asset=value.asset;found->tick=value.tick;
                const auto slot=found->count<8?found->count:2+(found->count-2)%6;
                found->samples[slot]=value;++found->count;
            }
        }
        if(previous_.actor==value.actor&&previous_.mesh==value.mesh&&previous_.asset==value.asset&&
           previous_.generation==value.generation&&value.tick>=previous_.tick&&value.tick-previous_.tick<=250){
            const auto prior=wuwa_self::sub(previous_.final,previous_.root);
            const auto current=wuwa_self::sub(value.final,value.root);
            value.step=wuwa_collision::distance(prior,current);
            if(value.step>=4.0f)jumps_[jump_count_++%jumps_.size()]=value;
        }
        if(value.kind==static_cast<unsigned>(wuwa_action_anchor::Kind::swim)){
            if(previous_.kind!=value.kind||previous_.actor!=value.actor||previous_.mesh!=value.mesh||
               previous_.asset!=value.asset||previous_.generation!=value.generation)swim_count_=0;
            if(swim_count_<swim_entry_.size())swim_entry_[swim_count_]=value;
            swim_[swim_count_++%swim_.size()]=value;
        }
        if(!count_||value.tick<sample_tick_||value.tick-sample_tick_>=50||value.enabled!=previous_.enabled||value.head_valid!=previous_.head_valid){
            periodic_[count_++%periodic_.size()]=value;sample_tick_=value.tick;
        }
        previous_=value;
    }
    void report(std::ostream& file)const{
        auto vector=[&](const auto& v){file<<'[';for(size_t i=0;i<v.size();++i){if(i)file<<',';if(std::isfinite(v[i]))file<<v[i];else file<<"null";}file<<']';};
        auto entry=[&](const Entry& e){
            file<<"{\"tick\":"<<e.tick<<",\"actor\":"<<e.actor<<",\"mesh\":"<<e.mesh<<",\"asset\":"<<e.asset
                <<",\"model\":\""<<e.model<<'"'
                <<",\"generation\":"<<e.generation<<",\"kind\":"<<e.kind<<",\"follow\":"<<(e.enabled?"true":"false")
                <<",\"head_valid\":"<<(e.head_valid?"true":"false")<<",\"custom\":"<<(e.custom?"true":"false")<<",\"stability\":"<<e.stability
                <<",\"requested_lowering_cm\":"<<e.lowering<<",\"attack_input_request\":"<<(e.attack?"true":"false")
                <<",\"sprint_state_request\":"<<(e.sprint?"true":"false");
            file<<",\"actor_heading_valid\":"<<(e.actor_heading_valid?"true":"false")
                <<",\"actor_yaw\":"<<e.actor_yaw<<",\"body_follow_active\":"<<(e.body_follow_active?"true":"false")
                <<",\"full_head_active\":"<<(e.full_head_active?"true":"false")
                <<",\"full_head_waiting\":"<<(e.full_head_waiting?"true":"false");
            file<<",\"swim_surface_valid\":"<<(e.surface_valid?"true":"false")<<",\"swim_surface_eye_floor_z\":"<<e.surface_floor;
            for(const auto& pair:std::array<std::pair<const char*,const Vec*>,9>{{{"root",&e.root},{"head_angles",&e.head},{"body_angles",&e.body},
                {"control_angles",&e.control},{"output_angles",&e.look},{"reference",&e.reference},{"candidate",&e.candidate},{"nominal",&e.nominal},{"final",&e.final}}}){
                file<<",\""<<pair.first<<"\":";vector(*pair.second);
            }
            file<<",\"raw_head_valid\":"<<(e.raw_head_valid?"true":"false")<<",\"raw_head\":";vector(e.raw_head);
            file<<",\"torso_alignment_valid\":"<<(e.torso_valid?"true":"false")<<",\"torso_center\":";vector(e.torso_center);
            const float yaw=e.look[1]*0.017453292519943295f;
            const float lateral=(e.final[0]-e.torso_center[0])*-std::sin(yaw)+(e.final[1]-e.torso_center[1])*std::cos(yaw);
            file<<",\"torso_shift_cm\":"<<e.torso_shift<<",\"torso_weight\":"<<e.torso_weight<<",\"torso_before_cm\":"<<e.torso_before
                <<",\"torso_final_cm\":"<<(e.torso_valid?lateral:0);
            file<<",\"hands_valid\":"<<(e.hands_valid?"true":"false")<<",\"hands\":[";vector(e.hands[0]);file<<',';vector(e.hands[1]);
            file<<"],\"chest_pose_valid\":"<<(e.chest_pose_valid?"true":"false")<<",\"raw_chest\":";vector(e.raw_chest);
            file<<",\"raw_neck\":";vector(e.raw_neck);file<<",\"chest_quaternion\":";vector(e.chest_quaternion);
            file<<",\"shoulders_valid\":"<<(e.shoulders_valid?"true":"false")<<",\"shoulders\":[";vector(e.shoulders[0]);file<<',';vector(e.shoulders[1]);
            file<<"],\"mesh_quaternion\":";vector(e.mesh_quaternion);
            file<<",\"root_relative_step_cm\":";if(std::isfinite(e.step))file<<e.step;else file<<"null";file<<'}';
        };
        file<<"\"follow_trace_count\":"<<count_<<",\"follow_trace\":[";
        const auto count=std::min<uint64_t>(count_,periodic_.size());
        for(uint64_t i=0;i<count;++i){if(i)file<<',';entry(periodic_[(count_-count+i)%periodic_.size()]);}
        file<<"],\"follow_trace_jump_count\":"<<jump_count_<<",\"follow_trace_jumps\":[";
        const auto jumps=std::min<uint64_t>(jump_count_,jumps_.size());
        for(uint64_t i=0;i<jumps;++i){if(i)file<<',';entry(jumps_[(jump_count_-jumps+i)%jumps_.size()]);}
        file<<"],\"swim_trace_count\":"<<swim_count_<<",\"swim_entry_trace\":[";
        for(uint64_t i=0;i<std::min<uint64_t>(swim_count_,swim_entry_.size());++i){if(i)file<<',';entry(swim_entry_[i]);}
        file<<"],\"swim_trace\":[";
        const auto swim_count=std::min<uint64_t>(swim_count_,swim_.size());
        for(uint64_t i=0;i<swim_count;++i){if(i)file<<',';entry(swim_[(swim_count_-swim_count+i)%swim_.size()]);}
        file<<"],\"character_pose_ledger\":{\"capacity\":80,\"samples_per_asset\":8,\"overflow\":"<<character_overflow_<<",\"characters\":[";
        bool comma{};if(characters_)for(const auto& c:*characters_)if(c.asset){
            if(comma)file<<',';comma=true;file<<"{\"asset\":"<<c.asset<<",\"captured\":"<<c.count<<",\"samples\":[";
            for(size_t i=0;i<(std::min)(c.count,uint64_t{8});++i){if(i)file<<',';entry(c.samples[i]);}file<<"]}";
        }file<<"]},";
    }
};
}
