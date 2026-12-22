#pragma once
#include "ActorHeading.hpp"
#include "NativeTickBodyFollowProfile.hpp"
#include "MovingBodyTurn.hpp"
#include "BodyRequestPolicy.hpp"
#include "BodyWriterEvidence.hpp"
#include "NativeGameplayGuard.hpp"
#include <intrin.h>
#include <mutex>
#include <limits>
#include <ostream>

namespace wuwa_tick_body {
using Reader=wuwa_anchor::Reader;
using Rotation=std::array<float,3>;
using Native=void(__fastcall*)(uintptr_t,float*,float);
using NativePhysics=void(__fastcall*)(uintptr_t,float);
using Writer=bool(*)(uintptr_t,const void*,const void*,size_t);
inline thread_local bool in_rotation{};
inline bool compare_write(uintptr_t address,const void* expected,const void* desired,size_t count)noexcept{
    MEMORY_BASIC_INFORMATION page{};
    if((count!=1&&count!=4)||(count==4&&address%4)||!VirtualQuery(reinterpret_cast<void*>(address),&page,sizeof(page))||
       page.State!=MEM_COMMIT||(page.Protect&PAGE_GUARD))return false;
    const auto protection=page.Protect&255;
    if(protection!=PAGE_READWRITE&&protection!=PAGE_WRITECOPY&&protection!=PAGE_EXECUTE_READWRITE&&protection!=PAGE_EXECUTE_WRITECOPY)return false;
    const auto offset=address-reinterpret_cast<uintptr_t>(page.BaseAddress);
    if(offset>=page.RegionSize||count>page.RegionSize-offset)return false;
    __try{
        if(count==1)return _InterlockedCompareExchange8(reinterpret_cast<volatile char*>(address),
            *static_cast<const char*>(desired),*static_cast<const char*>(expected))==*static_cast<const char*>(expected);
        long e{},d{};std::memcpy(&e,expected,4);std::memcpy(&d,desired,4);
        return InterlockedCompareExchange(reinterpret_cast<volatile long*>(address),d,e)==e;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
class Controller {
    struct Identity {
        uintptr_t pawn{},root{},controller{},movement{},pawn_type{},pawn_class{},controller_type{},controller_class{},movement_type{},movement_class{};
        bool operator==(const Identity&)const=default;
    };
    struct Target {uintptr_t player{},base{};wuwa_anchor::Snapshot anchor;uint64_t tick{},generation{};float yaw{};DWORD owner{};bool valid{};} target_;
    Reader reader_;Writer writer_;mutable std::recursive_mutex mutex_;
    const Profile* profile_{};uintptr_t verified_base_{};Identity held_{};uint32_t pawn_before_{};
    bool active_{},pawn_owned_{},faulted_{},hook_ready_{},requested_{},tracking_{};
    uint64_t publications_{},callbacks_{},native_calls_{},changes_{},conflicts_{},restores_{},restore_skipped_{},expired_{},readback_failures_{},rotation_overrides_{};
    float last_before_{},last_after_{},last_target_{},last_step_{},last_control_{};
    uint64_t restore_retries_{},scope_rejections_{},stale_generations_{},engine_handoffs_{};int last_mode_{};
    uint64_t preference_revision_{};bool preference_seen_{};
    wuwa_moving_body::Intent turn_intent_;
    uint64_t idle_frames_{},steady_camera_frames_{},movement_unreadable_{};
    uint64_t action_passthroughs_{},action_return_turns_{},continuous_turn_corrections_{};
    uint64_t native_action_handoffs_{};
    bool action_pending_{};
    bool engine_requests_{};
    wuwa_body_request::Policy request_policy_;
    uint64_t request_handoffs_{},request_rebases_{},request_passthroughs_{};
    struct RequestEvent {
        uint64_t tick{},generation{};long long begin{},end{};DWORD thread{};
        uintptr_t pawn{},root{};uint32_t flags{};
        float incoming{},control{},before{},target{},after{std::numeric_limits<float>::quiet_NaN()},vx{},vy{};
        uint16_t movement_mode{};uint8_t movement_flags{};
        bool applied{};const char* reason{};
    };
    std::array<RequestEvent,256> request_events_{};
    uint64_t request_events_total_{},request_events_dumped_{},request_events_lost_{};
    void request_event(RequestEvent event){
        LARGE_INTEGER clock{};QueryPerformanceCounter(&clock);event.end=clock.QuadPart;
        event.reason=reason_;request_events_[request_events_total_%request_events_.size()]=event;
        ++request_events_total_;
    }
    Identity reverse_owner_{};uint8_t reverse_before_{},reverse_mask_{};
    bool reverse_latched_{};float reverse_yaw_{};
    float reverse_motion_yaw_{};
    uintptr_t physics_address_{};
    uint64_t physics_calls_{},physics_suppressed_{};
    std::array<uint64_t,8> physics_rejected_{};
    DWORD physics_thread_{},physics_target_thread_{};
    Identity reverse_latch_owner_{};
    uint64_t reverse_stop_corrections_{};
    uint64_t reverse_stop_frames_{};uint32_t reverse_entry_pawn_flags_{},reverse_stop_pawn_flags_{};
    float reverse_stop_input_yaw_{},reverse_stop_before_yaw_{};
    uint64_t reverse_frames_{},reverse_writes_{},reverse_restores_{},reverse_idle_frames_{};
    float last_speed_{},last_camera_delta_{};
    const char* reason_{"DISABLED"};
    template<class T>bool get(uintptr_t object,size_t offset,T& value)const{return wuwa_anchor::field(reader_,object,offset,value);}
    bool hex(uintptr_t address,const char* text)const{
        auto nibble=[](char c){return c<='9'?c-'0':c-'a'+10;};const auto size=std::strlen(text)/2;
        for(size_t at=0;at<size;){std::array<unsigned char,32> bytes{};const auto n=(std::min)(bytes.size(),size-at);
            if(!reader_(address+at,bytes.data(),n))return false;
            for(size_t i=0;i<n;++i)if(bytes[i]!=static_cast<unsigned char>((nibble(text[(at+i)*2])<<4)|nibble(text[(at+i)*2+1])))return false;
            at+=n;}
        return true;
    }
    bool identity(const wuwa_anchor::Snapshot& a,uintptr_t base,Identity& i,bool possessed)const{
        uintptr_t root{},controller{},pawn{},updated{},face{},getter{};
        i.pawn=a.pawn;i.root=a.root;i.controller=a.controller;
        return profile_&&a.actor_readable&&wuwa_anchor::object_pointer(a.pawn)&&wuwa_anchor::object_pointer(a.root)&&wuwa_anchor::object_pointer(a.controller)&&
            get(a.pawn,0,i.pawn_type)&&i.pawn_type==base+profile_->pawn_type_rva&&get(a.pawn,0x10,i.pawn_class)&&wuwa_anchor::object_pointer(i.pawn_class)&&
            get(i.pawn_type,0x800,face)&&face==base+profile_->face_rva&&get(a.pawn,0x1a0,root)&&root==a.root&&
            get(a.pawn,0x2e8,controller)&&controller==a.controller&&get(a.controller,0,i.controller_type)&&
            get(a.controller,0x10,i.controller_class)&&wuwa_anchor::object_pointer(i.controller_class)&&
            get(i.controller_type,0x780,getter)&&getter==base+profile_->control_getter_rva&&
            (!possessed||(get(a.controller,0x2e8,pawn)&&pawn==a.pawn))&&
            get(a.pawn,0x318,i.movement)&&wuwa_anchor::object_pointer(i.movement)&&
            get(i.movement,0,i.movement_type)&&i.movement_type==base+profile_->movement_type_rva&&
            get(i.movement,0x10,i.movement_class)&&wuwa_anchor::object_pointer(i.movement_class)&&
            get(i.movement,0xc0,updated)&&updated==a.root;
    }
    template<class T>bool exchange(uintptr_t address,T from,T to){
        if(from==to)return true;
        if(!writer_(address,&from,&to,sizeof(T))){++conflicts_;return false;}++changes_;return true;
    }
    bool release_reverse_locked(){
        reverse_latched_=false;reverse_latch_owner_={};
        if(!reverse_mask_)return true;
        uintptr_t type{},klass{},updated{};uint8_t flags{};
        if(!get(reverse_owner_.movement,0,type)||!get(reverse_owner_.movement,0x10,klass)||
           !get(reverse_owner_.movement,0xc0,updated)||!get(reverse_owner_.movement,0x2c0,flags)){
            ++restore_retries_;faulted_=true;return false;
        }
        if(type!=reverse_owner_.movement_type||klass!=reverse_owner_.movement_class||updated!=reverse_owner_.root){
            ++restore_skipped_;reverse_mask_=0;reverse_owner_={};faulted_=true;return false;
        }
        const auto restored=static_cast<uint8_t>((flags&~reverse_mask_)|(reverse_before_&reverse_mask_));
        if(flags!=restored){
            if(!exchange(reverse_owner_.movement+0x2c0,flags,restored)){++restore_retries_;faulted_=true;return false;}
            ++reverse_writes_;
        }
        reverse_mask_=0;reverse_owner_={};++reverse_restores_;return true;
    }
    bool acquire_reverse_locked(const Identity& current,bool moving){
        uint8_t flags{};if(!get(current.movement,0x2c0,flags)){cancel_locked();return false;}
        // Ground backpedaling uses controller-facing rotation during the following movement update.
        // Own only the two verified orientation bits; velocity and input remain engine data.
        // Controller-facing physics must stop with movement. Otherwise it turns
        // toward the idle camera while FaceRotation tries to hold another yaw.
        const auto desired=static_cast<uint8_t>((flags&~uint8_t{12})|(moving?4:0));
        const auto owned=static_cast<uint8_t>((flags^desired)&12);
        if(!exchange(current.movement+0x2c0,flags,desired)){faulted_=true;return false;}
        if(owned){
            const auto added=static_cast<uint8_t>(owned&~reverse_mask_);
            reverse_before_=static_cast<uint8_t>((reverse_before_&~added)|(flags&added));
            reverse_owner_=current;reverse_mask_|=owned;++reverse_writes_;
        }
        return true;
    }
    bool release_locked(){
        active_=false;
        if(!pawn_owned_){held_={};return true;}
        // Restore only our pawn bit. Controller or movement replacement must not strand it.
        uintptr_t type{},klass{},root{};uint32_t flags{};
        if(!get(held_.pawn,0,type)||!get(held_.pawn,0x10,klass)||!get(held_.pawn,0x1a0,root)||
           !get(held_.pawn,0x2b8,flags)){
            ++restore_retries_;faulted_=true;return false;
        }
        if(type!=held_.pawn_type||klass!=held_.pawn_class||root!=held_.root){
            ++restore_skipped_;pawn_owned_=false;held_={};faulted_=true;return false;
        }
        if((flags&2)==(pawn_before_&2)){
            // The engine completed cleanup. Yield until a fresh main view validates a new target.
            pawn_owned_=false;held_={};++restores_;++engine_handoffs_;
            target_.valid=false;tracking_=false;action_pending_=false;turn_intent_.reset();
            (void)release_reverse_locked();
            if(!faulted_)reason_="ENGINE_RESTORED_YAW_WAITING_FOR_MAIN_VIEW";
            return true;
        }
        if(!exchange(held_.pawn+0x2b8,flags,(flags&~uint32_t{2})|(pawn_before_&2))){
            ++restore_retries_;faulted_=true;return false;
        }
        pawn_owned_=false;held_={};++restores_;return true;
    }
    void cancel_locked(){
        target_.valid=false;tracking_=false;action_pending_=false;turn_intent_.reset();
        request_policy_.reset();
        (void)release_locked();(void)release_reverse_locked();
    }

    bool engine_request(const wuwa_anchor::Snapshot& anchor,const Identity& current,
                        const wuwa_gameplay::State& guard,uint16_t movement_mode,
                        uintptr_t pawn,Rotation adjusted,float dt,uint64_t now,
                        float heading,const Rotation& control,Native original){
        DWORD final_error=GetLastError();
        struct KeepError {DWORD& value;~KeepError(){SetLastError(value);}} keep_error{final_error};
        auto call=[&]{SetLastError(final_error);original(pawn,adjusted.data(),dt);final_error=GetLastError();};
        Rotation velocity{},velocity_again{},control_again{};uint32_t flags{};
        if(!get(current.movement,wuwa_moving_body::velocity_offset(),velocity)||!wuwa_eye::finite(velocity)||
           !get(current.movement,wuwa_moving_body::velocity_offset(),velocity_again)||velocity_again!=velocity||
           !get(current.controller,0x320,control_again)||control_again!=control||
           !get(pawn,0x2b8,flags)){
            ++movement_unreadable_;tracking_=false;reverse_latched_=false;
            request_policy_.handoff();return false;
        }
        const float speed=std::hypot(velocity[0],velocity[1]);
        if(!std::isfinite(speed)||speed>10000){
            tracking_=false;reverse_latched_=false;request_policy_.handoff();
            return false;
        }
        Identity before{};uint16_t before_mode{};
        const auto before_guard=wuwa_gameplay::read(anchor,verified_base_,true,reader_,true);
        if(!identity(anchor,verified_base_,before,true)||before!=current||
           !get(current.movement,0x188,before_mode)||before_mode!=movement_mode||
           !before_guard.allowed||!wuwa_gameplay::same_identity(guard,before_guard)){
            tracking_=false;reverse_latched_=false;request_policy_.handoff();return false;
        }
        const auto decision=request_policy_.update(heading,control[1],velocity[0],velocity[1],
                                                   adjusted[1],(flags&2)!=0,now);
        last_speed_=speed;last_before_=last_after_=heading;last_control_=control[1];
        last_target_=decision.yaw;last_step_=decision.delta;
        RequestEvent event;event.tick=now;event.generation=target_.generation;
        LARGE_INTEGER clock{};QueryPerformanceCounter(&clock);event.begin=clock.QuadPart;
        event.thread=GetCurrentThreadId();event.pawn=pawn;event.root=current.root;event.flags=flags;
        event.incoming=adjusted[1];event.control=control[1];event.before=heading;event.target=decision.yaw;
        event.vx=velocity[0];event.vy=velocity[1];event.movement_mode=movement_mode;
        (void)get(current.movement,0x2c0,event.movement_flags);
        struct Record {Controller& owner;RequestEvent& event;~Record(){owner.request_event(event);}} record{*this,event};
        reverse_latched_=decision.held;reverse_latch_owner_=decision.held?current:Identity{};
        if(action_pending_){++request_rebases_;action_pending_=false;}
        if(!decision.apply){
            tracking_=false;++request_passthroughs_;
            reason_=decision.recovering?"ACTION_RETURN_REBASED_NO_OLD_YAW":
                decision.held?"BACKPEDAL_STOP_LIVE_POSE_HELD":"ENGINE_REQUEST_UNCHANGED";
            return false;
        }
        held_=current;pawn_before_=flags;
        if(!exchange(pawn+0x2b8,flags,flags|2)){
            faulted_=true;tracking_=false;reverse_latched_=false;
            return false;
        }
        pawn_owned_=(flags&2)==0;active_=true;
        struct Restore {Controller& owner;~Restore(){(void)owner.release_locked();}} restore{*this};
        adjusted[1]=decision.yaw;
        struct InCall {InCall(){in_rotation=true;}~InCall(){in_rotation=false;}} in_call;
        ++native_calls_;call();
        event.applied=true;
        Identity final{};uint16_t after_mode{};
        const auto final_guard=wuwa_gameplay::read(anchor,verified_base_,true,reader_,true);
        const auto after=wuwa_actor_heading::read(anchor,reader_);
        if(after.valid){last_after_=after.rotation[1];event.after=last_after_;}
        if(!identity(anchor,verified_base_,final,true)||final!=current||
           !get(current.movement,0x188,after_mode)||after_mode!=movement_mode||
           !final_guard.allowed||!wuwa_gameplay::same_identity(guard,final_guard)){
            tracking_=false;reverse_latched_=false;request_policy_.handoff();
            ++native_action_handoffs_;reason_="ENGINE_REQUEST_ACTION_HANDOFF";
        }else if(!after.valid||std::abs(std::remainder(last_after_-decision.yaw,360.0f))>0.75f){
            tracking_=false;reverse_latched_=false;request_policy_.handoff();
            ++readback_failures_;reason_="ENGINE_REQUEST_NOT_ACCEPTED";
        }else{
            tracking_=true;reverse_frames_+=decision.reverse;
            reason_=decision.reverse?"SCOPED_ENGINE_BACKPEDAL_REQUEST":"SCOPED_ENGINE_YAW_REQUEST";
        }
        return true;
    }

public:
    explicit Controller(Reader reader=&wuwa_anchor::copy,Writer writer=&compare_write):reader_(reader),writer_(writer){}
    void use_engine_requests(bool on){std::scoped_lock lock(mutex_);cancel_locked();engine_requests_=on;}
    wuwa_body_evidence::Target evidence_target()const{
        std::scoped_lock lock(mutex_);
        if(!engine_requests_||!target_.valid||!profile_||profile_!=selected_profile())return {};
        const auto now=GetTickCount64();if(now<target_.tick||now-target_.tick>100)return {};
        const auto anchor=wuwa_anchor::read(target_.player,true,reader_);Identity current{},again{};uintptr_t root_type{};
        if(anchor.pawn!=target_.anchor.pawn||anchor.root!=target_.anchor.root||
           !identity(anchor,verified_base_,current,true)||!get(anchor.root,0,root_type)||
           !identity(anchor,verified_base_,again,true)||again!=current)return {};
        return {verified_base_,target_.player,current.pawn,current.root,current.controller,current.movement,
                root_type,current.movement_type,current.controller_type,target_.generation,preference_revision_};
    }
    uint64_t drain_requests(std::ostream& out){
        if(!out)return 0;
        std::array<RequestEvent,256> snapshot{};uint64_t count{};
        {
            std::scoped_lock lock(mutex_);
            const auto oldest=request_events_total_>request_events_.size()?request_events_total_-request_events_.size():0;
            if(request_events_dumped_<oldest){request_events_lost_+=oldest-request_events_dumped_;request_events_dumped_=oldest;}
            for(auto i=request_events_dumped_;i<request_events_total_;++i)snapshot[count++]=request_events_[i%request_events_.size()];
            request_events_dumped_=request_events_total_;
        }
        // File I/O runs on the probe thread, after releasing the controller mutex.
        for(uint64_t i=0;i<count;++i){const auto& e=snapshot[i];
            out<<e.tick<<','<<e.begin<<','<<e.end<<','<<e.thread<<','<<e.generation<<','<<e.pawn<<','<<e.root
               <<','<<e.flags<<','<<e.incoming<<','<<e.control<<','<<e.before<<','<<e.target<<',';
            if(std::isfinite(e.after))out<<e.after;
            out<<','<<(e.applied?1:0)<<','<<(e.reason?e.reason:"")<<','<<e.vx<<','<<e.vy
               <<','<<e.movement_mode<<','<<unsigned(e.movement_flags)<<'\n';
        }
        return count;
    }
    ~Controller(){cancel();}
    bool verify(uintptr_t base){
        std::scoped_lock lock(mutex_);
        cancel_locked();if(pawn_owned_||reverse_mask_)return false;verified_base_=0;physics_address_=0;profile_=nullptr;
        const auto* candidate=selected_profile();
        if(!candidate||base!=0x140000000ULL)return false;
        if(!hex(base+candidate->face_rva,candidate->face_hex)||
           !hex(base+candidate->controller_return_rva-6,"ff9000080000")||
           !hex(base+candidate->control_getter_rva,control_getter_hex))return false;
        for(size_t index=0;index<candidate->descriptors.size();++index){
            const auto& descriptor=candidate->descriptors[index];uintptr_t name{},setter{};
            if(!hex(base+descriptor[2],setter_hex[index])||
               !get(base+descriptor[0],0,name)||name!=base+descriptor[1]||
               !get(base+descriptor[0],0x30,setter)||setter!=base+descriptor[2])return false;
        }
        const auto motion=wuwa_moving_body::profile();uintptr_t motion_name{},motion_getter{};
        if(!motion.getter||!hex(base+motion.getter,wuwa_moving_body::current_getter_hex())||
           !get(base+motion.registration,0,motion_name)||motion_name!=base+motion.name||
           !get(base+motion.registration,8,motion_getter)||motion_getter!=base+motion.getter)return false;
        profile_=candidate;verified_base_=base;return true;
    }
    uintptr_t face_address()const{
        std::scoped_lock lock(mutex_);
        return profile_&&profile_==selected_profile()?verified_base_+profile_->face_rva:0;
    }
    uintptr_t physics_address(){
        std::scoped_lock lock(mutex_);physics_address_=0;
        if(!profile_||profile_!=selected_profile())return 0;
        uintptr_t address{};
        // Resolve the actual captured component vtable slot, then verify the
        // native flags/updated-component/controller branch before installing.
        if(!get(verified_base_+profile_->movement_type_rva,0x838,address)||
           address<verified_base_+0x1000||address>=verified_base_+0x7300000)return 0;
        const auto prefix=wuwa_client::update38()?
            "48897c241055488d6c24f04881ec10010000f681c00200000c488bf90f29b424000100000f28f10f84b1040000488b01ff902006000084c00f84a0040000488b87680100004883b8e802000000750df687c0030000100f8482040000":
            "48897c241055488d6c24f04881ec10010000f681c00200000c488bf90f29b424000100000f28f10f84b1040000488b01ff902006000084c00f84a0040000488b87680100004883b8e802000000750df687a0030000100f8482040000";
        if(!hex(address,prefix))return 0;
        if(!hex(address+0xe0,"0fb697c0020000f6c208")||
           !hex(address+0x128,"f6c204"))return 0;
        physics_address_=address;return address;
    }
    void dispatch_physics(uintptr_t movement,float dt,uint64_t now,bool allowed,
                          int mode,uint64_t generation,NativePhysics original){
        const auto error=GetLastError();
        std::unique_lock lock(mutex_);++physics_calls_;
        physics_thread_=GetCurrentThreadId();physics_target_thread_=target_.owner;
        auto pass=[&](size_t reason){++physics_rejected_[reason];lock.unlock();SetLastError(error);original(movement,dt);};
        if(!allowed||!requested_||mode!=3){cancel_locked();pass(0);return;}
        if(faulted_||!hook_ready_||!target_.valid||target_.base!=verified_base_||
           !profile_||profile_!=selected_profile()||target_.generation!=generation||
           now<target_.tick||now-target_.tick>100||
           (!reverse_latched_&&!tracking_)||!std::isfinite(dt)||dt<=0||dt>0.25f){
            pass(1);return;
        }
        const auto anchor=wuwa_anchor::read(target_.player,true,reader_);Identity current{},again{};uint16_t mode_value{};
        const auto guard=wuwa_gameplay::read(anchor,verified_base_,true,reader_,true);
        if(!guard.allowed||anchor.pawn!=target_.anchor.pawn||anchor.root!=target_.anchor.root||
           anchor.controller!=target_.anchor.controller||!identity(anchor,verified_base_,current,true)||
           current.movement!=movement||!get(movement,0x188,mode_value)||
           ((mode_value&255)!=1&&(mode_value&255)!=2)||!identity(anchor,verified_base_,again,true)||again!=current){
            pass(2);return;
        }
        uint8_t flags{};if(!get(movement,0x2c0,flags)){pass(3);return;}
        const uint8_t desired=flags&~uint8_t{12};
        if(!exchange(movement+0x2c0,flags,desired)){faulted_=true;pass(4);return;}
        // This callback already executes on the engine's movement owner thread.
        // Component identity, action, generation and the mutex scope establish
        // ownership; the window/controller thread is a different update phase.
        ++physics_suppressed_;SetLastError(error);original(movement,dt);const auto returned_error=GetLastError();
        Identity final{};uint8_t after{};
        if(identity(anchor,verified_base_,final,true)&&final==current&&get(movement,0x2c0,after)&&(after&12)==(desired&12)){
            const uint8_t restore=static_cast<uint8_t>((after&~uint8_t{12})|(flags&12));
            if(!exchange(movement+0x2c0,after,restore))faulted_=true;
        }else faulted_=true;
        SetLastError(returned_error);
    }
    void configure(bool requested,uint64_t revision){
        std::scoped_lock lock(mutex_);
        if(preference_seen_&&requested==requested_&&revision==preference_revision_)return;
        cancel_locked();requested_=requested;
        preference_seen_=true;preference_revision_=revision;
        if(!pawn_owned_&&!reverse_mask_)faulted_=false;
    }
    void hook_ready(bool ready){std::scoped_lock lock(mutex_);hook_ready_=ready;if(!ready)cancel_locked();}
    void publish(uintptr_t player,const wuwa_anchor::Snapshot& anchor,uintptr_t base,uint64_t tick,uint64_t generation,float yaw,DWORD owner){
        std::scoped_lock lock(mutex_);
        if(!requested_||!profile_||profile_!=selected_profile()||!std::isfinite(yaw)||base!=verified_base_){target_.valid=false;cancel_locked();reason_="NATIVE_TICK_PROFILE_UNAVAILABLE";return;}
        if(target_.valid&&(target_.player!=player||target_.base!=base||target_.owner!=owner||
           target_.anchor.pawn!=anchor.pawn||target_.anchor.root!=anchor.root||
           target_.anchor.controller!=anchor.controller||target_.generation!=generation))cancel_locked();
        if(!target_.valid){
            Rotation control{};
            if(get(anchor.controller,0x320,control)&&wuwa_eye::finite(control))turn_intent_.seed(control[1],tick);
        }
        target_={player,base,anchor,tick,generation,std::remainder(yaw,360.0f),owner,true};++publications_;
    }
    void cancel(){std::scoped_lock lock(mutex_);cancel_locked();reason_="DISABLED_OR_SUSPENDED";}
    void expire(uint64_t now){
        std::scoped_lock lock(mutex_);
        if(pawn_owned_)(void)release_locked();
        if(reverse_mask_&&!target_.valid)(void)release_reverse_locked();
        if(target_.valid&&(now<target_.tick||now-target_.tick>100)){
            cancel_locked();++expired_;reason_="RENDER_TARGET_EXPIRED";
        }
    }
    void dispatch(uintptr_t pawn,float* rotation,float dt,uintptr_t caller,uint64_t now,bool allowed,
                  int mode,uint64_t generation,Native original){
        // Every branch forwards the engine call exactly once. No extra actor rotation is issued from rendering.
        struct Forward {
            Native original;uintptr_t pawn;float* rotation;float dt;bool called{};DWORD entry{GetLastError()},error{};
            Rotation isolated{};bool isolate{};
            void call(float* value){called=true;SetLastError(entry);original(pawn,value,dt);error=GetLastError();}
            ~Forward(){if(!called)call(isolate?isolated.data():rotation);SetLastError(error);}
        } forward{original,pawn,rotation,dt};
        if(in_rotation){forward.call(rotation);return;}
        std::scoped_lock lock(mutex_);++callbacks_;last_mode_=mode;
        if(!allowed||!requested_||mode!=3||!profile_||profile_!=selected_profile()){
            ++scope_rejections_;cancel_locked();reason_="NOT_CURRENT_FIRST_PERSON";return;
        }
        if(faulted_){
            if(pawn_owned_&&pawn==held_.pawn)(void)release_locked();
            if(reverse_mask_&&pawn==reverse_owner_.pawn)(void)release_reverse_locked();
            reason_="BODY_TICK_FAULTED_UNTIL_EXPLICIT_RESET";return;
        }
        if(!hook_ready_||!target_.valid||target_.base!=verified_base_||pawn!=target_.anchor.pawn)return;
        if(generation!=target_.generation){++stale_generations_;cancel_locked();reason_="STALE_FIRST_PERSON_GENERATION";return;}
        if(GetCurrentThreadId()!=target_.owner){target_.valid=false;cancel_locked();reason_="NOT_GAME_WINDOW_THREAD";return;}
        if(now<target_.tick||now-target_.tick>100){cancel_locked();++expired_;reason_="RENDER_TARGET_EXPIRED";return;}
        if(caller!=verified_base_+profile_->controller_return_rva){
            // The action owns this call, but it must not consume the next controller turn.
            tracking_=false;action_pending_=true;++action_passthroughs_;
            if(engine_requests_){request_policy_.handoff();++request_handoffs_;}
            (void)release_reverse_locked();
            reason_="NON_CONTROLLER_ACTION_OWNS_ROTATION";return;
        }
        if(!rotation||!std::isfinite(dt)||dt<=0||dt>0.25f){cancel_locked();reason_="INVALID_NATIVE_DELTA";return;}
        Rotation adjusted{};std::copy_n(rotation,3,adjusted.begin());
        if(!wuwa_eye::finite(adjusted)){cancel_locked();reason_="INVALID_NATIVE_ROTATION";return;}
        const auto anchor=wuwa_anchor::read(target_.player,true,reader_);Identity current{},again{};uint16_t movement_mode{};
        const auto guard=wuwa_gameplay::read(anchor,verified_base_,true,reader_,true);
        if(!guard.allowed||anchor.pawn!=pawn||anchor.controller!=target_.anchor.controller||anchor.root!=target_.anchor.root||
           !identity(anchor,verified_base_,current,true)||!get(current.movement,0x188,movement_mode)||((movement_mode&255)!=1&&(movement_mode&255)!=2)||
            !identity(anchor,verified_base_,again,true)||again!=current){
            cancel_locked();if(engine_requests_)request_policy_.handoff();
            reason_="GAME_ACTION_OR_IDENTITY_OWNS_ROTATION";return;}
        if(((reverse_mask_&&reverse_owner_!=current)||(reverse_latched_&&reverse_latch_owner_!=current))&&
           !release_reverse_locked())return;
        const auto heading=wuwa_actor_heading::read(anchor,reader_);Rotation control{};
        if(!heading.valid||!get(anchor.controller,0x320,control)||!wuwa_eye::finite(control)){
            cancel_locked();reason_="ROOT_OR_CONTROL_UNREADABLE";return;
        }
        if(engine_requests_){
            forward.isolate=true;forward.isolated=adjusted;SetLastError(forward.entry);
            if(engine_request(anchor,current,guard,movement_mode,pawn,adjusted,dt,now,
                              heading.rotation[1],control,original)){
                forward.called=true;forward.error=GetLastError();
            }
            return;
        }
        Rotation velocity{},velocity_again{};
        if(!get(current.movement,wuwa_moving_body::velocity_offset(),velocity)||!wuwa_eye::finite(velocity)||
           !get(current.movement,wuwa_moving_body::velocity_offset(),velocity_again)||velocity_again!=velocity){
            ++movement_unreadable_;turn_intent_.reset();tracking_=false;(void)release_reverse_locked();reason_="MOVEMENT_VELOCITY_UNAVAILABLE";return;
        }
        const auto speed=std::hypot(double(velocity[0]),double(velocity[1]));
        if(!std::isfinite(speed)||speed>10000){
            ++movement_unreadable_;turn_intent_.reset();tracking_=false;(void)release_reverse_locked();reason_="MOVEMENT_VELOCITY_INVALID";return;
        }
        uint16_t final_mode{};
        if(!get(current.movement,0x188,final_mode)||final_mode!=movement_mode){
            cancel_locked();reason_="MOVEMENT_MODE_CHANGED_DURING_BODY_SAMPLE";return;
        }
        last_speed_=static_cast<float>(speed);
        const auto intent=turn_intent_.update(control[1],last_speed_,now);last_camera_delta_=intent.delta;
        const bool action_return=action_pending_;action_pending_=false;
        const float yaw=control[1]*0.017453292519943295f;
        const float backwards=-(velocity[0]*std::cos(yaw)+velocity[1]*std::sin(yaw));
        // Keep a confirmed backpedal through low-speed diagonal deceleration.
        // Pure strafe and forward motion still release the orientation lease.
        const float reverse_threshold=reverse_latched_?(std::min)(2.0f,last_speed_*0.1f):2.0f;
        const bool reverse=intent.moving&&backwards>reverse_threshold&&!action_return;
        // Keep one lease across callbacks and the stop after backpedaling. Restoring
        // movement-facing rotation during deceleration can consume the last reverse direction.
        const bool keep_reverse=reverse||(reverse_latched_&&!intent.moving&&!action_return);
        if(reverse_latched_&&!keep_reverse&&!release_reverse_locked())return;
        if(keep_reverse&&!acquire_reverse_locked(current,intent.moving)){reason_="REVERSE_ORIENTATION_UNAVAILABLE";return;}
        const bool reverse_entry=keep_reverse&&!reverse_latched_;
        if(keep_reverse){
            if(reverse){reverse_yaw_=control[1];reverse_motion_yaw_=static_cast<float>(std::atan2(velocity[1],velocity[0])*57.29577951308232);}
            reverse_latched_=true;reverse_latch_owner_=current;
        }
        const bool stopped_reverse=keep_reverse&&!intent.moving;
        uint32_t flags{};
        if(!get(pawn,0x2b8,flags)){cancel_locked();return;}
        if(reverse_entry)reverse_entry_pawn_flags_=flags;
        if(stopped_reverse){
            ++reverse_stop_frames_;reverse_stop_pawn_flags_=flags;
            reverse_stop_input_yaw_=adjusted[1];reverse_stop_before_yaw_=heading.rotation[1];
        }
        // Recognize replay of the last measured reverse movement direction.
        // Other idle poses keep the live heading instead of a historic angle.
        const bool reverse_motion_replayed=stopped_reverse&&
            std::abs(std::remainder(heading.rotation[1]-reverse_motion_yaw_,360.0f))<=0.1f&&
            std::abs(std::remainder(adjusted[1]-heading.rotation[1],360.0f))<=0.1f&&
            std::abs(std::remainder(heading.rotation[1]-reverse_yaw_,360.0f))>0.1f;
        const bool hold_turn=reverse_motion_replayed||(stopped_reverse&&(flags&2)&&
            std::abs(std::remainder(adjusted[1]-heading.rotation[1],360.0f))>0.1f);
        if(!reverse&&!intent.turn&&!hold_turn){
            if(!intent.moving)++idle_frames_;else ++steady_camera_frames_;
            // Sub-deadzone mouse samples still belong to the current turn;
            // forwarding them must not discard its last accepted body yaw.
            tracking_=tracking_&&intent.moving&&intent.fresh;
            if(keep_reverse)++reverse_idle_frames_;
            reason_=keep_reverse?"BACKPEDAL_STOP_FACING_POLICY_HELD":intent.moving?"MOVING_WITHOUT_CAMERA_TURN":"STANDING_IDLE_OWNS_ROTATION";return;
        }
        if(tracking_&&std::abs(std::remainder(heading.rotation[1]-last_after_,360.0f))>1){
            // Observe engine corrections; never restore the previous frame's heading over them.
            ++rotation_overrides_;
            ++continuous_turn_corrections_;
        }
        if(pawn_owned_){(void)release_locked();faulted_=true;reason_="PAWN_RESTORE_PENDING";return;}
        held_=current;pawn_before_=flags;
        // FaceRotation consumes the pawn yaw bit synchronously; its scope ends with this call.
        struct Restore {Controller& owner;~Restore(){(void)owner.release_locked();}} restore{*this};
        if(!exchange(pawn+0x2b8,flags,flags|2)){faulted_=true;(void)release_reverse_locked();return;}
        pawn_owned_=(flags&2)==0;active_=true;
        last_before_=heading.rotation[1];last_control_=control[1];
        // Apply fresh input to the live heading so movement/root motion keeps ownership.
        last_target_=std::remainder(reverse_motion_replayed?reverse_yaw_:stopped_reverse?heading.rotation[1]:reverse?control[1]:heading.rotation[1]+intent.delta,360.0f);
        reverse_frames_+=reverse;
        reverse_stop_corrections_+=hold_turn;
        if(action_return)++action_return_turns_;
        const float error=std::remainder(last_target_-last_before_,360.0f);
        last_step_=std::abs(error)<=0.1f?0.0f:error;
        adjusted[1]=std::remainder(last_before_+last_step_,360.0f);
        struct InCall {InCall(){in_rotation=true;}~InCall(){in_rotation=false;}} in_call;
        ++native_calls_;forward.call(adjusted.data());
        // Native rotation can enter an action or change camera ownership. Recheck before
        // interpreting its heading as a rejected turn or retaining a backpedal lease.
        Identity final_identity{};uint16_t after_mode{};
        const auto final_guard=wuwa_gameplay::read(anchor,verified_base_,true,reader_,true);
        if(!identity(anchor,verified_base_,final_identity,true)||final_identity!=current||
           !get(current.movement,0x188,after_mode)||after_mode!=movement_mode||
           !final_guard.allowed||!wuwa_gameplay::same_identity(guard,final_guard)){
            cancel_locked();++native_action_handoffs_;reason_="NATIVE_ROTATION_ACTION_OR_IDENTITY_CHANGED";return;
        }
        // The caller's gameplay rotation buffer keeps its original value.
        const auto after=wuwa_actor_heading::read(anchor,reader_);last_after_=after.valid?after.rotation[1]:last_before_;
        if(!after.valid||std::abs(std::remainder(last_after_-(last_before_+last_step_),360.0f))>0.75f){
            ++readback_failures_;tracking_=false;faulted_=true;(void)release_reverse_locked();
            reason_="NATIVE_TICK_READBACK_FAILED_UNTIL_EXPLICIT_RESET";return;
        }
        tracking_=true;
        reason_=stopped_reverse?"BACKPEDAL_STOP_HEADING_PRESERVED":reverse?"ENGINE_BACKPEDAL_FACING_ACTIVE":"ENGINE_FACE_ROTATION_ACTIVE";
    }
    void report(std::ostream& out,bool available=true)const{
        std::scoped_lock lock(mutex_);
        out<<"\"body_follow_removed\":"<<(available?"false":"true")<<",\"body_follow_method\":\""
            <<(available?"NATIVE_FACE_ROTATION_WITH_SCOPED_COMPETING_MOVEMENT_ROTATION":"GAME_OWNS_BODY_ROTATION")<<'"'
            <<",\"body_engine_requests\":"<<(engine_requests_?"true":"false")
            <<",\"body_engine_request_handoffs\":"<<request_handoffs_
            <<",\"body_engine_request_rebases\":"<<request_rebases_
            <<",\"body_engine_request_passthroughs\":"<<request_passthroughs_
            <<",\"body_engine_request_events\":"<<request_events_total_
            <<",\"body_engine_request_events_lost\":"<<request_events_lost_
            <<",\"body_follow_instant_control_yaw\":false,\"body_follow_only_while_moving\":false,\"body_follow_backpedal_idle_hold\":true"
            <<",\"body_follow_idle_frames\":"<<idle_frames_<<",\"body_follow_steady_camera_frames\":"<<steady_camera_frames_
            <<",\"body_follow_velocity_failures\":"<<movement_unreadable_<<",\"body_follow_horizontal_speed\":"<<last_speed_
            <<",\"body_follow_camera_delta\":"<<last_camera_delta_
            <<",\"body_follow_idle_uses_live_heading\":true,\"body_follow_idle_controller_physics_disabled\":true"
            <<",\"body_follow_action_passthroughs\":"<<action_passthroughs_
            <<",\"body_follow_native_action_handoffs\":"<<native_action_handoffs_
            <<",\"body_follow_action_return_turns\":"<<action_return_turns_
            <<",\"body_follow_continuous_turn_corrections\":"<<continuous_turn_corrections_
            <<",\"body_follow_scope_only\":false,\"body_follow_yaw_scope_only\":true,\"body_follow_movement_flag_writes\":"<<reverse_writes_
            <<",\"body_follow_reverse_frames\":"<<reverse_frames_<<",\"body_follow_reverse_restores\":"<<reverse_restores_
            <<",\"body_follow_native_physics_callbacks\":"<<physics_calls_<<",\"body_follow_competing_physics_suppressed\":"<<physics_suppressed_
            <<",\"body_follow_physics_thread\":"<<physics_thread_<<",\"body_follow_controller_thread\":"<<physics_target_thread_
            <<",\"body_follow_physics_scope_rejected\":"<<physics_rejected_[0]
            <<",\"body_follow_physics_target_rejected\":"<<physics_rejected_[1]
            <<",\"body_follow_physics_identity_rejected\":"<<physics_rejected_[2]
            <<",\"body_follow_physics_flags_rejected\":"<<physics_rejected_[3]
            <<",\"body_follow_physics_write_rejected\":"<<physics_rejected_[4]
            <<",\"body_follow_reverse_idle_policy_frames\":"<<reverse_idle_frames_
            <<",\"body_follow_reverse_stop_corrections\":"<<reverse_stop_corrections_
            <<",\"body_follow_reverse_stop_frames\":"<<reverse_stop_frames_
            <<",\"body_follow_reverse_entry_pawn_flags\":"<<reverse_entry_pawn_flags_
            <<",\"body_follow_reverse_stop_pawn_flags\":"<<reverse_stop_pawn_flags_
            <<",\"body_follow_reverse_stop_input_yaw\":"<<reverse_stop_input_yaw_
            <<",\"body_follow_reverse_stop_before_yaw\":"<<reverse_stop_before_yaw_
            <<",\"body_follow_reverse_latched\":"<<(reverse_latched_?"true":"false")
            <<",\"body_follow_reverse_hold_yaw\":"<<reverse_yaw_
            <<",\"body_follow_reverse_lease\":"<<(reverse_mask_?"true":"false")
            <<",\"body_follow_requested\":"<<(requested_?"true":"false")<<",\"body_follow_restore_pending\":"<<((pawn_owned_||reverse_mask_)?"true":"false")
            <<",\"body_follow_tracking\":"<<(tracking_?"true":"false")<<",\"body_follow_dispatch_mode\":"<<last_mode_
            <<",\"body_follow_restore_retries\":"<<restore_retries_<<",\"body_follow_scope_rejections\":"<<scope_rejections_
            <<",\"body_follow_engine_handoffs\":"<<engine_handoffs_
            <<",\"body_follow_stale_generations\":"<<stale_generations_
            <<",\"body_follow_hook_ready\":"<<(hook_ready_?"true":"false")<<",\"body_follow_profile_verified\":"<<(verified_base_?"true":"false")
            <<",\"body_follow_active\":"<<(active_?"true":"false")<<",\"body_follow_faulted\":"<<(faulted_?"true":"false")
            <<",\"body_follow_native_calls\":"<<native_calls_<<",\"body_follow_render_actor_calls\":0"
            <<",\"body_follow_callbacks\":"<<callbacks_<<",\"body_follow_target_publications\":"<<publications_
            <<",\"body_follow_root_yaw_before\":"<<last_before_<<",\"body_follow_root_yaw_after\":"<<last_after_
            <<",\"body_follow_game_view_yaw\":"<<last_target_<<",\"body_follow_control_yaw\":"<<last_control_
            <<",\"body_follow_last_step_deg\":"<<last_step_<<",\"body_follow_readback_failures\":"<<readback_failures_
            <<",\"body_follow_engine_rotation_overrides\":"<<rotation_overrides_
            <<",\"body_follow_flag_writes\":"<<changes_<<",\"body_follow_flag_conflicts\":"<<conflicts_
            <<",\"body_follow_releases\":"<<restores_<<",\"body_follow_restore_skipped\":"<<restore_skipped_
            <<",\"body_follow_expired_targets\":"<<expired_<<",\"body_follow_reason\":\""<<reason_<<"\",";
    }
};
}
