#pragma once
#include "ManagedCache.hpp"
#include "IdleShowcaseDirector.hpp"
#include "BodyFacingBridge.hpp"
#include "NativeViewGuard.hpp"
#include "ShoulderZoom.hpp"
#include "PanelCursorControl.hpp"
#include "ShoulderActionCamera.hpp"
#include "SwimSurface.hpp"
#include "PortableManagedRuntime.hpp"
#include "ManagedAssemblyProfiles.hpp"
#include "ImmersiveHudBridge.hpp"
#include "ManagedAssemblyContext.hpp"
#include "SafeHookToggle.hpp"
#include "FirstPersonSensory.hpp"
#include "RuntimeLog.hpp"
#ifdef WUWA_ACTION_POSE_TRACE
#include "FirstPersonActionSignals.hpp"
#endif
#include <filesystem>
#include <fstream>
#include <iomanip>

namespace wuwa_body_managed {
class Bridge {
    using Native=bool(__fastcall*)(uintptr_t,const float*,bool,bool,bool);
    safetyhook::InlineHook native_hook_;
    wuwa_safe_hook::ManagedInlineHook facing_hook_,offset_hook_;Native original_native_{};HMODULE runtime_{};
    std::array<std::atomic<uint64_t>,4> offset_events_{};
    wuwa_safe_hook::ManagedInlineHook view_hook_,sprint_hook_,command_hook_,input_action_hook_,project_hook_;
    std::atomic<bool> facing_active_{true},view_active_{true};
    bool facing_disabled_{},view_disabled_{};
    std::atomic<uint64_t> backward_commands_blocked_{},commands_passed_{},command_errors_{};
    std::atomic<uint64_t> surface_errors_{};
    std::atomic<uint64_t> gravity_writes_{},gravity_denied_{},gravity_errors_{};
    std::atomic<uint64_t> water_actor_errors_{};
    uintptr_t command_method_{},command_helper_{};
    std::atomic<uint64_t> view_follow_writes_{},view_follow_gates_{},view_follow_denied_{},sprint_blocked_{},sprint_passed_{},sprint_errors_{},sprint_released_{};
    uintptr_t sprint_method_{},sprint_helper_{};
    std::atomic<int> view_follow_gate_mask_{};
    std::atomic<uint64_t> view_idle_holds_{},view_input_samples_{},view_hold_resets_{};
    std::atomic<uint64_t> anim_rate_writes_{},anim_rate_restores_{},anim_pose_frames_{},anim_pose_repeats_{},anim_full_rate_entries_{},anim_rate_errors_{};
    std::atomic<uint64_t> dynamic_fov_sample_errors_{};
    std::atomic<uint64_t> independent_look_errors_{};
    std::atomic<uint64_t> reverse_sprint_entries_{},reverse_sprint_exits_{},reverse_sprint_errors_{},reverse_sprint_samples_{};
    std::atomic<float> reverse_sprint_target_speed_{},reverse_sprint_actual_speed_{};
    std::atomic<bool> anim_rate_active_{};
    std::array<std::atomic<uint64_t>,6> view_follow_gate_counts_{};
    std::atomic<bool> view_faulted_{},view_prepared_{},runtime_faulted_{},live_world_admitted_{true};std::atomic<uint64_t> view_writes_{},view_exceptions_{};
    void* view_helper_image_{};void* facing_helper_image_{};
    std::atomic<void*> cinema_release_{};
    std::atomic<DWORD> cinema_owner_thread_{};
    std::atomic<void*> sensory_release_{};
    std::atomic<DWORD> sensory_owner_thread_{};
    std::atomic<uint64_t> form_exceptions_{};
    const char* view_stage_{"WAITING_FOR_VERIFIED_RUNTIME"};uintptr_t view_method_{},view_helper_{};int view_size_{};
    std::string view_error_,view_capabilities_;bool view_compatibility_verified_{};
    std::atomic<uint64_t> zoom_capability_errors_{},shoulder_capability_errors_{};
    uintptr_t base_{};std::filesystem::path directory_;std::mutex mutex_;
    std::atomic<void*> hud_game_image_{};
    std::array<void*,3> assembly_images_{};
    bool duplicate_assembly_{};
    bool hud_require_contract_{};
    std::atomic<bool> prepared_{},faulted_{},enabled_{};std::atomic<DWORD> facing_thread_{};
    std::atomic<uint64_t> native_calls_{},identity_calls_{},owned_calls_{},writes_{},exceptions_{};
    std::atomic<uint64_t> query_calls_{},thread_rejected_{},missing_calls_{},gate_calls_{};
    std::atomic<int> missing_mask_{},gate_mask_{};std::atomic<DWORD> query_thread_{};
    uint64_t last_prepare_{},first_prepare_{},attempts_{};uint32_t initialization_attempts_{};
    uint32_t assembly_mask_{},assembly_callbacks_{};std::array<std::string,12> assembly_names_{};size_t assembly_name_count_{};
    std::array<std::string,3> assembly_guids_{};const char* assembly_profile_{"UNVERIFIED"};
    std::string compatibility_error_;bool compatibility_verified_{};
    std::array<std::string,3> compatibility_guids_{};
    HMODULE verified_runtime_{};uint64_t (*clock_)(){&GetTickCount64};
#ifdef WUWA_SIDE_FIXTURE
    FARPROC (*fixture_api_)(const char*){};
    void (*fixture_hud_observer_)(void*,bool){};
    void (*fixture_view_preparer_)(void*,void*){};
#endif
    const char* stage_{"WAITING_FOR_MANAGED_ROTATION"};
    std::array<unsigned char,64> code_{};uintptr_t method_address_{},helper_address_{};int method_size_{};
    inline static Bridge* instance_{};
    template<class R,class... A> R mono(const char* name,A... args){
        using Function=R(__cdecl*)(A...);
#ifdef WUWA_SIDE_FIXTURE
        auto function=reinterpret_cast<Function>(fixture_api_?fixture_api_(name):GetProcAddress(runtime_,name));
#else
        auto function=reinterpret_cast<Function>(GetProcAddress(runtime_,name));
#endif
        if(!function)throw std::runtime_error("Missing Mono embedding API");return function(args...);
    }
    void observe_hud(bool camera_failed){
        auto* game=hud_game_image_.load();
        if(!game||(camera_failed&&!mono<void*>("mono_thread_current")))return;
#ifdef WUWA_SIDE_FIXTURE
        if(fixture_api_){if(fixture_hud_observer_)fixture_hud_observer_(game,hud_require_contract_);return;}
#endif
        wuwa_immersive_hud::bridge.observe(verified_runtime_,game,directory_,hud_require_contract_,assembly_images_);
    }
    static bool __fastcall native_callback(uintptr_t pawn,const float* rotation,bool sweep,bool teleport,bool ignore){
        auto* self=instance_;const auto error=GetLastError();++self->native_calls_;
        try{self->prepare();}catch(...){self->runtime_faulted_=true;self->faulted_=true;}
        SetLastError(error);return self->original_native_(pawn,rotation,sweep,teleport,ignore);
    }
    static int __cdecl query_callback(uintptr_t pawn,int allowed,float forward,float right,float world_x,float world_y){
        auto* self=instance_;const auto error=GetLastError();int result{};
        ++self->query_calls_;self->query_thread_=GetCurrentThreadId();
        if(!self->facing_active_.load(std::memory_order_acquire)){SetLastError(error);return 0;}
        try{
            if(allowed==-3||allowed==-4){
                if(GetCurrentThreadId()==self->facing_thread_){
                    wuwa_root_direction::control.disarm();
                    if(allowed==-3&&self->prepared_&&!self->faulted_&&wuwa_body_facing::bridge.managed_render_scope(pawn))
                        result=wuwa_root_direction::control.arm(pawn,static_cast<int>(forward))?1:0;
                }
                SetLastError(error);return result;
            }
            if(allowed==-2){
                result=self->prepared_&&!self->faulted_&&GetCurrentThreadId()==self->facing_thread_&&
                    wuwa_body_facing::bridge.managed_render_scope(pawn)?1:0;
                SetLastError(error);return result;
            }
            if(GetCurrentThreadId()!=self->facing_thread_)++self->thread_rejected_;
            if(self->prepared_&&!self->faulted_&&GetCurrentThreadId()==self->facing_thread_){
                const wuwa_body_intent::Sample intent{forward,right,world_x,world_y};
                result=wuwa_body_facing::bridge.managed_query(pawn,allowed==1,&intent);
                if(result&131072){
                    uintptr_t root{};std::array<float,4> quat{};float yaw{};
                    if(wuwa_anchor::copy(pawn+0x1a0,&root,sizeof(root))&&wuwa_anchor::copy(root+0x1e0,&quat,sizeof(quat))&&wuwa_body_move_policy::yaw(quat,yaw))
                        result=65536|static_cast<int>(std::lround((std::remainder(yaw,360.0f)+180.0f)*100.0f));
                    else result=0;
                }
                if(wuwa_body_facing::bridge.managed_owner(pawn))result|=262144;
            }
        }catch(...){self->faulted_=true;result=0;}
        SetLastError(error);return result;
    }
    static void __cdecl observe_callback(uintptr_t pawn,int result,int error){
        auto* self=instance_;const auto saved=GetLastError();
        try{
            if(error){self->faulted_=true;++self->exceptions_;}
            else if(result>=3100&&result<=3103)++self->offset_events_[static_cast<size_t>(result-3100)];
            else if(result==1){++self->writes_;wuwa_settings::diagnostics.facing_write=GetTickCount64();}
            else if(result>=100){
                if(wuwa_body_facing::bridge.managed_owner(pawn)){
                    if(result<200){++self->missing_calls_;self->missing_mask_=result-100;}
                    else{++self->gate_calls_;self->gate_mask_=result-200;}
                }
            }
            else{++self->identity_calls_;self->enabled_=result==2;
                if(wuwa_body_facing::bridge.managed_owner(pawn)){
                    ++self->owned_calls_;DWORD expected{};(void)self->facing_thread_.compare_exchange_strong(expected,GetCurrentThreadId());
                }
            }
        }catch(...){self->faulted_=true;}
        SetLastError(saved);
    }
    static void assemblies(void* assembly,void* context){
        auto& pair=*static_cast<std::pair<Bridge*,std::array<void*,3>>*>(context);auto* self=pair.first;
        ++self->assembly_callbacks_;
        auto* image=self->mono<void*>("mono_assembly_get_image",assembly);
        const char* name=image?self->mono<const char*>("mono_image_get_name",image):nullptr;if(!name)return;
        std::string_view leaf{name};const auto slash=leaf.find_last_of("/\\");if(slash!=std::string_view::npos)leaf.remove_prefix(slash+1);
        if(self->assembly_name_count_<self->assembly_names_.size())self->assembly_names_[self->assembly_name_count_++]=leaf.substr(0,96);
        const auto record=[&](size_t i){if(pair.second[i]&&pair.second[i]!=image)self->duplicate_assembly_=true;pair.second[i]=image;};
        if(leaf=="Aki.Game"||leaf=="Aki.Game.dll")record(0);
        if(leaf=="Aki.Core"||leaf=="Aki.Core.dll")record(1);
        if(leaf=="UnrealEngine"||leaf=="UnrealEngine.dll")record(2);
    }
    void bind_assemblies(void* helper_image){
        const auto lookup=[this](const char* name){
#ifdef WUWA_SIDE_FIXTURE
            if(fixture_api_)return fixture_api_(name);
#endif
            return GetProcAddress(runtime_,name);
        };
        wuwa_managed_context::bind(lookup,helper_image,mono<void*>("mono_domain_get"),assembly_images_);
    }
    static bool hash_matches(const std::filesystem::path& path,const char* expected){
        std::ifstream file(path,std::ios::binary);if(!file)return false;capture::Hash hash;std::array<unsigned char,65536> bytes{};
        while(file){file.read(reinterpret_cast<char*>(bytes.data()),bytes.size());const auto count=file.gcount();if(count>0)hash.add(bytes.data(),static_cast<size_t>(count));}
        return file.eof()&&hash.finish()==expected;
    }
    std::string compatibility_text(void* text){
        if(!text)return "Managed compatibility result missing";
        const auto handle=mono<uint32_t>("mono_gchandle_new",text,1);
        if(!handle)return "Managed compatibility exception";
        try{
            auto* pinned=mono<void*>("mono_gchandle_get_target",handle);
            const auto length=mono<int32_t>("mono_string_length",pinned);
            const auto* chars=mono<const wchar_t*>("mono_string_chars",pinned);
            const auto message=chars&&length>=0?capture::utf8(std::wstring(chars,static_cast<size_t>(std::min(length,4096)))):"Managed compatibility exception";
            mono<void>("mono_gchandle_free",handle);return message;
        }catch(...){mono<void>("mono_gchandle_free",handle);throw;}
    }
    int verify_game_contract(bool audit_known38,bool view=false){
        (view?view_stage_:stage_)="VERIFY_GAME_CONTRACT";
        auto& error=view?view_error_:compatibility_error_;
        if(compatibility_guids_[0].empty())compatibility_guids_=assembly_guids_;
        else if(compatibility_guids_!=assembly_guids_){error="Assembly set changed during contract verification";return -1;}
        const auto file=view?directory_/wuwa_managed_cache::directory(L"managed-view-",view_helper_sha256)/L"WuWaCamera.ManagedViewGuard.dll":directory_/wuwa_managed_cache::directory(L"managed-facing-",helper_sha256)/L"WuWaCamera.ManagedFacing.dll";
        auto*& cached_image=view?view_helper_image_:facing_helper_image_;
        void* image=cached_image;
        if(!image){
            if(!hash_matches(file,view?view_helper_sha256:helper_sha256)){error="Compatibility helper fingerprint mismatch";return -1;}
            const auto path=file.u8string();auto* domain=mono<void*>("mono_domain_get");
            auto* assembly=mono<void*>("mono_domain_assembly_open",domain,reinterpret_cast<const char*>(path.c_str()));
            image=assembly?mono<void*>("mono_assembly_get_image",assembly):nullptr;
            if(image){bind_assemblies(image);cached_image=image;}
        }
        auto* klass=image?mono<void*>("mono_class_from_name",image,"WuWaCamera","ManagedCompatibility"):nullptr;
        auto* verify=klass?mono<void*>("mono_class_get_method_from_name",klass,audit_known38?"PollBaseline38":"Poll",0):nullptr;
        if(!verify||!signature(verify,false,{},0x0e)){error="Compatibility entrypoint missing";return -1;}
        void* exception{};auto* result=mono<void*>("mono_runtime_invoke",verify,static_cast<void*>(nullptr),static_cast<void**>(nullptr),&exception);
        if(exception){error="Managed compatibility entrypoint failed";return -1;}
        const auto status=compatibility_text(result);
        if(status=="WAIT"){(view?view_stage_:stage_)="WAIT_FOR_GAME_CONTRACT";sync_diagnostics();return 0;}
        if(status!="PASS"){error=status;sync_diagnostics();return -1;}
        error.clear();
        if(view)view_compatibility_verified_=true;
        else{compatibility_verified_=true;assembly_profile_=wuwa_client::update38()?"AUTO_VERIFIED_CAPABILITIES_38":"AUTO_VERIFIED_GAME_CONTRACT";}
        sync_diagnostics();
        return 1;
    }
    void sync_diagnostics() const {
        const bool facing_ready=prepared_.load(std::memory_order_acquire)&&facing_active_.load(std::memory_order_acquire)&&!faulted_.load(std::memory_order_acquire);
        const bool view_ready=view_prepared_.load(std::memory_order_acquire)&&view_active_.load(std::memory_order_acquire)&&!view_faulted_.load(std::memory_order_acquire);
        const bool facing_ok=facing_ready&&!facing_disabled_;
        const bool view_ok=view_ready&&!view_disabled_&&!runtime_faulted_;
        const bool facing_wait=!facing_disabled_&&!facing_ok&&compatibility_error_.empty()&&!faulted_.load(std::memory_order_acquire);
        const bool view_wait=!runtime_faulted_&&!view_disabled_&&!view_ok&&view_error_.empty()&&!view_faulted_.load(std::memory_order_acquire);
        wuwa_settings::diagnostics.set_facing(facing_ok,facing_wait,stage_,compatibility_error_,assembly_profile_,exceptions_,facing_disabled_);
        wuwa_settings::diagnostics.set_view(view_ok,view_wait,runtime_faulted_?stage_:view_stage_,view_error_,view_ok?view_capabilities_:"",view_exceptions_,view_disabled_);
    }
    bool signature(void* method,bool instance,std::initializer_list<int> types,int return_type=1){
        auto* sig=mono<void*>("mono_method_signature",method);
        if(!sig||!!mono<int>("mono_signature_is_instance",sig)!=instance||
           mono<uint32_t>("mono_signature_get_param_count",sig)!=types.size()||
           mono<int>("mono_type_get_type",mono<void*>("mono_signature_get_return_type",sig))!=return_type)return false;
        void* iter{};for(int type:types){auto* param=mono<void*>("mono_signature_get_params",sig,&iter);if(!param||mono<int>("mono_type_get_type",param)!=type)return false;}return true;
    }
    bool signature_byref(void* method,bool instance,std::initializer_list<int> types,std::initializer_list<bool> byref,int return_type=1){
        auto* sig=mono<void*>("mono_method_signature",method);
        if(!sig||!!mono<int>("mono_signature_is_instance",sig)!=instance||
           mono<uint32_t>("mono_signature_get_param_count",sig)!=types.size()||types.size()!=byref.size()||
           mono<int>("mono_type_get_type",mono<void*>("mono_signature_get_return_type",sig))!=return_type)return false;
        void* iter{};auto br=byref.begin();
        for(int type:types){
            auto* param=mono<void*>("mono_signature_get_params",sig,&iter);
            if(!param||mono<int>("mono_type_get_type",param)!=type||!!mono<int>("mono_type_is_byref",param)!=*br++)return false;
        }
        return true;
    }
    void* compiled(void* method,int& size,int min_size=32){
        auto* code=mono<void*>("mono_compile_method",method);
        auto* info=code?mono<void*>("mono_jit_info_table_find",mono<void*>("mono_domain_get"),code):nullptr;
        if(!info||mono<void*>("mono_jit_info_get_method",info)!=method||mono<void*>("mono_jit_info_get_code_start",info)!=code)return nullptr;
        size=mono<int>("mono_jit_info_get_code_size",info);return size>=min_size&&size<=0x10000?code:nullptr;
    }
    static int __cdecl view_query(uintptr_t pawn,uintptr_t controller,float pitch,float yaw,float roll,float dt,float* p,float* y,float* r){
        const auto error=GetLastError();int result{};
        if(!instance_->view_active_.load(std::memory_order_acquire)){SetLastError(error);return 0;}
        try{result=wuwa_shoulder_zoom::control.limit(pawn,controller,pitch,yaw,roll,dt,p,y,r,GetTickCount64());
            if(!result)result=wuwa_view_guard::guard.apply(pawn,controller,pitch,yaw,roll,dt,p,y,r);}
        catch(...){instance_->view_faulted_=true;wuwa_view_guard::guard.ready=false;++instance_->view_exceptions_;}
#ifdef WUWA_ACTION_POSE_TRACE
        // Input locks must not starve the motion observer during an owned first-person stunt.
        const auto view=wuwa_render_witness::bus.read();
        if(result==1||(view.pawn==pawn&&view.asset_family==78&&view.mode==3&&view.first_person_output))
            wuwa_action_signals::observer.poll(pawn,controller,GetTickCount64());
#endif
        SetLastError(error);return result;
    }
    static int __cdecl shoulder_query(uintptr_t pawn,uintptr_t controller,const wuwa_shoulder_action::Input* sample,float* p,float* y){
        const auto error=GetLastError();
        if(!instance_->view_active_.load(std::memory_order_acquire)){SetLastError(error);return 0;}
        const int result=sample?wuwa_shoulder_action::control.sample(pawn,controller,*sample,p,y,GetTickCount64()):0;
        SetLastError(error);return result;
    }
    static int __cdecl cinema_query(int operation,uintptr_t pawn,uintptr_t controller,float* fstop,float* distance,float* amount,float* radius){
        using namespace wuwa_settings;
        if(operation==1||operation==2){
            instance_->cinema_owner_thread_=operation==1?GetCurrentThreadId():0;
            idle_cinema_managed_owned=operation==1;return 0;
        }
        if(operation==3){idle_cinema_activity=wuwa_idle_showcase::clock_us();return 0;}
        if(!idle_cinema_dof_active||idle_cinema_frame_activity!=idle_cinema_activity)return -1;
        const auto now=wuwa_idle_showcase::clock_us(), frame=idle_cinema_frame_us.load();
        const auto cfg=store.get();
        if(now<frame||now-frame>125000||!cfg.enable_shoulder||!cfg.shoulder_idle_cinema)return -1;
        if(pawn!=idle_cinema_pawn||controller!=idle_cinema_controller)return 0;
        const auto input=wuwa_shoulder_action::control.cinema(pawn,controller,GetTickCount64());
        if(!input.valid||input.hard||!input.idle||input.activity)return -1;
        *fstop=idle_cinema_dof_fstop;*distance=idle_cinema_dof_distance;
        *amount=idle_cinema_dof_blur_amount;*radius=idle_cinema_dof_blur_radius;
        return 1;
    }
    void release_stale_cinema(){
        using namespace wuwa_settings;
        if(!idle_cinema_managed_owned||GetCurrentThreadId()!=cinema_owner_thread_)return;
        const auto now=wuwa_idle_showcase::clock_us(),frame=idle_cinema_frame_us.load();
        if(idle_cinema_dof_active&&idle_cinema_frame_activity==idle_cinema_activity&&now>=frame&&now-frame<=125000)return;
        auto* release=cinema_release_.load();
        if(!release||!mono<void*>("mono_thread_current"))return;
        void* exception{};
        (void)mono<void*>("mono_runtime_invoke",release,static_cast<void*>(nullptr),static_cast<void**>(nullptr),&exception);
    }
    static int __cdecl sensory_query(uintptr_t pawn,uintptr_t controller,wuwa_fp_sensory::Frame* frame) noexcept {
        if(!instance_->view_active_||instance_->view_faulted_)return -1;
        try{
            using namespace wuwa_fp_sensory;
            const int state=mailbox.read(pawn,controller,GetTickCount64(),*frame);
            if(state!=1)return state;
            const auto settings=wuwa_settings::store.active();
            if(!settings.enable_first_person)return -1;
            if(!settings.fp_autofocus_dof_enabled)frame->flags&=~autofocus;
            if(!settings.fp_listener_at_eye)frame->flags&=~listener_at_eye;
            if(!panini_allowed())frame->flags&=~panini;
            frame->focus_strength=settings.fp_autofocus_dof_strength;
            frame->panini_strength=settings.fp_panini_strength;
            return (frame->flags&consumers)?1:-1;
        }catch(...){return -1;}
    }
    static void __cdecl sensory_notice(int owned,const char* message) noexcept {
        if(owned>=0){
            instance_->sensory_owner_thread_=owned?GetCurrentThreadId():0;
            wuwa_fp_sensory::mailbox.managed_owned=owned!=0;
        }
        if(message)try{
            std::ostringstream json;json<<std::quoted(message);wuwa_log::sink.write(wuwa_log::Topic::sensory,json.str());
        }catch(...){OutputDebugStringA("WuWaCamera: sensory log formatting failed\n");}
    }
    void release_stale_sensory(){
        using namespace wuwa_fp_sensory;
        if(!mailbox.managed_owned||GetCurrentThreadId()!=sensory_owner_thread_)return;
        if(view_active_&&!view_faulted_&&mailbox.current(GetTickCount64())&&wuwa_settings::store.get().enable_first_person)return;
        auto* release=sensory_release_.load();
        if(!release||!mono<void*>("mono_thread_current"))return;
        void* exception{};
        (void)mono<void*>("mono_runtime_invoke",release,static_cast<void*>(nullptr),static_cast<void**>(nullptr),&exception);
        if(exception)OutputDebugStringA("WuWaCamera: sensory cleanup invocation failed\n");
    }
    static void __cdecl view_observe(int result){
        const auto error=GetLastError();if(result==1){++instance_->view_writes_;wuwa_settings::diagnostics.view_write=GetTickCount64();}
        else if(result==2){++instance_->view_follow_writes_;wuwa_settings::diagnostics.facing_write=GetTickCount64();}
        else if(result>100&&result<=163){++instance_->view_follow_gates_;instance_->view_follow_gate_mask_=result-100;for(size_t i=0;i<6;++i)if((result-100)&(1<<i))++instance_->view_follow_gate_counts_[i];}
        else if(result==4)++instance_->view_follow_denied_;
        else if(result==5)++instance_->sprint_blocked_;
        else if(result==6)++instance_->sprint_passed_;
        else if(result==7)++instance_->sprint_errors_;
        else if(result==8)++instance_->sprint_released_;
        else if(result==9)++instance_->backward_commands_blocked_;
        else if(result==10)++instance_->commands_passed_;
        else if(result==11)++instance_->command_errors_;
        else if(result==12)++instance_->surface_errors_;
        else if(result==13){++instance_->gravity_writes_;wuwa_settings::diagnostics.facing_write=GetTickCount64();}
        else if(result==14)++instance_->gravity_denied_;
        else if(result==15)++instance_->gravity_errors_;
        else if(result==16)++instance_->water_actor_errors_;
        else if(result==20)++instance_->view_idle_holds_;
        else if(result==21)++instance_->view_input_samples_;
        else if(result==22)++instance_->view_hold_resets_;
        else if(result==23)++instance_->anim_rate_writes_;
        else if(result==24)++instance_->anim_rate_restores_;
        else if(result==25)++instance_->anim_pose_frames_;
        else if(result==26)++instance_->anim_pose_repeats_;
        else if(result==27)++instance_->anim_full_rate_entries_;
        else if(result==28)++instance_->anim_rate_errors_;
        else if(result==29)instance_->anim_rate_active_=true;
        else if(result==30)instance_->anim_rate_active_=false;
        else if(result==31)++instance_->dynamic_fov_sample_errors_;
        else if(result==32)++instance_->reverse_sprint_entries_;
        else if(result==33)++instance_->reverse_sprint_exits_;
        else if(result==34)++instance_->reverse_sprint_errors_;
        else if(result==35)++instance_->reverse_sprint_samples_;
        else if(result==36)++instance_->independent_look_errors_;
        else if(result==38)++instance_->zoom_capability_errors_;
        else if(result==39)++instance_->shoulder_capability_errors_;
        else if(result==41)++instance_->view_exceptions_;
        else if(result==-2)++instance_->form_exceptions_;
        else if(result<0){instance_->view_faulted_=true;wuwa_view_guard::guard.ready=false;++instance_->view_exceptions_;}
        SetLastError(error);
    }
    static int __cdecl view_follow(uintptr_t pawn,uintptr_t controller,float requested,float dt,int complete){
        const auto error=GetLastError();int result{};float actual{};
        if(!instance_->view_active_.load(std::memory_order_acquire)){SetLastError(error);return 0;}
        try{
            if(complete==43){
                result=wuwa_panel_cursor::control.consumes_actions()?1:0;
            }else if(complete==42){
                wuwa_panel_cursor::control.look_owner.store(controller);
            }else if(complete==41){
                // Retire a released closing click even if it produced no game action.
                (void)wuwa_panel_cursor::control.consumes_actions();
                result=wuwa_panel_cursor::control.active()?1:0;
            }else if(complete==40){
                if(!wuwa_settings::store.get().gamepad_cycle_view||!wuwa_settings::gamepad_cycle_allowed.load(std::memory_order_acquire))result=0;
                else{if(requested>=0.5f)wuwa_settings::gamepad_cycle_requests.store(1,std::memory_order_release);result=1;}
            }else if(complete==39){
                result=requested<-0.5f?wuwa_shoulder_zoom::control.can_quick_adjust(pawn,controller,GetTickCount64()):
                    wuwa_shoulder_zoom::control.adjust(pawn,controller,requested,dt,GetTickCount64());
            }else if(complete==38){
                if(std::isfinite(requested)&&requested>0&&requested<100000&&std::isfinite(dt)&&dt>=0&&dt<100000&&wuwa_view_guard::guard.follow(pawn,controller,0,.016f,2,actual)==1){
                    instance_->reverse_sprint_target_speed_=requested;instance_->reverse_sprint_actual_speed_=dt;result=1;
                }
            }else result=complete==37?(wuwa_view_guard::guard.follow(pawn,controller,requested,dt,2,actual)==1&&wuwa_body_facing::bridge.consume_sprint(pawn)?1:0):
            complete==36?0: // The installed helper asks before sampling the retired sprint FOV.
            complete==35?wuwa_swim_surface::state.origin(pawn,controller,requested,dt,GetTickCount64()):
            (complete==33||complete==34)?wuwa_swim_surface::state.sample(pawn,controller,requested,dt,complete==33,GetTickCount64()):
            complete==32?wuwa_shoulder_zoom::control.sample(pawn,controller,requested,dt,GetTickCount64()):wuwa_view_guard::guard.follow(pawn,controller,requested,dt,complete,actual);
            if(complete==1&&result==1)wuwa_body_facing::bridge.synchronize_view_turn(pawn,actual);}
        catch(...){instance_->view_faulted_=true;wuwa_view_guard::guard.ready=false;++instance_->view_exceptions_;}
        SetLastError(error);return result;
    }
    static int __cdecl view_form(uintptr_t pawn,uintptr_t controller,uintptr_t mesh,int visible){
        const auto error=GetLastError();int result{};
        if(!instance_->view_active_.load(std::memory_order_acquire)){SetLastError(error);return 0;}
        try{result=visible==18?wuwa_view_guard::guard.animation_scope(pawn,controller,mesh):
            visible==16?wuwa_swim_surface::state.water_actor(pawn,controller,mesh,GetTickCount64()):wuwa_form_mesh::state.observe(pawn,controller,mesh,visible,instance_->base_);}catch(...){++instance_->form_exceptions_;}
        if(visible==16)instance_->observe_hud(false);
        SetLastError(error);return result;
    }
    void prepare_view(void* game,void* engine,void* domain){
#ifdef WUWA_SIDE_FIXTURE
        if(fixture_view_preparer_){fixture_view_preparer_(game,domain);return;}
#endif
        view_stage_="COMPILE_CAMERA_TRANSFORM";
        auto* klass=mono<void*>("mono_class_from_name",game,"","FightCameraLogicComponent");
        auto* method=klass?mono<void*>("mono_class_get_method_from_name",klass,"UpdateActorTransform",1):nullptr;
        if(!method||!signature(method,true,{0x0c}))throw std::runtime_error("Camera transform signature changed");
        auto* target=compiled(method,view_size_);if(!target)throw std::runtime_error("Camera transform JIT identity changed");
        auto* sprint_class=mono<void*>("mono_class_from_name",game,"","CharacterUnifiedStateComponent");
        auto* sprint=sprint_class?mono<void*>("mono_class_get_method_from_name",sprint_class,"SprintPress",0):nullptr;
        if(!sprint||!signature(sprint,true,{}))throw std::runtime_error("Sprint press signature changed");
        int sprint_size{};auto* sprint_target=compiled(sprint,sprint_size);if(!sprint_target)throw std::runtime_error("Sprint JIT identity changed");
        auto* input_class=mono<void*>("mono_class_from_name",game,"","CharacterInputComponent");
        auto* command=input_class?mono<void*>("mono_class_get_method_from_name",input_class,"GetCommand",2):nullptr;
        if(!command||!signature(command,true,{0x0c,0x12},0x12))throw std::runtime_error("Input command signature changed");
        int command_size{};auto* command_target=compiled(command,command_size);if(!command_target)throw std::runtime_error("Input command JIT identity changed");
        view_stage_="VERIFY_VIEW_HELPER";
        void* image=view_helper_image_;
        if(!image){
            const auto file=directory_/wuwa_managed_cache::directory(L"managed-view-",view_helper_sha256)/L"WuWaCamera.ManagedViewGuard.dll";
            if(!hash_matches(file,view_helper_sha256))throw std::runtime_error("View helper hash changed");
            const auto path=file.u8string();auto* assembly=mono<void*>("mono_domain_assembly_open",domain,reinterpret_cast<const char*>(path.c_str()));
            image=assembly?mono<void*>("mono_assembly_get_image",assembly):nullptr;
            if(image){bind_assemblies(image);view_helper_image_=image;}
        }
        auto* helper=image?mono<void*>("mono_class_from_name",image,"WuWaCamera","ManagedViewGuard"):nullptr;
        auto find=[&](const char* name,int n){return helper?mono<void*>("mono_class_get_method_from_name",helper,name,n):nullptr;};
        auto* init=find("Initialize",4);auto* set=find("SetOriginal",1);auto* transform=find("Transform",2);
        auto* init_shoulder=find("InitializeShoulder",1);
        auto* init_cinema=find("InitializeCinema",1);
        auto* sprint_set=find("SetSprintOriginal",1);auto* sprint_entry=find("Sprint",1);
        auto* command_set=find("SetCommandOriginal",1);auto* command_entry=find("Command",3);
        if(!init||!set||!transform||!init_shoulder||!signature(init_shoulder,false,{0x18})||!sprint_set||!sprint_entry||!command_set||!command_entry||!signature(transform,false,{0x1c,0x0c})||!signature(sprint_entry,false,{0x1c})||!signature(command_entry,false,{0x1c,0x0c,0x1c},0x1c))throw std::runtime_error("View helper contract changed");
        uintptr_t query=reinterpret_cast<uintptr_t>(&view_query),observe=reinterpret_cast<uintptr_t>(&view_observe),follow=reinterpret_cast<uintptr_t>(&view_follow),form=reinterpret_cast<uintptr_t>(&view_form);void* args[]{&query,&observe,&follow,&form};void* exception{};
        view_stage_="INITIALIZE_VIEW_HELPER";(void)mono<void*>("mono_runtime_invoke",init,static_cast<void*>(nullptr),args,&exception);
        if(exception)throw std::runtime_error("View helper initialization: "+wuwa_immersive_hud::bridge.describe(runtime_,exception));
        uintptr_t shoulder=reinterpret_cast<uintptr_t>(&shoulder_query);void* shoulder_args[]{&shoulder};
        (void)mono<void*>("mono_runtime_invoke",init_shoulder,static_cast<void*>(nullptr),shoulder_args,&exception);
        if(exception)throw std::runtime_error("Shoulder helper initialization failed");
        if(init_cinema&&signature(init_cinema,false,{0x18})){
            uintptr_t cinema=reinterpret_cast<uintptr_t>(&cinema_query);void* cinema_args[]{&cinema};
            void* cinema_exception{};
            (void)mono<void*>("mono_runtime_invoke",init_cinema,static_cast<void*>(nullptr),cinema_args,&cinema_exception);
            auto* release=find("ReleaseCinema",0);
            if(!cinema_exception&&release&&signature(release,false,{}))cinema_release_=release;
        }
        auto* init_sensory=find("InitializeSensory",2);auto* release_sensory=find("ReleaseSensory",0);
        if(init_sensory&&release_sensory&&signature(init_sensory,false,{0x18,0x18})&&signature(release_sensory,false,{})){
            uintptr_t read=reinterpret_cast<uintptr_t>(&sensory_query),notice=reinterpret_cast<uintptr_t>(&sensory_notice);
            void* sensory_args[]{&read,&notice};void* sensory_exception{};
            (void)mono<void*>("mono_runtime_invoke",init_sensory,static_cast<void*>(nullptr),sensory_args,&sensory_exception);
            if(!sensory_exception)sensory_release_=release_sensory;
            else sensory_notice(-1,"[FP_Sensory] initialization unavailable");
        }
        auto* capabilities=find("CompatibilityReport",0);
        if(!capabilities||!signature(capabilities,false,{},0x0e))throw std::runtime_error("View capability report contract changed");
        auto* capability_text=mono<void*>("mono_runtime_invoke",capabilities,static_cast<void*>(nullptr),static_cast<void**>(nullptr),&exception);
        if(exception)throw std::runtime_error("View capability report failed");
        view_capabilities_=compatibility_text(capability_text);
#ifdef WUWA_ACTION_POSE_TRACE
        wuwa_action_signals::observer.prepare(runtime_,image);
#endif
        int size{};auto* code=compiled(transform,size);if(!code)throw std::runtime_error("View helper JIT identity changed");
        view_stage_="PREPARE_VIEW_DETOUR";
        if(!view_hook_.create_disabled(target,code))throw std::runtime_error("View detour preparation failed");
        uintptr_t trampoline=reinterpret_cast<uintptr_t>(view_hook_.original<void*>());void* original_args[]{&trampoline};
        (void)mono<void*>("mono_runtime_invoke",set,static_cast<void*>(nullptr),original_args,&exception);
        if(exception){view_hook_.reset();throw std::runtime_error("View managed calli preparation failed");}
        int sprint_helper_size{};auto* sprint_code=compiled(sprint_entry,sprint_helper_size);if(!sprint_code)throw std::runtime_error("Sprint helper JIT identity changed");
        if(!sprint_hook_.create_disabled(sprint_target,sprint_code))throw std::runtime_error("Sprint detour preparation failed");
        uintptr_t sprint_trampoline=reinterpret_cast<uintptr_t>(sprint_hook_.original<void*>());void* sprint_args[]{&sprint_trampoline};
        (void)mono<void*>("mono_runtime_invoke",sprint_set,static_cast<void*>(nullptr),sprint_args,&exception);
        if(exception){sprint_hook_.reset();throw std::runtime_error("Sprint managed calli preparation failed");}
        int command_helper_size{};auto* command_code=compiled(command_entry,command_helper_size);if(!command_code)throw std::runtime_error("Input command helper JIT identity changed");
        if(!command_hook_.create_disabled(command_target,command_code))throw std::runtime_error("Input command detour preparation failed");
        uintptr_t command_trampoline=reinterpret_cast<uintptr_t>(command_hook_.original<void*>());void* command_args[]{&command_trampoline};
        (void)mono<void*>("mono_runtime_invoke",command_set,static_cast<void*>(nullptr),command_args,&exception);
        if(exception){command_hook_.reset();throw std::runtime_error("Input command managed calli preparation failed");}
        command_method_=reinterpret_cast<uintptr_t>(command_target);command_helper_=reinterpret_cast<uintptr_t>(command_code);
        sprint_method_=reinterpret_cast<uintptr_t>(sprint_target);sprint_helper_=reinterpret_cast<uintptr_t>(sprint_code);
        view_method_=reinterpret_cast<uintptr_t>(target);view_helper_=reinterpret_cast<uintptr_t>(code);
        if(!sprint_hook_.safe_enable())throw std::runtime_error("Sprint detour enable failed");
        if(!command_hook_.safe_enable()){(void)sprint_hook_.safe_disable();throw std::runtime_error("Input command detour enable failed");}
        if(!view_hook_.safe_enable()){(void)command_hook_.safe_disable();(void)sprint_hook_.safe_disable();throw std::runtime_error("View detour enable failed");}
        try {
            auto* dist_type=mono<void*>("mono_class_from_name",game,"CSharpScript.Game.Ui","InputDistributeController");
            auto* dist_target_m=dist_type?mono<void*>("mono_class_get_method_from_name",dist_type,"InputAction",2):nullptr;
            auto* filter_entry=find("FilterInputAction",3);
            auto* filter_set=find("SetInputActionOriginal",1);
            if(dist_target_m&&filter_entry&&filter_set&&signature(dist_target_m,true,{0x0e,0x02},0x02)&&
               signature(filter_entry,false,{0x1c,0x0e,0x02},0x02)&&signature(filter_set,false,{0x18},0x01)){
                int dist_size{},filter_size{};
                auto* dist_code=compiled(dist_target_m,dist_size);
                auto* filter_code=compiled(filter_entry,filter_size);
                if(dist_code&&filter_code){
                    if(input_action_hook_.create_disabled(dist_code,filter_code)){
                        uintptr_t ia_trampoline=reinterpret_cast<uintptr_t>(input_action_hook_.original<void*>());
                        void* ia_args[]{&ia_trampoline};
                        void* ia_exc{};
                        (void)mono<void*>("mono_runtime_invoke",filter_set,static_cast<void*>(nullptr),ia_args,&ia_exc);
                        if(ia_exc||!input_action_hook_.safe_enable())input_action_hook_.reset();
                    }
                }
            }
        }catch(...){input_action_hook_.reset();}
        if(engine){
            try {
                auto* statics_type=mono<void*>("mono_class_from_name",engine,"UnrealEngine","UGameplayStatics");
                auto* proj_target_m=statics_type?mono<void*>("mono_class_get_method_from_name",statics_type,"D_ProjectWorldToScreen",4):nullptr;
                auto* proj_entry=find("ProjectWorldToScreenDetour",4);
                auto* proj_set=find("SetProjectWorldToScreenOriginal",1);
                if(proj_target_m&&proj_entry&&proj_set&&
                   signature_byref(proj_target_m,false,{0x12,0x11,0x11,0x02},{false,true,true,false},0x02)&&
                   signature_byref(proj_entry,false,{0x1c,0x11,0x11,0x02},{false,true,true,false},0x02)&&
                   signature(proj_set,false,{0x18},0x01)){
                    int proj_size{},helper_proj_size{};
                    auto* proj_code=compiled(proj_target_m,proj_size,16);
                    auto* helper_proj_code=compiled(proj_entry,helper_proj_size,16);
                    if(proj_code&&helper_proj_code){
                        if(project_hook_.create_disabled(proj_code,helper_proj_code)){
                            uintptr_t proj_trampoline=reinterpret_cast<uintptr_t>(project_hook_.original<void*>());
                            void* proj_args[]{&proj_trampoline};
                            void* proj_exc{};
                            (void)mono<void*>("mono_runtime_invoke",proj_set,static_cast<void*>(nullptr),proj_args,&proj_exc);
                            if(proj_exc||!project_hook_.safe_enable())project_hook_.reset();
                        }
                    }
                }
                sensory_notice(-1,project_hook_?"[FP_Sensory][Panini] project_hook active":"[FP_Sensory][Panini] project_hook skipped");
            }catch(...){project_hook_.reset();sensory_notice(-1,"[FP_Sensory][Panini] project_hook faulted");}
        }
        view_active_.store(true,std::memory_order_release);
        view_disabled_=false;
        wuwa_view_guard::guard.ready=true;
        view_stage_="READY_PENDING_NEAR_EYE_SCOPE";
    }
    void prepare(){
        if(runtime_faulted_||!live_world_admitted_.load(std::memory_order_acquire))return;
        const auto cfg=wuwa_settings::store.get();
        const bool want_facing=cfg.enable_first_person;
        const bool want_view=cfg.enable_first_person||cfg.enable_shoulder;
        const bool want_hud=cfg.immersive_hud||(cfg.enable_shoulder&&cfg.shoulder_idle_cinema&&wuwa_settings::idle_cinema_hud_wanted);
        const bool want_hud_or_proj=want_hud||want_view;
        if(want_hud_or_proj&&hud_game_image_.load(std::memory_order_acquire))observe_hud(true);
        const bool need_view=want_view&&!view_prepared_.load(std::memory_order_acquire)&&!view_faulted_.load(std::memory_order_acquire);
        const bool need_facing=want_facing&&!prepared_.load(std::memory_order_acquire)&&!faulted_.load(std::memory_order_acquire);
        const bool need_hud_discovery=want_hud_or_proj&&!hud_game_image_.load(std::memory_order_acquire);
        if(!need_view&&!need_facing&&!need_hud_discovery){
            std::unique_lock lock(mutex_,std::try_to_lock);
            if(lock.owns_lock()){
                bool diag_changed=false;
                if(!want_facing&&!prepared_.load(std::memory_order_acquire)&&!faulted_.load(std::memory_order_acquire)&&(!facing_disabled_||std::strcmp(stage_,"DISABLED_BY_USER")!=0)){
                    facing_disabled_=true;stage_="DISABLED_BY_USER";diag_changed=true;
                }
                if(!want_view&&!view_prepared_.load(std::memory_order_acquire)&&!view_faulted_.load(std::memory_order_acquire)&&(!view_disabled_||std::strcmp(view_stage_,"DISABLED_BY_USER")!=0)){
                    view_disabled_=true;view_stage_="DISABLED_BY_USER";diag_changed=true;
                }
                if(diag_changed||faulted_||view_faulted_)sync_diagnostics();
            }
            return;
        }
        std::scoped_lock lock(mutex_);const auto now=clock_();
        if(last_prepare_&&now>=last_prepare_&&now-last_prepare_<1000)return;
        last_prepare_=now;if(!first_prepare_)first_prepare_=now;++attempts_;
        stage_="VERIFY_RUNTIME";runtime_=GetModuleHandleW(L"coreclr.dll");
#ifdef WUWA_SIDE_FIXTURE
        if(fixture_api_)runtime_=reinterpret_cast<HMODULE>(1);
#endif
        if(!runtime_)return;
        if(verified_runtime_!=runtime_){
#ifdef WUWA_SIDE_FIXTURE
            const bool fixture=fixture_api_!=nullptr;
#else
            constexpr bool fixture=false;
#endif
            if(!fixture){
                wchar_t path[32768]{};if(!GetModuleFileNameW(runtime_,path,32768))return;
                const auto runtime_hash=wuwa_client::matches(wuwa_client::bilibili_hash)?"0debe7e6ac8d0e23a1f5a11fd494dfe0322ccb47f4b991847245a4d79a46769c":wuwa_client::matches(wuwa_client::global_hash)?"fb7e666a2ae0c7f8be5a3b114c4a897c7f39e7f99dc13b3ab89955258dd08829":"fc205bf3c7baa98a21ab21bcb95b12a0df443eabcfc9aa4455e7ce5864fe41d3";
                if(!hash_matches(path,runtime_hash)&&!(wuwa_client::portable_ready&&wuwa_portable_managed::verify(runtime_))){stage_="RUNTIME_IDENTITY_MISMATCH";runtime_faulted_=true;faulted_=true;sync_diagnostics();return;}
            }
            verified_runtime_=runtime_;
        }
        if(!mono<void*>("mono_thread_current")){stage_="WAIT_FOR_MANAGED_THREAD";return;}
        assembly_mask_=assembly_callbacks_=0;assembly_name_count_=0;duplicate_assembly_=false;
        stage_="WAIT_FOR_ASSEMBLIES";std::pair<Bridge*,std::array<void*,3>> images{this,{}};mono<void>("mono_assembly_foreach",&assemblies,&images);
        for(size_t i=0;i<3;++i)if(images.second[i])assembly_mask_|=1U<<i;
        if(assembly_mask_!=7)return;
        if(duplicate_assembly_||(assembly_images_[0]&&assembly_images_!=images.second)){
            stage_="ASSEMBLY_SET_CHANGED_OR_DUPLICATE";runtime_faulted_=faulted_=view_faulted_=true;wuwa_view_guard::guard.ready=false;sync_diagnostics();return;
        }
        assembly_images_=images.second;
        for(size_t i=0;i<3;++i){const char* guid=mono<const char*>("mono_image_get_guid",images.second[i]);assembly_guids_[i]=guid?guid:"";}
        const auto* assembly_profile=wuwa_managed_profiles::match(assembly_guids_);
        if(!wuwa_managed_profiles::can_verify_game(assembly_guids_,wuwa_client::update38())){stage_="ASSEMBLY_IDENTITY_MISMATCH";runtime_faulted_=true;faulted_=true;sync_diagnostics();return;}
        if(!hud_game_image_.load()){
            hud_require_contract_=wuwa_client::update38()||!assembly_profile;
            hud_game_image_.store(images.second[0]);
        }
        if(assembly_profile)assembly_profile_=assembly_profile->name;
        const bool audit_known38=assembly_profile&&wuwa_client::update38()&&
            GetPrivateProfileIntW(L"Diagnostic",L"ValidateKnown38Contract",0,(directory_.parent_path()/L"WuWaCameraReShade.ini").c_str())==1;
        if(want_hud_or_proj)observe_hud(true);
        auto* domain=mono<void*>("mono_domain_get");
        if(want_view&&!view_prepared_&&!view_faulted_){
            view_disabled_=false;
            try{
                const int compatible=(wuwa_client::update38()||!assembly_profile||audit_known38)?verify_game_contract(audit_known38,true):1;
                if(compatible<0){view_stage_="GAME_CONTRACT_MISMATCH";view_faulted_=true;}
                else if(compatible>0){prepare_view(images.second[0],images.second[2],domain);view_prepared_=true;}
            }catch(const std::exception& error){view_error_=error.what();view_faulted_=true;wuwa_view_guard::guard.ready=false;++view_exceptions_;}
            catch(...){view_error_="Unidentified view helper exception";view_faulted_=true;wuwa_view_guard::guard.ready=false;++view_exceptions_;}
            sync_diagnostics();
        }else if(!want_view&&!view_prepared_&&!view_faulted_){
            view_disabled_=true;view_stage_="DISABLED_BY_USER";sync_diagnostics();
        }
        if(!want_facing&&!prepared_&&!faulted_){
            facing_disabled_=true;stage_="DISABLED_BY_USER";sync_diagnostics();return;
        }
        if(prepared_||faulted_)return;
        facing_disabled_=false;
        try{prepare_facing(images.second[0],domain,wuwa_client::update38()||!assembly_profile||audit_known38,audit_known38);}
        catch(const std::exception& error){compatibility_error_=error.what();faulted_=true;++exceptions_;}
        catch(...){compatibility_error_="Unidentified facing helper exception";faulted_=true;++exceptions_;}
        sync_diagnostics();
    }
    void prepare_facing(void* game,void* domain,bool verify_contract,bool audit_known38){
        if(verify_contract){
            const auto compatible=verify_game_contract(audit_known38);
            if(compatible<0){stage_="GAME_CONTRACT_MISMATCH";faulted_=true;sync_diagnostics();return;}
            if(!compatible)return;
        }
        // Loading/login time never consumes the bounded JIT/detour initialization budget.
        if(initialization_attempts_>=120){stage_="INITIALIZATION_RETRY_EXHAUSTED";faulted_=true;return;}
        ++initialization_attempts_;
        stage_="COMPILE_GAME_INPUT";auto* input_class=mono<void*>("mono_class_from_name",game,"","CharacterInputComponent");
        auto* input_method=input_class?mono<void*>("mono_class_get_method_from_name",input_class,"SetInputFacingFromInputDirect",1):nullptr;
        if(!input_method||!signature(input_method,true,{2})){stage_="FACING_SIGNATURE_MISMATCH";faulted_=true;return;}
        auto* input_code=compiled(input_method,method_size_);
        if(!input_code||method_size_<64||!wuwa_anchor::copy_range(reinterpret_cast<uintptr_t>(input_code),code_.data(),code_.size()))return;
        stage_="VERIFY_HELPER";
        void* image=facing_helper_image_;
        if(!image){
            const auto helper_file=directory_/wuwa_managed_cache::directory(L"managed-facing-",helper_sha256)/L"WuWaCamera.ManagedFacing.dll";
            if(!hash_matches(helper_file,helper_sha256)){faulted_=true;return;}
            const auto helper_utf8=helper_file.u8string();
            stage_="LOAD_HELPER";auto* assembly=mono<void*>("mono_domain_assembly_open",domain,reinterpret_cast<const char*>(helper_utf8.c_str()));
            image=assembly?mono<void*>("mono_assembly_get_image",assembly):nullptr;
            if(image){bind_assemblies(image);facing_helper_image_=image;}
        }
        auto* klass=image?mono<void*>("mono_class_from_name",image,"WuWaCamera","ManagedFacing"):nullptr;
        auto find=[&](const char* name,int count){return klass?mono<void*>("mono_class_get_method_from_name",klass,name,count):nullptr;};
        auto* init=find("Initialize",4);auto* set_original=find("SetOriginal",1);auto* facing=find("Facing",2);
        if(!init||!set_original||!facing||!signature(facing,false,{0x1c,2})){faulted_=true;return;}
        uintptr_t query=reinterpret_cast<uintptr_t>(&query_callback),observe=reinterpret_cast<uintptr_t>(&observe_callback);
        const auto control=(directory_/L"managed-facing-control.txt").wstring();
        auto* control_string=mono<void*>("mono_string_new_utf16",domain,control.c_str(),static_cast<int32_t>(control.size()));
        int32_t process=static_cast<int32_t>(GetCurrentProcessId());void* args[]{&query,&observe,control_string,&process};void* exception{};
        stage_="INITIALIZE_HELPER";(void)mono<void*>("mono_runtime_invoke",init,static_cast<void*>(nullptr),args,&exception);
        if(exception){faulted_=true;++exceptions_;return;}
        int helper_size{};auto* helper_code=compiled(facing,helper_size);if(!helper_code){faulted_=true;return;}
        stage_="PREPARE_MANAGED_DETOUR";
        if(!facing_hook_.create_disabled(input_code,helper_code)){faulted_=true;return;}
        uintptr_t trampoline=reinterpret_cast<uintptr_t>(facing_hook_.original<void*>());void* original_args[]{&trampoline};
        stage_="SET_ORIGINAL_CALLI";(void)mono<void*>("mono_runtime_invoke",set_original,static_cast<void*>(nullptr),original_args,&exception);
        if(exception){faulted_=true;++exceptions_;facing_hook_.reset();return;}
        if(wuwa_client::update38()){
            stage_="PREPARE_38_FACING_OFFSET";
            auto* move_class=mono<void*>("mono_class_from_name",game,"","CharacterMoveComponent");
            auto* method=move_class?mono<void*>("mono_class_get_method_from_name",move_class,"GetUpdateFacingOffset",2):nullptr;
            auto* offset=find("FacingOffset",3);auto* set_offset=find("SetOriginalFacingOffset",1);
            if(!method||!offset||!set_offset||!signature(method,true,{0x0c,0x12})||!signature(offset,false,{0x1c,0x0c,0x1c})){
                faulted_=true;facing_hook_.reset();return;
            }
            int game_size{},offset_size{};auto* game_code=compiled(method,game_size);auto* offset_code=compiled(offset,offset_size);
            if(!game_code||!offset_code){faulted_=true;facing_hook_.reset();return;}
            if(!offset_hook_.create_disabled(game_code,offset_code)){faulted_=true;facing_hook_.reset();return;}
            uintptr_t offset_trampoline=reinterpret_cast<uintptr_t>(offset_hook_.original<void*>());void* offset_args[]{&offset_trampoline};
            (void)mono<void*>("mono_runtime_invoke",set_offset,static_cast<void*>(nullptr),offset_args,&exception);
            if(exception||!offset_hook_.safe_enable()){faulted_=true;offset_hook_.reset();facing_hook_.reset();return;}
        }
        method_address_=reinterpret_cast<uintptr_t>(input_code);helper_address_=reinterpret_cast<uintptr_t>(helper_code);
        wuwa_body_facing::bridge.managed_ready(base_);
        facing_active_.store(true,std::memory_order_release);
        facing_disabled_=false;
        prepared_=true;
        if(!facing_hook_.safe_enable()){prepared_=false;faulted_=true;(void)offset_hook_.safe_disable();}
        else stage_="READY_DISABLED_PENDING_LIVE_ADMISSION";
    }
public:
    inline static constexpr const char* view_helper_sha256="a22243dd1ee8658667179bf6aef4713804f56dcb9e61d02b4807a2f942bbc8e7";
    inline static constexpr const char* helper_sha256="cca874271aeac8c99e4779db333d661420df977c998248e74d32148a18390c12";
    void defer_until_live_world(bool defer){live_world_admitted_.store(!defer,std::memory_order_release);}
    void admit_live_world(){live_world_admitted_.store(true,std::memory_order_release);}
    bool live_world_admitted()const{return live_world_admitted_.load(std::memory_order_acquire);}
    bool needs_poll(bool enable_first_person,bool enable_shoulder,bool enable_hud)const{
        if(runtime_faulted_.load(std::memory_order_acquire))return false;
        const bool want_view=enable_first_person||enable_shoulder;
        if(enable_first_person&&!prepared_.load(std::memory_order_acquire)&&!faulted_.load(std::memory_order_acquire))return true;
        if(want_view&&!view_prepared_.load(std::memory_order_acquire)&&!view_faulted_.load(std::memory_order_acquire))return true;
        if((enable_hud||want_view)&&!wuwa_immersive_hud::bridge.is_prepared()&&!wuwa_immersive_hud::bridge.is_failed())return true;
        return false;
    }
    void reconcile(bool enable_first_person,bool enable_shoulder)noexcept{
        try{
            std::unique_lock lock(mutex_,std::try_to_lock);
            if(!lock.owns_lock())return;
            bool changed=false;
            // Reconcile ManagedFacing (FirstPerson only).
            if(prepared_.load(std::memory_order_acquire)&&!faulted_.load(std::memory_order_acquire)){
                if(enable_first_person){
                    if(!facing_active_.load(std::memory_order_acquire)||facing_disabled_){
                        if(facing_hook_)(void)facing_hook_.safe_enable();
                        if(offset_hook_)(void)offset_hook_.safe_enable();
                        facing_active_.store(true,std::memory_order_release);
                        facing_disabled_=false;
                        stage_="READY_DISABLED_PENDING_LIVE_ADMISSION";
                        changed=true;
                    }
                }else if(facing_active_.load(std::memory_order_acquire)||!facing_disabled_){
                    facing_active_.store(false,std::memory_order_release);
                    wuwa_root_direction::control.disarm();
                    bool any_kept=false,kept=false;
                    if(facing_hook_&&facing_hook_.enabled()){(void)facing_hook_.safe_disable(&kept);any_kept|=kept;}
                    if(offset_hook_&&offset_hook_.enabled()){(void)offset_hook_.safe_disable(&kept);any_kept|=kept;}
                    facing_disabled_=true;
                    stage_=any_kept?"DISABLED_PASSTHROUGH_COEXIST":"DISABLED_UNHOOKED";
                    changed=true;
                }
            }else if(!faulted_.load(std::memory_order_acquire)){
                if(!enable_first_person&&(!facing_disabled_||std::strcmp(stage_,"DISABLED_BY_USER")!=0)){
                    facing_disabled_=true;stage_="DISABLED_BY_USER";changed=true;
                }else if(enable_first_person&&facing_disabled_){
                    facing_disabled_=false;stage_="WAITING_FOR_MANAGED_ROTATION";changed=true;
                }
            }
            // Reconcile ManagedViewGuard (FirstPerson || Shoulder).
            const bool want_view=enable_first_person||enable_shoulder;
            if(view_prepared_.load(std::memory_order_acquire)&&!view_faulted_.load(std::memory_order_acquire)){
                if(want_view){
                    if(!view_active_.load(std::memory_order_acquire)||view_disabled_){
                        if(sprint_hook_)(void)sprint_hook_.safe_enable();
                        if(command_hook_)(void)command_hook_.safe_enable();
                        if(view_hook_)(void)view_hook_.safe_enable();
                        if(input_action_hook_)(void)input_action_hook_.safe_enable();
                        if(project_hook_)(void)project_hook_.safe_enable();
                        view_active_.store(true,std::memory_order_release);
                        wuwa_view_guard::guard.ready=true;
                        view_disabled_=false;
                        view_stage_="READY_PENDING_NEAR_EYE_SCOPE";
                        changed=true;
                    }
                }else if(view_active_.load(std::memory_order_acquire)||!view_disabled_){
                    wuwa_settings::clear_idle_cinema();
                    if(wuwa_settings::idle_cinema_managed_owned||wuwa_fp_sensory::mailbox.managed_owned)return;
                    view_active_.store(false,std::memory_order_release);
                    wuwa_view_guard::guard.ready=false;
                    bool any_kept=false,kept=false;
                    for(auto* h:{&view_hook_,&sprint_hook_,&command_hook_,&input_action_hook_,&project_hook_}){
                        if(*h&&h->enabled()){(void)h->safe_disable(&kept);any_kept|=kept;}
                    }
                    view_disabled_=true;
                    view_stage_=any_kept?"DISABLED_PASSTHROUGH_COEXIST":"DISABLED_UNHOOKED";
                    changed=true;
                }
            }else if(!view_faulted_.load(std::memory_order_acquire)){
                if(!want_view&&(!view_disabled_||std::strcmp(view_stage_,"DISABLED_BY_USER")!=0)){
                    view_disabled_=true;view_stage_="DISABLED_BY_USER";changed=true;
                }else if(want_view&&view_disabled_){
                    view_disabled_=false;view_stage_="WAITING_FOR_VERIFIED_RUNTIME";changed=true;
                }
            }
            if(changed||faulted_||view_faulted_)sync_diagnostics();
        }catch(...){}
    }
#ifdef WUWA_SIDE_FIXTURE
    void fixture_startup(uint64_t (*clock)(),FARPROC (*api)(const char*),const std::filesystem::path& directory={}){clock_=clock;fixture_api_=api;directory_=directory;}
    void fixture_observe_hud(void (*observer)(void*,bool)){fixture_hud_observer_=observer;}
    void fixture_prepare_view(void (*preparer)(void*,void*)){fixture_view_preparer_=preparer;}
    void fixture_prepare(){prepare();}
    struct StartupState{bool prepared,faulted;uint64_t probes;uint32_t initializations,mask,callbacks;const char* stage;bool view_prepared,view_faulted;};
    StartupState fixture_startup_state()const{return {prepared_.load(),faulted_.load(),attempts_,initialization_attempts_,assembly_mask_,assembly_callbacks_,stage_,view_prepared_,view_faulted_.load()};}
    bool fixture_native(void* target){instance_=this;prepared_=true;
        native_hook_=safetyhook::create_inline(target,&native_callback,safetyhook::InlineHook::StartDisabled);
        if(!native_hook_)return false;original_native_=native_hook_.original<Native>();return static_cast<bool>(native_hook_.enable());}
    bool fixture_native_stop(){return static_cast<bool>(native_hook_.disable());}
#endif
    bool install(uintptr_t base){
        if(native_hook_||base_)return true;if((!wuwa_client::matches(wuwa_client::cn_hash)&&!wuwa_client::matches(wuwa_client::global_hash)&&!wuwa_client::matches(wuwa_client::bilibili_hash)&&!wuwa_client::portable_ready)||base!=0x140000000ULL)return false;
        if(wuwa_client::matches(wuwa_client::global_hash)||wuwa_client::matches(wuwa_client::bilibili_hash)||wuwa_client::selected.load()==wuwa_client::Build::portable){
            wchar_t path[32768]{};if(!GetModuleFileNameW(nullptr,path,32768))return false;
            directory_=std::filesystem::path(path).parent_path()/L"WuWaCameraData";base_=base;instance_=this;stage_="WAITING_FOR_VERIFIED_VIEWPOINT_THREAD";return true;
        }
        constexpr std::array<unsigned char,15> expected{0x48,0x83,0xec,0x48,0x8b,0x42,0x08,0xf2,0x0f,0x10,0x02,0x48,0x8d,0x54,0x24};
        std::array<unsigned char,15> actual{};
        if(!wuwa_anchor::copy_range(base+0x21e0d50,actual.data(),actual.size())||actual!=expected)return false;
        wchar_t path[32768]{};if(!GetModuleFileNameW(nullptr,path,32768))return false;
        directory_=std::filesystem::path(path).parent_path()/L"WuWaCameraData";base_=base;instance_=this;
        native_hook_=safetyhook::create_inline(reinterpret_cast<void*>(base+0x21e0d50),&native_callback,safetyhook::InlineHook::StartDisabled);
        if(!native_hook_)return false;original_native_=native_hook_.original<Native>();return static_cast<bool>(native_hook_.enable());
    }
    void poll(){
        const auto error=GetLastError();
        // The scene dispatcher calls poll from a native frame. Cleanup also requires the thread that acquired the managed camera.
        if(wuwa_settings::idle_cinema_managed_owned)try{release_stale_cinema();}catch(...){}
        if(wuwa_fp_sensory::mailbox.managed_owned)try{release_stale_sensory();}catch(...){OutputDebugStringA("WuWaCamera: sensory cleanup unavailable\n");}
        SetLastError(error);
        if(!base_||(!wuwa_client::matches(wuwa_client::global_hash)&&!wuwa_client::matches(wuwa_client::bilibili_hash)&&wuwa_client::selected.load()!=wuwa_client::Build::portable))return;
        try{prepare();}catch(...){runtime_faulted_=true;faulted_=true;++exceptions_;}SetLastError(error);
    }
    void report(std::ostream& out){std::scoped_lock lock(mutex_);
        out<<"{\"legacy_facing_offset\":{\"calls\":"<<offset_events_[0]<<",\"removed\":"<<offset_events_[1]
           <<",\"passed\":"<<offset_events_[2]<<",\"errors\":"<<offset_events_[3]<<",\"root_motion_mode_written\":false},"
           <<"\"prepared\":"<<(prepared_?"true":"false")<<",\"faulted\":"<<(faulted_?"true":"false")
           <<",\"enabled\":"<<(enabled_?"true":"false")<<",\"native_calls\":"<<native_calls_
           <<",\"identity_calls\":"<<identity_calls_<<",\"owned_calls\":"<<owned_calls_<<",\"writes\":"<<writes_
           <<",\"query_calls\":"<<query_calls_<<",\"thread_rejected\":"<<thread_rejected_<<",\"query_thread\":"<<query_thread_
           <<",\"missing_calls\":"<<missing_calls_<<",\"missing_mask\":"<<missing_mask_<<",\"source_gate_calls\":"<<gate_calls_<<",\"source_gate_mask\":"<<gate_mask_
           <<",\"exceptions\":"<<exceptions_<<",\"stage\":\""<<stage_<<"\",\"prepare_attempts\":"<<attempts_
           <<",\"initialization_attempts\":"<<initialization_attempts_<<",\"runtime_verified\":"<<(verified_runtime_?"true":"false")
           <<",\"startup_wait_ms\":"<<(last_prepare_>=first_prepare_?last_prepare_-first_prepare_:0)
           <<",\"assembly_mask\":"<<assembly_mask_<<",\"assembly_callbacks\":"<<assembly_callbacks_<<",\"assembly_names\":[";
        for(size_t i=0;i<assembly_name_count_;++i){if(i)out<<',';out<<capture::quoted(assembly_names_[i]);}
        out<<"],\"assembly_profile\":"<<capture::quoted(assembly_profile_)<<",\"assembly_guids\":[";
        for(size_t i=0;i<assembly_guids_.size();++i){if(i)out<<',';out<<capture::quoted(assembly_guids_[i]);}out<<']'
           <<",\"compatibility_verified\":"<<(compatibility_verified_?"true":"false")<<",\"compatibility_error\":"<<capture::quoted(compatibility_error_)
           <<",\"method_address\":"<<method_address_<<",\"helper_address\":"<<helper_address_
           <<",\"method_size\":"<<method_size_<<",\"managed_thread\":"<<facing_thread_<<",\"code_prefix\":\"";
        const auto flags=out.flags();const auto fill=out.fill();for(auto byte:code_)out<<std::hex<<std::setw(2)<<std::setfill('0')<<static_cast<unsigned>(byte);
        out.flags(flags);out.fill(fill);out<<"\",\"managed_to_managed_detour\":true,\"root_arguments_written\":false,\"displacement_input_written\":false"
           <<",\"view_prepared\":"<<(view_prepared_?"true":"false")<<",\"view_compatibility_verified\":"<<(view_compatibility_verified_?"true":"false")
           <<",\"view_capabilities\":"<<capture::quoted(view_capabilities_)<<",\"zoom_capability_errors\":"<<zoom_capability_errors_
           <<",\"shoulder_capability_errors\":"<<shoulder_capability_errors_
           <<",\"view_stage\":\""<<view_stage_<<"\",\"view_error\":"<<capture::quoted(view_error_)<<",\"view_faulted\":"<<(view_faulted_?"true":"false")<<",\"view_writes\":"<<view_writes_
            <<",\"view_idle_holds\":"<<view_idle_holds_<<",\"view_input_samples\":"<<view_input_samples_<<",\"view_hold_resets\":"<<view_hold_resets_
            <<",\"animation_rate_active\":"<<(anim_rate_active_?"true":"false")<<",\"animation_rate_writes\":"<<anim_rate_writes_
            <<",\"animation_rate_restores\":"<<anim_rate_restores_<<",\"animation_pose_frames\":"<<anim_pose_frames_
            <<",\"animation_pose_repeats\":"<<anim_pose_repeats_<<",\"animation_full_rate_entries\":"<<anim_full_rate_entries_
            <<",\"animation_rate_errors\":"<<anim_rate_errors_
            <<",\"dynamic_fov_sample_errors\":"<<dynamic_fov_sample_errors_
            <<",\"independent_look_errors\":"<<independent_look_errors_
            <<",\"reverse_sprint_entries\":"<<reverse_sprint_entries_<<",\"reverse_sprint_exits\":"<<reverse_sprint_exits_
            <<",\"reverse_sprint_errors\":"<<reverse_sprint_errors_<<",\"reverse_sprint_samples\":"<<reverse_sprint_samples_
            <<",\"reverse_sprint_target_speed\":"<<reverse_sprint_target_speed_<<",\"reverse_sprint_actual_speed\":"<<reverse_sprint_actual_speed_
            <<",\"view_follow_writes\":"<<view_follow_writes_<<",\"view_follow_gates\":"<<view_follow_gates_<<",\"view_follow_gate_mask\":"<<view_follow_gate_mask_<<",\"view_follow_gate_counts\":[";
        for(size_t i=0;i<6;++i){if(i)out<<',';out<<view_follow_gate_counts_[i];}out<<"],\"view_follow_denied\":"<<view_follow_denied_
            <<",\"sprint_method\":"<<sprint_method_<<",\"sprint_helper\":"<<sprint_helper_<<",\"sprint_blocked\":"<<sprint_blocked_<<",\"sprint_passed\":"<<sprint_passed_<<",\"sprint_errors\":"<<sprint_errors_<<",\"sprint_released\":"<<sprint_released_
            <<",\"command_method\":"<<command_method_<<",\"command_helper\":"<<command_helper_<<",\"backward_commands_blocked\":"<<backward_commands_blocked_<<",\"commands_passed\":"<<commands_passed_<<",\"command_errors\":"<<command_errors_
            <<",\"view_exceptions\":"<<view_exceptions_<<",\"form_exceptions\":"<<form_exceptions_<<",\"view_method\":"<<view_method_<<",\"view_helper\":"<<view_helper_<<",\"view_method_size\":"<<view_size_<<",\"view_guard\":";
        wuwa_view_guard::guard.report(out);out<<",\"input_action_hook\":"<<(input_action_hook_?"true":"false")<<",\"panini_project_hook\":"<<(project_hook_?"true":"false")<<",\"shoulder_zoom\":";wuwa_shoulder_zoom::control.report(out);
        out<<",\"gravity_follow_writes\":"<<gravity_writes_<<",\"gravity_follow_denied\":"<<gravity_denied_<<",\"gravity_follow_errors\":"<<gravity_errors_;
        out<<",\"swim_surface_errors\":"<<surface_errors_<<",\"water_actor_errors\":"<<water_actor_errors_<<",\"swim_surface\":";wuwa_swim_surface::state.report(out);
        out<<",\"form_mesh\":";wuwa_form_mesh::state.report(out);out<<'}';
    }
};
inline Bridge bridge;
}
