#pragma once
#include "NativeProjectionPolicy.hpp"
#include <mutex>
#include <ostream>

namespace wuwa_dispatch {
struct Entry {
    uintptr_t site{};
    int32_t pass{},index{};
    wuwa_projection::Role role{};
    wuwa_projection::Stack stack{};
    uint64_t count{};
};
class Audit {
    std::mutex mutex_;
    std::array<Entry,24> entries_{};
    std::array<uint64_t,5> roles_{};
    size_t used_{};
    uint64_t dropped_{};
public:
    void record(uintptr_t site,int32_t pass,int32_t index,wuwa_projection::Role role,const wuwa_projection::Stack& stack){
        std::scoped_lock lock(mutex_);++roles_[static_cast<size_t>(role)];
        for(size_t i=0;i<used_;++i){auto& entry=entries_[i];
            if(entry.site==site&&entry.pass==pass&&entry.index==index&&entry.role==role){++entry.count;return;}}
        if(used_==entries_.size()){++dropped_;return;}
        entries_[used_++]={site,pass,index,role,stack,1};
    }
    void report(std::ostream& file){
        std::scoped_lock lock(mutex_);
        file<<"\"dispatch_role_counts\":[";
        for(size_t i=0;i<roles_.size();++i){if(i)file<<',';file<<roles_[i];}
        file<<"],\"dispatch_role_names\":[\"blocked\",\"begin_main\",\"scene\",\"supporting\",\"cached_query\"],\"dispatch_extra_sites\":"<<dropped_
            <<",\"dispatch_sites\":[";
        for(size_t i=0;i<used_;++i){if(i)file<<',';const auto& entry=entries_[i];
            file<<"{\"site\":"<<entry.site<<",\"pass\":"<<entry.pass<<",\"index\":"<<entry.index
                <<",\"role\":"<<static_cast<unsigned>(entry.role)<<",\"count\":"<<entry.count<<",\"first_stack\":[";
            for(size_t j=0;j<entry.stack.size();++j){if(j)file<<',';file<<entry.stack[j];}file<<"]}";}
        file<<"],";
    }
};
}
