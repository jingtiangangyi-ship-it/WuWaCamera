#pragma once
#include "CameraCollision.hpp"
#include <mutex>
#include <ostream>
namespace wuwa_shoulder_trace {
class Trace {
    struct Entry{uint64_t tick{},actor{},generation{};float pitch{},fraction{};unsigned status{};wuwa_collision::Vec root{},stock{},origin{},target{},final{};};
    mutable std::mutex mutex_;std::array<Entry,32> entries_{};uint64_t frames_{},events_{},fallbacks_{},overlaps_{};unsigned previous_{};
    struct Rendered {uint64_t tick{},actor{},generation{};bool combat{},vehicle{},fallback{};float requested_distance{},requested_fov{},distance{},fov{};wuwa_collision::Vec pivot{},candidate{},final{},root{},stock{};};
    std::array<Rendered,24> rendered_{};uint64_t rendered_count_{};
    std::array<Rendered,12> vehicle_rendered_{};uint64_t vehicle_count_{};
public:
    void committed(uint64_t tick,uint64_t actor,uint64_t generation,bool combat,bool vehicle,bool fallback,float requested_distance,float requested_fov,const wuwa_collision::Vec& pivot,const wuwa_collision::Vec& candidate,const wuwa_collision::Vec& final,float fov,const wuwa_collision::Vec& root,const wuwa_collision::Vec& stock){
        std::scoped_lock lock(mutex_);
        if(vehicle&&(!vehicle_count_||tick<vehicle_rendered_[(vehicle_count_-1)%vehicle_rendered_.size()].tick||tick-vehicle_rendered_[(vehicle_count_-1)%vehicle_rendered_.size()].tick>=1000||actor!=vehicle_rendered_[(vehicle_count_-1)%vehicle_rendered_.size()].actor))
            vehicle_rendered_[vehicle_count_++%vehicle_rendered_.size()]={tick,actor,generation,combat,vehicle,fallback,requested_distance,requested_fov,wuwa_collision::distance(pivot,final),fov,pivot,candidate,final,root,stock};
        if(rendered_count_){const auto& old=rendered_[(rendered_count_-1)%rendered_.size()];if(tick>=old.tick&&tick-old.tick<1000&&actor==old.actor&&generation==old.generation&&combat==old.combat&&vehicle==old.vehicle&&fallback==old.fallback)return;}
        rendered_[rendered_count_++%rendered_.size()]={tick,actor,generation,combat,vehicle,fallback,requested_distance,requested_fov,wuwa_collision::distance(pivot,final),fov,pivot,candidate,final,root,stock};
    }
    void record(uint64_t tick,float pitch,const wuwa_collision::Vec& root,const wuwa_collision::Vec& stock,const wuwa_collision::Request& request,const wuwa_collision::Result& result){
        std::scoped_lock lock(mutex_);++frames_;fallbacks_+=!result.custom;overlaps_+=result.status==wuwa_collision::Status::stock_initial_overlap;
        const auto status=static_cast<unsigned>(result.status);
        if(status||previous_)entries_[events_++%entries_.size()]={tick,request.actor,request.generation,pitch,result.fraction,status,root,stock,request.stock,request.target,result.custom?result.position:stock};
        previous_=status;
    }
    void report(std::ostream& out)const{
        std::scoped_lock lock(mutex_);out<<"{\"stage\":\"AFTER_WORLD_SWEEP_BEFORE_TRANSITION\",\"frames\":"<<frames_<<",\"fallbacks\":"<<fallbacks_<<",\"initial_overlaps\":"<<overlaps_<<",\"events\":"<<events_<<",\"samples\":[";
        const auto count=std::min<uint64_t>(events_,entries_.size());
        for(uint64_t i=0;i<count;++i){if(i)out<<',';const auto& e=entries_[(events_-count+i)%entries_.size()];
            out<<"{\"tick\":"<<e.tick<<",\"actor\":"<<e.actor<<",\"generation\":"<<e.generation<<",\"pitch\":"<<e.pitch<<",\"fraction\":"<<e.fraction<<",\"status\":"<<e.status;
            const auto point=[&](const char* name,const auto& p){out<<",\""<<name<<"\":["<<p[0]<<','<<p[1]<<','<<p[2]<<']';};
            point("root",e.root);point("stock",e.stock);point("origin",e.origin);point("target",e.target);point("final",e.final);out<<'}';
        }out<<"],\"rendered_samples\":[";
        const auto rendered_count=std::min<uint64_t>(rendered_count_,rendered_.size());
        for(uint64_t i=0;i<rendered_count;++i){if(i)out<<',';const auto& e=rendered_[(rendered_count_-rendered_count+i)%rendered_.size()];
            out<<"{\"tick\":"<<e.tick<<",\"actor\":"<<e.actor<<",\"generation\":"<<e.generation<<",\"combat\":"<<(e.combat?"true":"false")<<",\"vehicle\":"<<(e.vehicle?"true":"false")<<",\"fallback\":"<<(e.fallback?"true":"false")
               <<",\"requested_distance\":"<<e.requested_distance<<",\"requested_fov\":"<<e.requested_fov<<",\"rendered_distance\":"<<e.distance<<",\"rendered_fov\":"<<e.fov;
            const auto point=[&](const char* label,const auto& p){out<<",\""<<label<<"\":["<<p[0]<<','<<p[1]<<','<<p[2]<<']';};point("pivot",e.pivot);point("candidate",e.candidate);point("final",e.final);out<<'}';
        }out<<"],\"vehicle_samples\":[";
        const auto vehicle_count=std::min<uint64_t>(vehicle_count_,vehicle_rendered_.size());
        for(uint64_t i=0;i<vehicle_count;++i){if(i)out<<',';const auto& e=vehicle_rendered_[(vehicle_count_-vehicle_count+i)%vehicle_rendered_.size()];
            out<<"{\"tick\":"<<e.tick<<",\"actor\":"<<e.actor<<",\"generation\":"<<e.generation<<",\"fallback\":"<<(e.fallback?"true":"false")<<",\"requested_distance\":"<<e.requested_distance<<",\"requested_fov\":"<<e.requested_fov<<",\"rendered_fov\":"<<e.fov;
            const auto point=[&](const char* label,const auto& p){out<<",\""<<label<<"\":["<<p[0]<<','<<p[1]<<','<<p[2]<<']';};point("root",e.root);point("stock",e.stock);point("pivot",e.pivot);point("candidate",e.candidate);point("final",e.final);out<<'}';
        }out<<"]}";
    }
};
}
