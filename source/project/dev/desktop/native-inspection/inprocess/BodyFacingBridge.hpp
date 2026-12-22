#pragma once
#include "BodyFacingScript.hpp"
#include "BodyMovePolicy.hpp"
#include "BodyMoveIntent.hpp"
#include "BodyStopEvidence.hpp"
#include "SoftBodyTurnEvidence.hpp"
#include "RenderIdentityWitness.hpp"
#include "NativeHeadMaskState.hpp"
#include "NativeBoneNames.hpp"
#include "NativeTickBodyFollow.hpp"
#include "NativeViewGuard.hpp"
#include "RootMotionDirection38.hpp"
#include <safetyhook.hpp>

namespace wuwa_body_facing {
struct Array {uintptr_t data{};int32_t count{},capacity{};};
using Reallocate=void*(__fastcall*)(void*,size_t,uint32_t);
using Query=int(__fastcall*)(const Array*);
using TargetProvider=wuwa_body_evidence::Target(*)();
using InputProvider=wuwa_body_input::Input*(*)();
inline constexpr uintptr_t load_return=0x1fab236,query_rva=0x5225e10,reallocate_rva=0x30eef20;
inline constexpr std::wstring_view query_prefix=L"WuWaCamera.BodyFacing|";
inline bool parse_request(const std::wstring& text,std::wstring& owner,bool& allowed){
    const auto divider=text.rfind(L'|');
    if(!text.starts_with(query_prefix)||divider<=query_prefix.size()||divider+2!=text.size()||
       (text.back()!=L'0'&&text.back()!=L'1'))return false;
    owner=text.substr(query_prefix.size(),divider-query_prefix.size());allowed=text.back()==L'1';return true;
}

inline bool read_string(const Array& string,std::wstring& value){
    if(string.count<1||string.count>512||string.capacity<string.count||string.capacity>0x10000||!string.data)return false;
    value.resize(static_cast<size_t>(string.count));
    if(!wuwa_anchor::copy_range(string.data,value.data(),value.size()*sizeof(wchar_t))||value.back()!=L'\0')return false;
    value.pop_back();return value.find(L'\0')==std::wstring::npos;
}
inline bool writable_array(uintptr_t address,size_t count){
    if(address<0x10000||count>0x100000||address>UINTPTR_MAX-count)return false;
    for(size_t at=0;at<count;){
        MEMORY_BASIC_INFORMATION page{};
        if(!VirtualQuery(reinterpret_cast<void*>(address+at),&page,sizeof(page))||page.State!=MEM_COMMIT||
           (page.Protect&PAGE_GUARD)||(page.Protect&255)!=PAGE_READWRITE)return false;
        const auto offset=address+at-reinterpret_cast<uintptr_t>(page.BaseAddress);
        if(offset>=page.RegionSize)return false;at+=(std::min)(count-at,page.RegionSize-offset);
    }
    return true;
}
// The array belongs to the engine. Its verified realloc/free pair remains the owner.
inline bool patch_buffer(Array& array,Reallocate allocate){
    if(!allocate||array.count!=55481||array.capacity<array.count||array.capacity>0x100000||
       !writable_array(array.data,static_cast<size_t>(array.count)))return false;
    std::string original(static_cast<size_t>(array.count),'\0');
    if(!wuwa_anchor::copy_range(array.data,original.data(),original.size()))return false;
    capture::Hash hash;hash.add(reinterpret_cast<const unsigned char*>(original.data()),original.size());
    if(hash.finish()!=wuwa_body_facing_script::input_sha256)return false;
    std::string replacement;if(!wuwa_body_facing_script::patch(original,replacement)||replacement.size()>0x100000-2)return false;
    const auto size=replacement.size();
    auto* bytes=static_cast<char*>(allocate(reinterpret_cast<void*>(array.data),size+2,0));
    if(!bytes)return false;
    // No allocations or throwing operations after the engine may have moved the buffer.
    std::memcpy(bytes,replacement.data(),size);bytes[size]=bytes[size+1]='\0';
    array={reinterpret_cast<uintptr_t>(bytes),static_cast<int32_t>(size),static_cast<int32_t>(size+2)};
    return true;
}

class Bridge {
    safetyhook::InlineHook query_hook_;safetyhook::MidHook load_hook_;
    Query original_query_{};Reallocate allocate_{};uintptr_t base_{};
    TargetProvider target_provider_{};InputProvider input_provider_{};
    mutable std::mutex mutex_;wuwa_body_move_policy::Policy policy_;
    wuwa_body_stop::Evidence stops_;
    wuwa_soft_body_turn::Policy soft_turn_;
    wuwa_soft_body_turn::Evidence soft_evidence_;
    wuwa_body_evidence::Target soft_owner_;
    wuwa_animation_clock::Reading (*soft_clock_)()=wuwa_animation_clock::read;
    uint64_t soft_queries_{},soft_admitted_{},soft_completions_{},soft_scope_rejected_{},soft_stalls_{};
    wuwa_animation_clock::Reading soft_progress_clock_{};float soft_progress_yaw_{};
    bool soft_watching_{},soft_faulted_{};
    uint64_t engine_queries_{},invalid_intents_{};
    wuwa_body_evidence::Target active_target_{};
    uint64_t active_tick_{},active_epoch_{},active_action_{};
    std::atomic<uint64_t> load_seen_{},patched_{},rejected_{},queries_{},admitted_{},name_rejected_{},physics_{},restore_conflicts_{};
    std::atomic<bool> ready_{},faulted_{};
    std::atomic<bool> managed_ready_{};
    const char* reason_{"WAITING_FOR_SCRIPT_BRIDGE"};
    inline static Bridge* instance_{};
    static bool equal_bytes(uintptr_t at,std::initializer_list<unsigned char> expected){
        std::vector<unsigned char> bytes(expected.size());
        return wuwa_anchor::copy_range(at,bytes.data(),bytes.size())&&std::equal(bytes.begin(),bytes.end(),expected.begin());
    }
    static void load_callback(safetyhook::Context& registers){
        const auto error=GetLastError();
        if(instance_)try{instance_->loaded(registers);}catch(...){++instance_->rejected_;}
        SetLastError(error);
    }
    static int __fastcall query_callback(const Array* name){
        auto* self=instance_;const auto error=GetLastError();
        int result{};bool handled{};
        try{handled=self->query(name,result);}catch(...){self->faulted_=true;handled=true;}
        SetLastError(error);if(handled)return result;
        return self->original_query_(name);
    }
    void loaded(const safetyhook::Context& registers){
        if(!(registers.rax&255)||!ready_)return;
        Array path{},array{};
        if(registers.rbp<0x10010||registers.rsp>UINTPTR_MAX-0x68||
           !wuwa_anchor::copy(registers.rbp-0x10,&path,sizeof(path)))return;
        std::wstring file;if(!read_string(path,file))return;
        std::replace(file.begin(),file.end(),L'\\',L'/');
        if(!file.ends_with(L"/Game/NewWorld/Character/Common/Component/CharacterInputComponent.js"))return;
        ++load_seen_;
        const auto address=registers.rsp+0x58;
        if(!writable_array(address,sizeof(Array))||!wuwa_anchor::copy(address,&array,sizeof(array))){++rejected_;return;}
        if(!patch_buffer(array,allocate_)){++rejected_;return;}
        std::memcpy(reinterpret_cast<void*>(address),&array,sizeof(array));++patched_;
    }
    void handoff_locked(const char* reason){policy_.handoff();soft_turn_.reset();soft_watching_=false;active_target_={};active_tick_=0;reason_=reason;wuwa_root_direction::control.clear();}
    static bool root_direction_scope(const wuwa_root_direction::Control::Context& context){
        auto* self=instance_;
        if(!self||!self->managed_render_scope(context.target.pawn))return false;
        std::scoped_lock lock(self->mutex_);
        const auto target=self->target_provider_?self->target_provider_():wuwa_body_evidence::Target{};
        auto* input=self->input_provider_?self->input_provider_():nullptr;
        if(target!=context.target||!input)return false;
        const auto frame=input->snapshot(GetTickCount64());
        return frame.valid&&!frame.action&&frame.epoch==context.epoch&&frame.action_revision==context.action;
    }
    bool soft_scope(const wuwa_body_evidence::Target& target,uint64_t now){
        const auto w=wuwa_render_witness::bus.read();
        return w.tick&&now>=w.tick&&now-w.tick<=100&&w.mode==3&&w.first_person_output&&w.pawn==target.pawn&&
            w.generation==target.generation&&w.mesh&&w.asset&&wuwa_settings::store.body_preference().enabled;
    }
    static bool owner_matches(const wuwa_body_evidence::Target& target,const std::wstring& owner){
        wuwa_bone_names::Name name{};std::string text;
        if(!wuwa_anchor::copy(target.pawn+0x18,&name,sizeof(name))||
           !wuwa_bone_names::resolve(target.base,name,text,&wuwa_anchor::copy))return false;
        const auto expected=std::wstring(text.begin(),text.end());
        return CompareStringOrdinal(owner.data(),static_cast<int>(owner.size()),expected.data(),static_cast<int>(expected.size()),TRUE)==CSTR_EQUAL;
    }
public:
    void synchronize_view_turn(uintptr_t pawn,float yaw){
        std::scoped_lock lock(mutex_);const auto target=target_provider_?target_provider_():wuwa_body_evidence::Target{};
        if(!target||target.pawn!=pawn||!std::isfinite(yaw))return;
        policy_.accept_idle_yaw(yaw);soft_turn_.reset();soft_watching_=false;active_target_={};active_tick_=0;
    }
    void managed_ready(uintptr_t base){
        std::scoped_lock lock(mutex_);base_=base;managed_ready_=true;ready_=true;instance_=this;
#ifndef WUWA_SIDE_FIXTURE
        (void)wuwa_root_direction::control.install(base,&root_direction_scope);
#endif
    }
    bool managed_owner(uintptr_t pawn){
        std::scoped_lock lock(mutex_);const auto target=target_provider_?target_provider_():wuwa_body_evidence::Target{};
        return target&&target.pawn==pawn;
    }
    bool managed_render_scope(uintptr_t pawn){
        std::scoped_lock lock(mutex_);const auto target=target_provider_?target_provider_():wuwa_body_evidence::Target{};
        const auto now=GetTickCount64();
        if(!managed_ready_||faulted_||!target||target.pawn!=pawn||!input_provider_||!soft_scope(target,now))return false;
        auto* input=input_provider_();if(!input)return false;const auto frame=input->snapshot(now);
        const auto anchor=wuwa_anchor::read(target.player,true);
        const auto guard=wuwa_gameplay::read(anchor,base_,true,&wuwa_anchor::copy,true);
        uint8_t mode{};
        return frame.valid&&!frame.action&&guard.allowed&&anchor.pawn==target.pawn&&anchor.root==target.root&&
            anchor.controller==target.controller&&wuwa_anchor::copy(target.movement+0x188,&mode,sizeof(mode))&&(mode==1||mode==2);
    }
    bool consume_sprint(uintptr_t pawn){
        std::scoped_lock lock(mutex_);
        if(!target_provider_||!input_provider_)return false;
        const auto target=target_provider_();auto* input=input_provider_();
        if(!target||target.pawn!=pawn||!input)return false;
        input->consume_sprint();return true;
    }
    int managed_query(uintptr_t pawn,bool allowed,const wuwa_body_intent::Sample* intent=nullptr){
        if(!managed_ready_||!pawn||!wuwa_settings::store.body_preference().enabled)return 0;
        ++queries_;int result{};(void)decide(nullptr,allowed,result,pawn,intent);return result;
    }
#ifdef WUWA_SIDE_FIXTURE
    void fixture_soft_clock(wuwa_animation_clock::Reading (*clock)()){soft_clock_=clock;}
    bool fixture_query_hook(void* target){
        instance_=this;query_hook_=safetyhook::create_inline(target,&query_callback,safetyhook::InlineHook::StartDisabled);
        if(!query_hook_)return false;original_query_=query_hook_.original<Query>();return static_cast<bool>(query_hook_.enable());
    }
    bool fixture_query_stop(){return static_cast<bool>(query_hook_.disable());}
    void fixture_source_ready(Reallocate allocator){instance_=this;allocate_=allocator;ready_=true;}
    static void fixture_source_callback(safetyhook::Context& registers){load_callback(registers);}
    void fixture_physics_ready(uintptr_t base,TargetProvider target,InputProvider input){
        std::scoped_lock lock(mutex_);base_=base;target_provider_=target;input_provider_=input;ready_=true;faulted_=false;
        active_target_=target();active_tick_=GetTickCount64();const auto frame=input()->snapshot(active_tick_);
        active_epoch_=frame.epoch;active_action_=frame.action_revision;
    }
#endif
    void providers(TargetProvider target,InputProvider input){std::scoped_lock lock(mutex_);target_provider_=target;input_provider_=input;}
    bool install(uintptr_t base){
        if(ready_)return true;
        if(!wuwa_client::matches(wuwa_client::cn_hash)||base!=0x140000000ULL)return false;
        if(!equal_bytes(base+load_return,{0x84,0xc0,0x75,0x51,0xc7,0x44,0x24,0x20,0xff,0xff,0xff,0xff,0x45,0x33,0xc9})||
           !equal_bytes(base+query_rva,{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x30,0x48,0x8b,0xd9})||
           !equal_bytes(base+reallocate_rva,{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x20}))return false;
        base_=base;instance_=this;
        allocate_=reinterpret_cast<Reallocate>(base+reallocate_rva);
        query_hook_=safetyhook::create_inline(reinterpret_cast<void*>(base+query_rva),&query_callback,safetyhook::InlineHook::StartDisabled);
        if(!query_hook_)return false;
        original_query_=query_hook_.original<Query>();
        load_hook_=safetyhook::create_mid(reinterpret_cast<void*>(base+load_return),&load_callback,safetyhook::MidHook::StartDisabled);
        if(!load_hook_){query_hook_.reset();return false;}
        if(!query_hook_.enable()){load_hook_.reset();query_hook_.reset();return false;}
        ready_=true;
        if(!load_hook_.enable()){ready_=false;(void)query_hook_.disable();load_hook_.reset();query_hook_.reset();return false;}
        return true;
    }
    bool query(const Array* name,int& result,uintptr_t expected_pawn=0){
        Array argument{};std::wstring text;
        if(!name||!wuwa_anchor::copy(reinterpret_cast<uintptr_t>(name),&argument,sizeof(argument))||!read_string(argument,text)||
           !text.starts_with(query_prefix))return false;
        result=0;++queries_;
        std::wstring owner;bool source_allowed{};
        if(!parse_request(text,owner,source_allowed))return true;
        return decide(&owner,source_allowed,result,expected_pawn);
    }
    bool decide(const std::wstring* owner,bool source_allowed,int& result,uintptr_t expected_pawn,const wuwa_body_intent::Sample* intent=nullptr){
        result=0;
        std::scoped_lock lock(mutex_);
        if(!owner&&!expected_pawn)return true;
        if(!ready_||faulted_||(!patched_&&!managed_ready_)||!target_provider_||!input_provider_){handoff_locked("SCRIPT_BRIDGE_NOT_ADMITTED");return true;}
        const auto target=target_provider_();auto* input=input_provider_();
        if(expected_pawn&&((target&&target.pawn!=expected_pawn)||(!target&&active_target_.pawn!=expected_pawn)))return true;
        if(intent){++engine_queries_;if(!intent->valid()){++invalid_intents_;handoff_locked("GAME_MOVE_INTENT_INVALID");return true;}}
        if(!target||!input){
            const auto now=GetTickCount64();
            if(!target&&input&&source_allowed&&active_target_&&now>=active_tick_&&now-active_tick_<=100&&
               (expected_pawn?active_target_.pawn==expected_pawn:owner&&owner_matches(active_target_,*owner))){
                const auto raw=input->snapshot(now);const auto frame=intent?wuwa_body_intent::frame(raw,*intent):raw;
                const auto anchor=wuwa_anchor::read(active_target_.player,true);
                const auto guard=wuwa_gameplay::read(anchor,base_,true,&wuwa_anchor::copy,true);
                if(frame.valid&&!frame.action&&!frame.forward&&!frame.backward&&!frame.left&&!frame.right&&guard.allowed&&
                   anchor.pawn==active_target_.pawn&&anchor.root==active_target_.root&&anchor.controller==active_target_.controller)
                    result=131072;
            }
            handoff_locked("NO_ACTIVE_FIRST_PERSON_BODY_TARGET");return true;
        }
        if(owner&&!owner_matches(target,*owner)){
            ++name_rejected_;return true;
        }
        if(!source_allowed){handoff_locked("SCRIPT_ACTION_OR_LOCKED_DIRECTION");return true;}
        const auto now=GetTickCount64();const auto anchor=wuwa_anchor::read(target.player,true);
        const auto guard=wuwa_gameplay::read(anchor,base_,true,&wuwa_anchor::copy,true);
        std::array<float,4> live{};std::array<float,3> control{},velocity{};uint16_t mode{};uintptr_t movement{},updated{};
        if(anchor.pawn!=target.pawn||anchor.root!=target.root||anchor.controller!=target.controller||
           !wuwa_anchor::copy(target.pawn+0x318,&movement,sizeof(movement))||movement!=target.movement||
           !wuwa_anchor::copy(movement+0xc0,&updated,sizeof(updated))||updated!=target.root||
           !wuwa_anchor::copy(target.root+0x1e0,&live,sizeof(live))||
           !wuwa_anchor::copy(target.controller+0x320,&control,sizeof(control))||
           !wuwa_anchor::copy(movement+wuwa_moving_body::velocity_offset(),&velocity,sizeof(velocity))||!wuwa_anchor::copy(movement+0x188,&mode,sizeof(mode))){
            handoff_locked("SCRIPT_OWNER_CHANGED");return true;
        }
        float yaw{};
        if(!wuwa_body_move_policy::yaw(live,yaw)||1-2*(live[0]*live[0]+live[1]*live[1])<0.94f){handoff_locked("SCRIPT_TILTED_ACTION");return true;}
        if(active_target_&&active_target_!=target)policy_.handoff();
        const auto raw=input->snapshot(now);const auto frame=intent?wuwa_body_intent::frame(raw,*intent):raw;
        const bool camera_relative=intent&&wuwa_client::update40();
        auto decision=policy_.update(yaw,control[1],velocity[0],velocity[1],frame,target.generation,now,
            guard.allowed,true,(mode&255)==1,camera_relative);
        const auto clock=soft_clock_();++soft_queries_;
        if(soft_owner_!=target){soft_turn_.reset();soft_owner_=target;soft_faulted_=false;soft_watching_=false;}
        const bool scope=soft_scope(target,now);soft_scope_rejected_+=!scope;
        if(intent&&scope&&guard.allowed&&frame.valid&&!frame.action&&((mode&255)==1||(mode&255)==2))
            wuwa_root_direction::control.observe(target,frame.epoch,frame.action_revision,now,
                intent->forward,intent->right,intent->world_x,intent->world_y);
        else wuwa_root_direction::control.clear();
        const auto turn_speed=wuwa_settings::store.active().idle_turn_speed_dps;
        const float response=turn_speed>0?static_cast<float>(turn_speed)/wuwa_soft_body_turn::Policy::max_speed:1.0f;
        auto soft=soft_turn_.update(yaw,control[1],velocity[0],velocity[1],frame,target.generation,now,clock,
            guard.allowed&&(mode&255)==1&&scope&&!soft_faulted_&&!wuwa_view_guard::guard.ready&&turn_speed>0,
            wuwa_soft_body_turn::Policy::free_degrees,wuwa_soft_body_turn::Policy::settle_degrees,response);
        if(soft.apply){
            if(!soft_watching_){soft_watching_=true;soft_progress_clock_=clock;soft_progress_yaw_=yaw;}
            else if(std::abs(std::remainder(yaw-soft_progress_yaw_,360.0f))>=0.05f){soft_progress_clock_=clock;soft_progress_yaw_=yaw;}
            else if(const auto elapsed=wuwa_animation_clock::elapsed_ms(soft_progress_clock_,clock);elapsed&&*elapsed>=500){
                ++soft_stalls_;soft_faulted_=true;soft_watching_=false;soft_turn_.reset();soft.apply=false;soft.rebased=true;soft.reason="SOFT_TURN_NO_ENGINE_PROGRESS";
            }
        }else if(!soft.turning)soft_watching_=false;
        if(soft.apply){decision.yaw=soft.yaw;decision.apply=true;decision.rebased=false;decision.reason=soft.reason;}
        else if(soft.rebased){decision.yaw=yaw;decision.apply=false;decision.rebased=true;decision.reason=soft.reason;}
        reason_=decision.reason;
        if(intent){
            std::array<float,3> position{};
            if(wuwa_anchor::copy(target.root+0x1f0,&position,sizeof(position))&&std::isfinite(position[0])&&std::isfinite(position[1])&&
               std::isfinite(velocity[0])&&std::isfinite(velocity[1])&&std::isfinite(control[1]))
                stops_.sample(target.pawn,target.generation,frame.epoch,{now,intent->forward,intent->right,intent->world_x,intent->world_y,
                    position[0],position[1],velocity[0],velocity[1],yaw,control[1],
                    static_cast<uint8_t>(unsigned(raw.forward)|(unsigned(raw.backward)<<1)|(unsigned(raw.left)<<2)|(unsigned(raw.right)<<3)),
                    frame.action,decision.apply,decision.reason});
        }
        if(!decision.apply){
            if(decision.rebased&&guard.allowed&&(mode&255)==1&&frame.valid&&!frame.action&&
               !frame.forward&&!frame.backward&&!frame.left&&!frame.right)result=131072;
            if(soft.rebased){policy_.accept_idle_yaw(yaw);++soft_completions_;soft_evidence_.record({now,target.pawn,target.generation,clock,yaw,control[1],velocity[0],velocity[1],yaw,0,soft.velocity,soft.error,false,true,soft.reason});}
            active_target_={};active_tick_=0;return true;
        }
        const auto final_frame=input->snapshot(GetTickCount64());
        if(final_frame.epoch!=frame.epoch||final_frame.action_revision!=frame.action_revision||final_frame.action){handoff_locked("SCRIPT_ACTION_CHANGED");return true;}
        const auto normalized=std::remainder(decision.yaw,360.0f);
        const auto packed=static_cast<int>(std::lround((normalized+180.0f)*100.0f));
        if(packed<0||packed>36000){handoff_locked("SCRIPT_YAW_ENCODING_REJECTED");return true;}
        if(soft.apply){
            policy_.accept_idle_yaw(decision.yaw);++soft_admitted_;
            soft_evidence_.record({now,target.pawn,target.generation,clock,yaw,control[1],velocity[0],velocity[1],decision.yaw,soft.step,soft.velocity,soft.error,true,false,soft.reason});
        }
        result=65536|packed;active_target_=target;active_tick_=now;active_epoch_=frame.epoch;active_action_=frame.action_revision;++admitted_;
        return true;
    }
    void physics(uintptr_t movement,float dt,wuwa_tick_body::NativePhysics original){
        const auto error=GetLastError();std::unique_lock lock(mutex_);
        auto pass=[&]{lock.unlock();SetLastError(error);original(movement,dt);};
        if(!wuwa_settings::store.body_preference().enabled){handoff_locked("BODY_FOLLOW_DISABLED");pass();return;}
        const auto now=GetTickCount64();
        if(!ready_||faulted_||!active_target_||movement!=active_target_.movement||now<active_tick_||now-active_tick_>50||
           !std::isfinite(dt)||dt<=0||dt>0.25f||!input_provider_||!target_provider_||target_provider_()!=active_target_){pass();return;}
        auto* input=input_provider_();const auto frame=input?input->snapshot(now):wuwa_body_input::Frame{};
        if(!frame.valid||frame.action||frame.epoch!=active_epoch_||frame.action_revision!=active_action_){handoff_locked("PHYSICS_ACTION_HANDOFF");pass();return;}
        const auto anchor=wuwa_anchor::read(active_target_.player,true);
        const auto guard=wuwa_gameplay::read(anchor,base_,true,&wuwa_anchor::copy,true);
        uint16_t mode{};uint8_t flags{};uintptr_t updated{},type{};
        if(!guard.allowed||anchor.pawn!=active_target_.pawn||anchor.root!=active_target_.root||anchor.controller!=active_target_.controller||
           !wuwa_anchor::copy(movement+0x188,&mode,sizeof(mode))||(mode&255)!=1||
           !wuwa_anchor::copy(movement+0xc0,&updated,sizeof(updated))||updated!=active_target_.root||
           !wuwa_anchor::copy(movement,&type,sizeof(type))||type!=active_target_.movement_type||
           !wuwa_anchor::copy(movement+0x2c0,&flags,sizeof(flags))){handoff_locked("PHYSICS_OWNER_HANDOFF");pass();return;}
        const uint8_t desired=flags&~uint8_t{12};
        if(!wuwa_tick_body::compare_write(movement+0x2c0,&flags,&desired,1)){faulted_=true;pass();return;}
        ++physics_;lock.unlock();SetLastError(error);original(movement,dt);const auto returned_error=GetLastError();lock.lock();
        uint8_t after{};uintptr_t final_type{},final_root{};
        if(wuwa_anchor::copy(movement,&final_type,sizeof(final_type))&&final_type==type&&
           wuwa_anchor::copy(movement+0xc0,&final_root,sizeof(final_root))&&final_root==updated&&
           wuwa_anchor::copy(movement+0x2c0,&after,sizeof(after))&&(after&12)==(desired&12)){
            const uint8_t restore=static_cast<uint8_t>((after&~uint8_t{12})|(flags&12));
            if(!wuwa_tick_body::compare_write(movement+0x2c0,&after,&restore,1)){faulted_=true;++restore_conflicts_;}
        }else{faulted_=true;++restore_conflicts_;}
        SetLastError(returned_error);
    }
    void report(std::ostream& out)const{
        std::scoped_lock lock(mutex_);
        out<<"{\"ready\":"<<(ready_?"true":"false")<<",\"faulted\":"<<(faulted_?"true":"false")
           <<",\"source_seen\":"<<load_seen_<<",\"source_patched\":"<<patched_<<",\"source_rejected\":"<<rejected_
           <<",\"queries\":"<<queries_<<",\"admitted\":"<<admitted_<<",\"name_rejected\":"<<name_rejected_
           <<",\"physics_calls\":"<<physics_<<",\"restore_conflicts\":"<<restore_conflicts_
           <<",\"reason\":\""<<reason_<<"\",\"root_yaw_clamped\":false,\"displacement_input_written\":false"
           <<",\"game_axis_queries\":"<<engine_queries_<<",\"invalid_game_axes\":"<<invalid_intents_<<",\"stop_evidence\":";
        stops_.report(out);out<<",\"soft_turn_queries\":"<<soft_queries_<<",\"soft_turn_admitted\":"<<soft_admitted_
            <<",\"soft_turn_completions\":"<<soft_completions_<<",\"soft_turn_scope_rejected\":"<<soft_scope_rejected_
            <<",\"soft_turn_stalls\":"<<soft_stalls_<<",\"soft_turn_faulted\":"<<(soft_faulted_?"true":"false")<<",\"soft_turn\":";
        soft_evidence_.report(out);out<<",\"root_direction38\":";wuwa_root_direction::control.report(out);out<<'}';
    }
};
inline Bridge bridge;
}
