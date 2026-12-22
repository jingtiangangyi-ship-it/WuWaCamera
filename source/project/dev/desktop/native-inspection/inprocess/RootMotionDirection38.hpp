#pragma once
#include "BodyWriterEvidence.hpp"
#include <safetyhook.hpp>
#include <array>
#include <cmath>
#include <mutex>

namespace wuwa_root_direction {
// Native FTransform is three aligned float4 values in this verified client.
using Transform=std::array<float,12>;
inline bool redirect(Transform& value,float x,float y){
    const auto length=std::hypot(value[4],value[5]),input=std::hypot(x,y);
    if(!std::isfinite(length)||!std::isfinite(input)||input<0.0001f||length<0.0001f)return false;
    const auto nx=x/input*length,ny=y/input*length;
    if(std::hypot(nx-value[4],ny-value[5])<=length*0.0001f)return false;
    value[4]=nx;value[5]=ny;return true;
}
class Control {
public:
    struct Context {
        wuwa_body_evidence::Target target;
        uint64_t epoch{},action{},tick{};
        DWORD thread{};
        float x{},y{};
        bool valid{};
    };
    using Scope=bool(*)(const Context&);
    using Native=float*(__fastcall*)(uintptr_t,float*,const float*,float);
private:
    mutable std::mutex mutex_;
    Context source_,armed_;
    Scope scope_{};
    safetyhook::InlineHook hook_;
    Native original_{};
    bool ready_{},failed_{};
    const char* install_stage_{"NOT_ATTEMPTED"};
    uint64_t arms_{},calls_{},corrected_{},denied_{};
    struct Event {uint64_t tick{};float before_x{},before_y{},after_x{},after_y{},z{};};
    std::array<Event,16> events_{};
    inline static Control* instance_{};
    static float* __fastcall callback(uintptr_t movement,float* output,const float* local,float delta){
        auto* self=instance_;
        auto* result=self->original_(movement,output,local,delta);
        const auto saved=GetLastError();
        try{self->adjust(movement,result,delta);}
        catch(...){std::scoped_lock lock(self->mutex_);self->failed_=true;self->armed_={};self->install_stage_="RUNTIME_FAILURE";}
        SetLastError(saved);return result;
    }
public:
#ifdef WUWA_ROOT_DIRECTION_TESTS
    void fixture(Native native,Scope scope){original_=native;scope_=scope;instance_=this;ready_=true;}
    static float* fixture_convert(uintptr_t movement,float* output,const float* local,float delta){return callback(movement,output,local,delta);}
#endif
    void clear(){std::scoped_lock lock(mutex_);source_={};armed_={};}
    void disarm(){std::scoped_lock lock(mutex_);armed_={};}
    void observe(const wuwa_body_evidence::Target& target,uint64_t epoch,uint64_t action,uint64_t now,
                 float forward,float right,float x,float y){
        std::scoped_lock lock(mutex_);
        if(source_.target!=target||source_.epoch!=epoch||source_.action!=action)source_={};
        const bool pressed=std::hypot(forward,right)>0.0001f;
        if(pressed){
            source_={target,epoch,action,now,GetCurrentThreadId(),x,y,
                std::isfinite(x)&&std::isfinite(y)&&std::hypot(x,y)>0.0001f};
        }else if(source_.valid)source_.tick=now;
    }
    bool arm(uintptr_t pawn,int state){
        std::scoped_lock lock(mutex_);armed_={};const auto now=GetTickCount64();
        const bool moving=state==2||state==3||state==4||state==5;
        if(!moving){source_={};return false;}
        if(!ready_||failed_||!source_.valid||source_.target.pawn!=pawn||source_.thread!=GetCurrentThreadId()||
           now<source_.tick||now-source_.tick>50)return false;
        armed_=source_;armed_.tick=now;++arms_;return true;
    }
    bool install(uintptr_t base,Scope scope){
        std::scoped_lock lock(mutex_);
        if(ready_||failed_)return ready_;
        install_stage_="CLIENT_IDENTITY_CHECK";
        if(!wuwa_client::update38()){install_stage_="UNSUPPORTED_CLIENT";return false;}
        if(base!=0x140000000ULL){install_stage_="UNSUPPORTED_BASE";return false;}
        constexpr std::array<unsigned char,13> entry{0x48,0x8b,0xc4,0x55,0x53,0x56,0x57,0x41,0x56,0x48,0x8d,0x68,0x98};
        std::array<unsigned char,entry.size()> actual{};
        uintptr_t rva=0x4c49fa0;
        if(wuwa_client::selected.load()==wuwa_client::Build::portable){
            const auto it=wuwa_client::portable_addresses.find(0x4c49fa0);
            if(it!=wuwa_client::portable_addresses.end())rva=it->second;
        }
        const auto address=base+rva;
        if(!wuwa_anchor::copy_range(address,actual.data(),actual.size())||actual!=entry){failed_=true;install_stage_="ENTRY_MISMATCH";return false;}
        scope_=scope;instance_=this;
        hook_=safetyhook::create_inline(reinterpret_cast<void*>(address),&callback,safetyhook::InlineHook::StartDisabled);
        if(!hook_){failed_=true;install_stage_="HOOK_CREATE_FAILED";return false;}
        original_=hook_.original<Native>();ready_=static_cast<bool>(hook_.enable());failed_=!ready_;
        install_stage_=ready_?"READY":"HOOK_ENABLE_FAILED";return ready_;
    }
    void adjust(uintptr_t movement,float* output,float delta){
        Context context;Scope scope{};
        {std::scoped_lock lock(mutex_);++calls_;context=armed_;scope=scope_;}
        const auto now=GetTickCount64();
        if(!context.valid||movement!=context.target.movement||GetCurrentThreadId()!=context.thread||
           now<context.tick||now-context.tick>50||!std::isfinite(delta)||delta<=0||!output||!scope||!scope(context)){
            std::scoped_lock lock(mutex_);++denied_;return;
        }
        Transform value;std::memcpy(value.data(),output,sizeof(value));
        const auto x=value[4],y=value[5];
        if(!redirect(value,context.x,context.y))return;
        // Change the converted delta before movement/collision consumes it; keep Z, rotation and scale intact.
        output[4]=value[4];output[5]=value[5];
        std::scoped_lock lock(mutex_);events_[corrected_%events_.size()]={now,x,y,value[4],value[5],value[6]};++corrected_;
    }
    void report(std::ostream& out)const{
        std::scoped_lock lock(mutex_);
        out<<"{\"ready\":"<<ready_<<",\"failed\":"<<failed_<<",\"stage\":\""<<install_stage_<<"\",\"arms\":"<<arms_<<",\"calls\":"<<calls_
           <<",\"corrected\":"<<corrected_<<",\"denied\":"<<denied_
           <<",\"root_mode_written\":false,\"vertical_written\":false,\"events\":[";
        const auto count=(std::min)(corrected_,static_cast<uint64_t>(events_.size()));
        for(uint64_t i=0;i<count;++i){if(i)out<<',';const auto& e=events_[(corrected_-count+i)%events_.size()];
            out<<'['<<e.tick<<','<<e.before_x<<','<<e.before_y<<','<<e.after_x<<','<<e.after_y<<','<<e.z<<']';}
        out<<"]}";
    }
};
inline Control control;
}
