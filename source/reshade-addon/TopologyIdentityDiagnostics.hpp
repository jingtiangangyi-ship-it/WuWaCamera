#pragma once
#include "RenderIdentityWitness.hpp"
#include <array>
#include <cmath>
#include <cstring>
#include <ostream>

namespace wuwa_topology_diagnostics {
struct Sample {
    uint64_t tick{},epoch{},pipeline{},vertex{},model_resource{},model_offset{},model_generation{},view_resource{},view_offset{},view_generation{};
    uint32_t reason{},targets{},model_reg{},model_space{},view_reg{},view_space{};
    size_t native_count{},matching_models{};
    bool pass_proof{},profile_confirmed{};
    const char* model_status{"UNKNOWN"};const char* view_status{"UNKNOWN"};
    std::array<uint64_t,8> rts{};
    uint64_t depth{};
    std::array<float,6> viewport{};
    wuwa_render_witness::Frame current,candidate;
    std::array<unsigned char,64> model{};
    std::array<unsigned char,1136> view{};
};
class Recorder {
    inline static constexpr std::array<int,5> families{17,74,62,1,27};
    std::array<std::array<Sample,16>,2*(families.size()+1)> samples_{};
    std::array<uint64_t,2*(families.size()+1)> counts_{},last_tick_{};
    static size_t group(int family,uint32_t reason){
        const auto found=std::find(families.begin(),families.end(),family);
        return static_cast<size_t>(found-families.begin())*2+reason-8;
    }
    template<class Values>static void values(std::ostream& out,const Values& value){
        out<<'[';bool comma{};for(const auto x:value){if(comma)out<<',';comma=true;
            if(std::isfinite(static_cast<double>(x)))out<<x;else out<<"null";}out<<']';
    }
    template<size_t N>static void hex(std::ostream& out,const std::array<unsigned char,N>& bytes){
        constexpr char digits[]="0123456789abcdef";out<<'"';for(const auto x:bytes)out<<digits[x>>4]<<digits[x&15];out<<'"';
    }
    static void frame(std::ostream& out,const wuwa_render_witness::Frame& f){
        out<<"{\"tick\":"<<f.tick<<",\"pawn\":"<<f.pawn<<",\"mesh\":"<<f.mesh<<",\"asset\":"<<f.asset
           <<",\"generation\":"<<f.generation<<",\"mode\":"<<f.mode<<",\"family\":"<<f.asset_family
           <<",\"first_person\":"<<(f.first_person_output?"true":"false")<<",\"root\":";values(out,f.root);
        out<<",\"eye\":";values(out,f.eye);out<<",\"rotation\":";values(out,f.rotation);
        out<<",\"mesh_transform\":";values(out,f.mesh_transform);out<<",\"fov\":";
        if(std::isfinite(f.fov))out<<f.fov;else out<<"null";out<<'}';
    }
public:
    bool due(uint32_t reason,uint64_t now,int family=0)const{
        if(reason!=8&&reason!=9)return false;const auto i=group(family,reason);
        return !counts_[i]||now!=last_tick_[i];
    }
    void record(const Sample& value){
        if(!due(value.reason,value.tick,value.current.asset_family))return;const auto i=group(value.current.asset_family,value.reason);last_tick_[i]=value.tick;
        const auto count=counts_[i];const auto slot=count<16?count:4+(count-4)%12;
        // Keep the first four and latest twelve failures of each class.
        samples_[i][slot]=value;++counts_[i];
    }
    void report(std::ostream& out,bool detailed=true)const{
        uint64_t total{};for(const auto count:counts_)total+=count;
        out<<"{\"capacity\":"<<samples_.size()*samples_.front().size()<<",\"separate_character_history\":true,\"minimum_interval_ms_per_reason\":1,\"captured\":"<<total<<",\"samples\":[";bool comma{};
        for(size_t group=0;detailed&&group<samples_.size();++group)for(size_t i=0;i<(std::min)(counts_[group],uint64_t{16});++i){
            const auto& s=samples_[group][i];if(comma)out<<',';comma=true;
            out<<"{\"tick\":"<<s.tick<<",\"reason\":"<<s.reason<<",\"epoch\":"<<s.epoch<<",\"pipeline\":"<<s.pipeline
               <<",\"vertex_shader\":"<<s.vertex<<",\"pass_proof\":"<<(s.pass_proof?"true":"false")<<",\"profile_confirmed\":"<<(s.profile_confirmed?"true":"false")
               <<",\"native_count\":"<<s.native_count<<",\"matching_models\":"<<s.matching_models<<",\"targets\":"<<s.targets<<",\"depth\":"<<s.depth<<",\"rts\":";values(out,s.rts);
            out<<",\"viewport\":";values(out,s.viewport);
            out<<",\"model_binding\":["<<s.model_reg<<','<<s.model_space<<','<<s.model_resource<<','<<s.model_offset<<','<<s.model_generation<<']'
               <<",\"view_binding\":["<<s.view_reg<<','<<s.view_space<<','<<s.view_resource<<','<<s.view_offset<<','<<s.view_generation<<']'
               <<",\"model_status\":\""<<s.model_status<<"\",\"view_status\":\""<<s.view_status<<'"'
               <<",\"current\":";frame(out,s.current);out<<",\"candidate\":";frame(out,s.candidate);
            out<<",\"model_hex\":";hex(out,s.model);out<<",\"view_hex\":";hex(out,s.view);out<<'}';
        }out<<"]}";
    }
};
}
