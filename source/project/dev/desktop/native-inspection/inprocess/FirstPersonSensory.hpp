#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>

namespace wuwa_fp_sensory {
using Vec=std::array<float,3>;

enum : int32_t { panini=1,autofocus=2,focus_allowed=4,listener_at_eye=8,consumers=panini|autofocus|listener_at_eye };
// Session only toggle; strength is persisted in WuWaCamera.settings.ini.
enum class PaniniState { off, checking, allowed, paused_nr };
inline std::atomic<PaniniState> panini_state{PaniniState::off};
inline bool panini_allowed(){return panini_state.load()==PaniniState::allowed;}

template<class ReadSetting>
inline void check_panini_route(PaniniState previous,bool /*nr_loaded*/,ReadSetting /*read*/){
    if(previous==PaniniState::off)return;
    // Unrestricted so users can test Panini alongside any DLSS 5 NR hook mode.
    const auto next=PaniniState::allowed;
    // F11 may have cancelled the request while the host was queried.
    if(previous!=next)panini_state.compare_exchange_strong(previous,next);
}
struct Frame {
    uint64_t sequence{};
    Vec eye{},rotation{};
    float hfov{},focus_strength{},panini_strength{};
    int32_t flags{};
};
static_assert(sizeof(Frame)==48);

inline bool panini_forward_pixel(float& sx,float& sy,float vw,float vh,float hfov_deg,float d,float s,float screen_fit) noexcept {
    if(!(d>0.0005f)||!(vw>1.0f)||!(vh>1.0f)||!(hfov_deg>10.0f&&hfov_deg<175.0f))return false;
    if(!std::isfinite(sx)||!std::isfinite(sy))return false;
    const float nx=(sx/vw)*2.0f-1.0f;
    const float ny=1.0f-(sy/vh)*2.0f;
    if(std::fabs(nx)>8.0f||std::fabs(ny)>8.0f)return false;
    const float t=std::tan(hfov_deg*0.008726646259971648f);
    if(!(t>0.01f)||!std::isfinite(t))return false;
    const float x=nx*t;
    const float cos_phi=1.0f/std::sqrt(1.0f+x*x);
    const float cos_edge=1.0f/std::sqrt(1.0f+t*t);
    const float s_pt=(d+1.0f)/(d+cos_phi);
    const float s_edge=(d+1.0f)/(d+cos_edge);
    const float raw_x=s_pt*cos_phi;
    const float raw_y=s_pt*((1.0f-s)*cos_phi+s);
    const float edge_x=s_edge*cos_edge;
    const float edge_y=s_edge*((1.0f-s)*cos_edge+s);
    const float edge_min=std::min(edge_x,edge_y);
    if(!(edge_min>0.001f)||!std::isfinite(edge_min))return false;
    const float fit=1.0f+(1.0f/edge_min-1.0f)*std::clamp(screen_fit,0.0f,1.0f);
    const float nx_out=nx*raw_x*fit;
    const float ny_out=ny*raw_y*fit;
    if(!std::isfinite(nx_out)||!std::isfinite(ny_out))return false;
    sx=(nx_out+1.0f)*0.5f*vw;
    sy=(1.0f-ny_out)*0.5f*vh;
    return true;
}

struct PaniniProjectionParams {
    bool active{};
    float d{},s{},screen_fit{1.0f},hfov_deg{},vw{},vh{};
};

class PaniniProjectionState {
    std::atomic<uint64_t> seq_{0};
    PaniniProjectionParams params_{};
    std::atomic<uint64_t> rewrites_{0};
    std::mutex write_mutex_;
public:
    void publish(float d,float s,float screen_fit,float hfov_deg,float vw,float vh){
        const bool ok=d>0.0005f&&vw>1.0f&&vh>1.0f&&hfov_deg>10.0f&&hfov_deg<175.0f&&
            std::isfinite(d)&&std::isfinite(s)&&std::isfinite(screen_fit)&&std::isfinite(hfov_deg);
        std::scoped_lock lock(write_mutex_);
        const auto cur=seq_.load(std::memory_order_relaxed);
        seq_.store(cur+1,std::memory_order_release);
        if(ok)params_={true,d,s,screen_fit,hfov_deg,vw,vh};
        else params_={};
        seq_.store(cur+2,std::memory_order_release);
    }
    void clear(){
        std::scoped_lock lock(write_mutex_);
        const auto cur=seq_.load(std::memory_order_relaxed);
        seq_.store(cur+1,std::memory_order_release);
        params_={};
        seq_.store(cur+2,std::memory_order_release);
    }
    bool snapshot(PaniniProjectionParams& out) const noexcept {
        for(int tries=0;tries<4;++tries){
            const auto a=seq_.load(std::memory_order_acquire);
            if(a&1u)continue;
            const auto copy=params_;
            std::atomic_thread_fence(std::memory_order_acquire);
            if(seq_.load(std::memory_order_relaxed)==a){out=copy;return copy.active;}
        }
        return false;
    }
    bool apply(float& sx,float& sy) noexcept {
        PaniniProjectionParams p{};
        if(!snapshot(p))return false;
        if(!panini_forward_pixel(sx,sy,p.vw,p.vh,p.hfov_deg,p.d,p.s,p.screen_fit))return false;
        rewrites_.fetch_add(1,std::memory_order_relaxed);
        return true;
    }
    uint64_t rewrites() const noexcept {return rewrites_.load(std::memory_order_relaxed);}
};
inline PaniniProjectionState panini_proj;

// The game thread consumes only a successfully written main view belonging to its pawn and controller.
class Mailbox {
    std::mutex mutex_;
    Frame frame_{};
    uintptr_t pawn_{},controller_{};
    uint64_t tick_{},generation_{},sequence_{};
    void* owner_{};
    bool (*permitted_)(void*,uint64_t,uint64_t){};
public:
    std::atomic<bool> attached{true},managed_owned{};
    void publish(Frame frame,uintptr_t pawn,uintptr_t controller,uint64_t tick,uint64_t generation,
        void* owner,bool (*permitted)(void*,uint64_t,uint64_t)){
        std::scoped_lock lock(mutex_);
        frame.sequence=++sequence_;frame_=frame;pawn_=pawn;controller_=controller;
        tick_=tick;generation_=generation;owner_=owner;permitted_=permitted;
    }
    void clear(){std::scoped_lock lock(mutex_);frame_={};}
    bool current(uint64_t now){
        std::scoped_lock lock(mutex_);return (frame_.flags&consumers)&&valid(now);
    }
    int read(uintptr_t pawn,uintptr_t controller,uint64_t now,Frame& frame){
        std::scoped_lock lock(mutex_);
        if(!(frame_.flags&consumers)||!valid(now))return -1;
        if(pawn!=pawn_||controller!=controller_)return 0;
        frame=frame_;return 1;
    }
private:
    bool valid(uint64_t now)const{
        return attached&&now>=tick_&&now-tick_<=125&&permitted_(owner_,now,generation_);
    }
};
inline Mailbox mailbox;
}
