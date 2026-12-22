#pragma once
#include <Windows.h>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <stdexcept>

namespace wuwa_action_signals {
struct Sample {
    int32_t status{},performance{},performance_index{},skill{},position{},move{},direction{},state_skill{},state_stand{};
    float forward{},right{},look_yaw{},look_pitch{};
    int32_t errors{};
    int32_t vehicle_type{},motor_sub_state{-1},dynamic_flags{},soar_up_down{1};
    float vehicle_speed{},vehicle_turn_rate{},soar_turn_angle{};
};
static_assert(sizeof(Sample)==84&&alignof(Sample)==4&&offsetof(Sample,forward)==36&&offsetof(Sample,vehicle_type)==56);
inline bool air_dodge(const Sample& sample){
    constexpr int air_position=2,dodge_move=8;
    return sample.status==1&&sample.position==air_position&&sample.move==dodge_move&&sample.vehicle_type==0;
}
class Observer {
#ifdef WUWA_SIDE_FIXTURE
    friend struct Fixture;
    FARPROC (*fixture_api_)(const char*){};
#endif
    mutable std::mutex mutex_;
    HMODULE runtime_{};void* method_{};
    Sample sample_;uintptr_t pawn_{},controller_{};uint64_t tick_{},poll_tick_{};
    bool prepared_{};std::atomic<bool> failed_{};
    template<class R,class... A>R mono(const char* name,A... args){
        const auto function=reinterpret_cast<R(__cdecl*)(A...)>(
#ifdef WUWA_SIDE_FIXTURE
            fixture_api_?fixture_api_(name):
#endif
            GetProcAddress(runtime_,name));
        if(!function)throw std::runtime_error("Action observer Mono API missing");return function(args...);
    }
public:
    void prepare(HMODULE runtime,void* view_image){
        if(prepared_||failed_)return;
        runtime_=runtime;
        try{
            // Reuse the verified view image; do not enter the runtime loader again.
            auto* klass=view_image?mono<void*>("mono_class_from_name",view_image,"WuWaCamera","FirstPersonActionSignals"):nullptr;
            method_=klass?mono<void*>("mono_class_get_method_from_name",klass,"Poll",2):nullptr;
            if(!method_)throw std::runtime_error("Action observer Poll missing");prepared_=true;
        }catch(...){failed_=true;}
    }
    void poll(uintptr_t pawn,uintptr_t controller,uint64_t now){
        if(!prepared_||failed_||(poll_tick_&&now>=poll_tick_&&now-poll_tick_<8))return;
        poll_tick_=now;
        try{
            void* args[]{&pawn,&controller};void* exception{};
            auto* boxed=mono<void*>("mono_runtime_invoke",method_,static_cast<void*>(nullptr),args,&exception);
            if(exception||!boxed)throw std::runtime_error("Action observer invocation failed");
            auto* bytes=mono<void*>("mono_object_unbox",boxed);if(!bytes)throw std::runtime_error("Action observer result missing");
            Sample value;std::memcpy(&value,bytes,sizeof(value));
            std::scoped_lock lock(mutex_);sample_=value;pawn_=pawn;controller_=controller;tick_=now;
        }catch(...){failed_=true;}
    }
    Sample read(uintptr_t pawn,uintptr_t controller,uint64_t now)const{
        std::scoped_lock lock(mutex_);
        if(failed_){Sample failed;failed.status=-2;return failed;}
        if(pawn!=pawn_||controller!=controller_||now<tick_||now-tick_>100)return {};
        return sample_;
    }
};
inline Observer observer;
}
