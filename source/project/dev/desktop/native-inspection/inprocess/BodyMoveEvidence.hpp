#pragma once
#include "BodyWriterEvidence.hpp"
#include "MovingBodyTurn.hpp"
#include <array>
#include <mutex>
#include <ostream>
#include <set>

namespace wuwa_body_move {
using Native=bool(__fastcall*)(uintptr_t,const float*,const float*,bool,uintptr_t,uint32_t,uint8_t);
inline constexpr uintptr_t cn_rva=0x4fccaa0;
inline constexpr std::array<unsigned char,13> entry{0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57};
struct Event {
    long long begin{},end{};uint64_t generation{},tick{};DWORD thread{};
    uintptr_t root{},caller{};std::array<uintptr_t,12> stack{};
    std::array<float,4> before{},requested{},after{};
    std::array<float,4> submitted{};bool adjusted{};
    std::array<float,3> delta{},control{},velocity{};
    uint32_t flags{};uint16_t mode{};bool result{},after_read{};
};
class Observer {
    using Reader=wuwa_anchor::Reader;
    Reader reader_;mutable std::mutex mutex_;std::atomic<uintptr_t> selected_root_{};
    wuwa_body_evidence::Target target_;uint64_t published_{};
    std::array<Event,1024> ring_{};uint64_t total_{},drained_{},lost_{};
    template<class T>bool read(uintptr_t at,T& value)const{return reader_(at,&value,sizeof(value));}
public:
    explicit Observer(Reader reader=&wuwa_anchor::copy):reader_(reader){}
    void publish(wuwa_body_evidence::Target target){
        std::scoped_lock lock(mutex_);target_=target;published_=GetTickCount64();selected_root_.store(target.root);
    }
    bool begin(uintptr_t root,const float* delta,const float* rotation,uintptr_t caller,Event& event){
        if(root!=selected_root_.load())return false;
        wuwa_body_evidence::Target target;uint64_t published{};
        {std::scoped_lock lock(mutex_);target=target_;published=published_;}
        const auto now=GetTickCount64();
        if(!target||root!=target.root||now<published||now-published>100)return false;
        uintptr_t type{},owned{},possessed{},updated{};
        if(!read(root,type)||type!=target.root_type||!read(target.pawn+0x1a0,owned)||owned!=root||
           !read(target.controller+0x2e8,possessed)||possessed!=target.pawn||
           !read(target.movement+0xc0,updated)||updated!=root)return false;
        event.root=root;event.tick=now;event.generation=target.generation;
        event.thread=GetCurrentThreadId();event.caller=caller;
        if(!read(root+0x1e0,event.before)||!read(reinterpret_cast<uintptr_t>(rotation),event.requested)||
           !read(reinterpret_cast<uintptr_t>(delta),event.delta)||!read(target.controller+0x320,event.control)||
           !read(target.movement+wuwa_moving_body::velocity_offset(),event.velocity)||!read(target.movement+0x188,event.mode)||
           !read(target.pawn+0x2b8,event.flags))return false;
        event.submitted=event.requested;
        void* frames[24]{};const auto count=CaptureStackBackTrace(0,24,frames,nullptr);size_t saved{};
        for(USHORT i=0;i<count&&saved<event.stack.size();++i){
            const auto address=reinterpret_cast<uintptr_t>(frames[i]);
            if(address>=target.base&&address-target.base<wuwa_client::image_size())event.stack[saved++]=address-target.base;
        }
        LARGE_INTEGER clock{};QueryPerformanceCounter(&clock);event.begin=clock.QuadPart;return true;
    }
    void end(Event event,bool result){
        LARGE_INTEGER clock{};QueryPerformanceCounter(&clock);event.end=clock.QuadPart;
        event.result=result;event.after_read=read(event.root+0x1e0,event.after);
        std::scoped_lock lock(mutex_);ring_[total_%ring_.size()]=event;++total_;
    }
    uint64_t drain(std::ostream& out,std::set<uintptr_t>& callers){
        if(!out)return 0;
        // Keep the bounded snapshot off the game thread and release the lock before storage I/O.
        std::vector<Event> rows;rows.reserve(ring_.size());
        {
            std::scoped_lock lock(mutex_);
            const auto oldest=total_>ring_.size()?total_-ring_.size():0;
            if(drained_<oldest){lost_+=oldest-drained_;drained_=oldest;}
            for(;drained_<total_;++drained_)rows.push_back(ring_[drained_%ring_.size()]);
        }
        for(const auto& event:rows){
            out<<event.tick<<','<<event.begin<<','<<event.end<<','<<event.thread<<','<<event.generation
               <<','<<event.root<<','<<event.caller<<','<<event.flags<<','<<event.mode<<','<<event.result<<','<<event.after_read;
            for(const auto& values:{event.before,event.requested,event.after})for(auto value:values)out<<','<<value;
            for(const auto& values:{event.delta,event.control,event.velocity})for(auto value:values)out<<','<<value;
            for(const auto frame:event.stack){out<<','<<frame;if(frame&&callers.size()<64)callers.insert(frame);}
            for(const auto value:event.submitted)out<<','<<value;out<<','<<event.adjusted;
            out<<'\n';
        }
        return rows.size();
    }
    void report(std::ostream& out)const{
        std::scoped_lock lock(mutex_);out<<"{\"read_only_arguments\":true,\"events\":"<<total_<<",\"lost\":"<<lost_<<'}';
    }
};

class CodeCapture {
    std::set<uintptr_t> attempted_;size_t bytes_{};
public:
    void poll(const std::filesystem::path& output,uintptr_t base,const std::set<uintptr_t>& callers){
        if(attempted_.size()>=64||bytes_>=0x100000)return;
        const auto folder=output/"body-move-code";std::error_code error;
        std::filesystem::create_directory(folder,error);if(error)return;
        for(const auto site:callers){
            if(!site||site>=wuwa_client::image_size()||attempted_.size()>=64||bytes_>=0x100000)continue;
            DWORD64 image{};const auto* function=RtlLookupFunctionEntry(base+site-1,&image,nullptr);
            if(!function||image!=base||function->BeginAddress>=function->EndAddress||
               function->EndAddress>wuwa_client::image_size())continue;
            const auto start=static_cast<uintptr_t>(function->BeginAddress);
            if(attempted_.contains(start))continue;attempted_.insert(start);
            const auto size=static_cast<size_t>(function->EndAddress-function->BeginAddress);
            if(size>0x10000||size>0x100000-bytes_)continue;
            std::vector<unsigned char> bytes(size);bool read=true;
            for(size_t at=0;at<size;){
                const auto count=(std::min)(size-at,size_t{0x1000}-((base+start+at)&0xfff));
                if(!wuwa_anchor::copy_range(base+start+at,bytes.data()+at,count)){read=false;break;}at+=count;
            }
            if(!read)continue;
            std::ofstream file(folder/(std::to_string(start)+".bin"),std::ios::binary|std::ios::trunc);
            file.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
            if(!file)continue;bytes_+=size;
            std::ofstream manifest(folder/"manifest.jsonl",std::ios::binary|std::ios::app);
            manifest<<"{\"begin\":"<<start<<",\"end\":"<<function->EndAddress<<",\"unwind\":"<<function->UnwindData
                    <<",\"source_site\":"<<site<<",\"selection\":\"module_stack_or_verified_call_target\""
                    <<",\"module_base\":"<<base<<",\"read_only\":true}\n";
        }
    }
};
}
