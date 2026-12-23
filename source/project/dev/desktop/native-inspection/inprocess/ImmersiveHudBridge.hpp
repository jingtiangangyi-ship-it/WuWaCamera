#pragma once
#include "ManagedCache.hpp"
#include "ManagedAssemblyContext.hpp"
#include "FirstPersonSettings.hpp"
#include "RenderIdentityWitness.hpp"
#include "RuntimeDiagnosticIdentity.hpp"
#include "RuntimeLog.hpp"
#include "ClientProfile.hpp"
#include "SafeHookToggle.hpp"
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <stdexcept>

namespace wuwa_immersive_hud {
class Bridge {
    HMODULE runtime_{};
    wuwa_safe_hook::ManagedInlineHook hook_,show_hook_,d_project_hook_,lock_hook_,tracked_hook_,grapple_hook_,strength_hook_;
    void* helper_image_{},*report_method_{};
    std::filesystem::path directory_;
    std::mutex mutex_;
    std::atomic<bool> prepared_{},failed_{};
    bool busy_{},hooks_active_{},cam_hooks_active_{},disabled_{};
    uint64_t disable_requested_at_{};
    uint64_t last_poll_{},next_report_{},next_hud_sample_{},last_hud_progress_{};
    std::string hud_stage_,hud_calls_;
    const char* last_reported_stage_{};
    std::string last_reported_error_;
    uintptr_t target_{},replacement_{},show_target_{},show_replacement_{};
    const char* stage_{"WAITING_FOR_VERIFIED_RUNTIME"};
    const char* compatibility_entry_{"Poll"};
    std::string error_,managed_{"{}"};
    inline static std::atomic<uint64_t> lock_calls_{},lock_bad_frame_{},lock_behind_{},lock_accepted_{},lock_outside_{};
    inline static std::atomic<uint64_t> d_project_calls_{},d_project_rewrites_{},d_project_behind_{},d_project_bad_frame_{};
    template<class R,class... A> R mono(const char* name,A... args) {
        using Function=R(__cdecl*)(A...);
        auto* function=reinterpret_cast<Function>(GetProcAddress(runtime_,name));
        if(!function)throw std::runtime_error(std::string("Missing HUD runtime API: ")+name);
        return function(args...);
    }
    std::string string_value(void* value,size_t maximum=8192) {
        if(!value)return {};
        const auto handle=mono<uint32_t>("mono_gchandle_new",value,1);
        if(!handle)throw std::runtime_error("HUD report string pin failed");
        try {
            auto* pinned=mono<void*>("mono_gchandle_get_target",handle);
            const auto length=mono<int32_t>("mono_string_length",pinned);
            const auto* chars=mono<const wchar_t*>("mono_string_chars",pinned);
            if(!chars||length<0||static_cast<size_t>(length)>maximum)throw std::runtime_error("HUD report string exceeds budget");
            auto text=capture::utf8(std::wstring(chars,static_cast<size_t>(length)));
            mono<void>("mono_gchandle_free",handle);return text;
        }catch(...){mono<void>("mono_gchandle_free",handle);throw;}
    }
    std::string exception_text(void* exception) {
        try {void* secondary{};return string_value(mono<void*>("mono_object_to_string",exception,&secondary),4096);}
        catch(...){return "Managed HUD exception (text unavailable)";}
    }
    void* invoke(void* method,void** args=nullptr) {
        void* exception{};
        auto* result=mono<void*>("mono_runtime_invoke",method,static_cast<void*>(nullptr),args,&exception);
        if(exception)throw std::runtime_error(exception_text(exception));
        return result;
    }
    bool signature(void* method,bool instance,std::initializer_list<int> args,int returned=1,std::initializer_list<bool> byref={}) {
        auto* sig=mono<void*>("mono_method_signature",method);
        if(!sig||!!mono<int>("mono_signature_is_instance",sig)!=instance||mono<uint32_t>("mono_signature_get_param_count",sig)!=args.size()||
            mono<int>("mono_type_get_type",mono<void*>("mono_signature_get_return_type",sig))!=returned)return false;
        using ByRefFn=int(__cdecl*)(void*);
        auto* is_byref=byref.size()?reinterpret_cast<ByRefFn>(GetProcAddress(runtime_,"mono_type_is_byref")):nullptr;
        void* iterator{};
        auto byref_it=byref.begin();
        for(int expected:args){
            void* param=mono<void*>("mono_signature_get_params",sig,&iterator);
            if(mono<int>("mono_type_get_type",param)!=expected)return false;
            if(byref.size()){
                if(is_byref&&!!is_byref(param)!=*byref_it)return false;
                ++byref_it;
            }
        }
        return true;
    }
    void* compiled(void* method) {
        auto* code=mono<void*>("mono_compile_method",method);
        auto* jit=code?mono<void*>("mono_jit_info_table_find",mono<void*>("mono_domain_get"),code):nullptr;
        if(!jit||mono<void*>("mono_jit_info_get_method",jit)!=method||mono<void*>("mono_jit_info_get_code_start",jit)!=code)throw std::runtime_error("HUD JIT identity mismatch");
        const auto size=mono<int>("mono_jit_info_get_code_size",jit);
        if(size<16||size>65536)throw std::runtime_error("HUD JIT code size outside contract");
        return code;
    }
    static int __cdecl settings() {return wuwa_settings::store.hud_flags();}
    static int64_t __cdecl clock() {return static_cast<int64_t>(GetTickCount64());}
    static int __cdecl strength_layout(int width,int height,float* out_x,float* out_y,float* out_scale) {
        if(!out_x||!out_y||!out_scale||width<=0||height<=0)return 0;
        const auto frame=wuwa_render_witness::bus.read();
        const auto now=GetTickCount64();
        if(!frame.pawn||!frame.tick||frame.tick>now||now-frame.tick>100)return 0;
        const float unit=(std::min)(width/1920.0f,height/1080.0f);
        constexpr float child_bias_x=140.0f; // StrengthUnit internal ItemOffsetXBase right bias.
        if(frame.mode==3||frame.first_person_output){
            // Right of bottom-center HP bar (clean open gap before right-side skills; mirrors left resonance orb).
            // First bar lands around +275, second (green) bar expands rightward around +375 with zero overlap.
            *out_x=135.0f*unit;
            *out_y=-height*0.5f+56.0f*unit;
            *out_scale=1.18f;
            return 1;
        }
        if(frame.mode==4||frame.mode==5){
            if(!(frame.fov>5.0f&&frame.fov<175.0f))return 0;
            constexpr double radians=3.14159265358979323846/180.0;
            const double p=frame.rotation[0]*radians,yaw=frame.rotation[1]*radians,r=frame.rotation[2]*radians;
            const double cp=std::cos(p),sp=std::sin(p),cy=std::cos(yaw),sy=std::sin(yaw),cr=std::cos(r),sr=std::sin(r);
            double tx=frame.root[0],ty=frame.root[1],tz=frame.root[2]+35.0;
            if(frame.head_valid){
                tx=frame.root[0]+(frame.head[0]-frame.root[0])*0.38;
                ty=frame.root[1]+(frame.head[1]-frame.root[1])*0.38;
                tz=frame.root[2]+(frame.head[2]-frame.root[2])*0.38;
            }
            const double dx=tx-frame.eye[0],dy=ty-frame.eye[1],dz=tz-frame.eye[2];
            const double depth=dx*cp*cy+dy*cp*sy+dz*sp;
            if(depth<=20.0){
                *out_x=135.0f*unit;
                *out_y=-height*0.5f+56.0f*unit;
                *out_scale=1.15f;
                return 2;
            }
            const double right=dx*(sr*sp*cy-cr*sy)+dy*(sr*sp*sy+cr*cy)-dz*sr*cp;
            const double up=dx*(-cr*sp*cy-sr*sy)+dy*(cy*sr-cr*sp*sy)+dz*cr*cp;
            const double proj=width/(2.0*std::tan(frame.fov*radians*0.5)*depth);
            const float px=static_cast<float>(right*proj);
            const float py=static_cast<float>(up*proj);
            const float body_half=std::clamp(static_cast<float>(42.0*proj),44.0f*unit,140.0f*unit);
            float vis_x=0.0f;
            if(px<=0.0f){
                // Character on left (right-shoulder): keep UI on the OUTER left side away from right open sightline.
                vis_x=px-body_half-115.0f*unit;
            }else{
                // Character on right (left-shoulder): keep UI on the OUTER right side away from left open sightline.
                vis_x=px+body_half+45.0f*unit;
            }
            vis_x=std::clamp(vis_x,-width*0.5f+225.0f*unit,width*0.5f-245.0f*unit);
            const float vis_y=std::clamp(py-25.0f*unit,-height*0.5f+135.0f*unit,height*0.5f-140.0f*unit);
            *out_x=vis_x-child_bias_x*unit;
            *out_y=vis_y;
            *out_scale=1.05f;
            if(!std::isfinite(*out_x)||!std::isfinite(*out_y)||!std::isfinite(*out_scale))return 0;
            return 2;
        }
        return 0;
    }
public:
    static uint64_t __cdecl world_project_seq() {
        const auto frame=wuwa_render_witness::bus.read();
        const auto now=GetTickCount64();
        if(!frame.pawn||!frame.tick||!frame.seq||frame.tick>now||now-frame.tick>50||
           (frame.mode!=4&&frame.mode!=5&&!frame.first_person_output)||
           !(frame.fov>5.0f&&frame.fov<175.0f))return 0;
        return frame.seq;
    }
    static int __cdecl world_project(double wx,double wy,double wz,int width,int height,float* out_x,float* out_y) {
        ++d_project_calls_;
        if(!out_x||!out_y||width<=0||height<=0){++d_project_bad_frame_;return 0;}
        const auto frame=wuwa_render_witness::bus.read();
        const auto now=GetTickCount64();
        if(!frame.pawn||!frame.tick||frame.tick>now||now-frame.tick>50||
           (frame.mode!=4&&frame.mode!=5&&!frame.first_person_output)||
           !(frame.fov>5.0f&&frame.fov<175.0f)){++d_project_bad_frame_;return 0;}
        constexpr double radians=3.14159265358979323846/180.0;
        const double p=frame.rotation[0]*radians,yaw=frame.rotation[1]*radians,r=frame.rotation[2]*radians;
        const double cp=std::cos(p),sp=std::sin(p),cy=std::cos(yaw),sy=std::sin(yaw),cr=std::cos(r),sr=std::sin(r);
        const double dx=wx-static_cast<double>(frame.eye[0]);
        const double dy=wy-static_cast<double>(frame.eye[1]);
        const double dz=wz-static_cast<double>(frame.eye[2]);
        const double depth=dx*cp*cy+dy*cp*sy+dz*sp;
        if(!(depth>1e-4)){++d_project_behind_;return -1;}
        const double right=dx*(sr*sp*cy-cr*sy)+dy*(sr*sp*sy+cr*cy)-dz*sr*cp;
        const double up=dx*(-cr*sp*cy-sr*sy)+dy*(cy*sr-cr*sp*sy)+dz*cr*cp;
        const double tan_half=std::tan(frame.fov*radians*0.5);
        if(!(tan_half>1e-6)){++d_project_bad_frame_;return 0;}
        const double scale=width/(2.0*tan_half*depth);
        const double px=width*0.5+right*scale;
        const double py=height*0.5-up*scale;
        if(!std::isfinite(px)||!std::isfinite(py)){++d_project_bad_frame_;return 0;}
        *out_x=static_cast<float>(std::clamp(px,-32768.0,32768.0));
        *out_y=static_cast<float>(std::clamp(py,-32768.0,32768.0));
        ++d_project_rewrites_;
        return 1;
    }
private:
    void prepare_world_projection(void* engine,void* helper,bool enable_now) {
        if(!engine)return;
        auto* type=mono<void*>("mono_class_from_name",engine,"UnrealEngine","UGameplayStatics");
        auto* original=type?mono<void*>("mono_class_get_method_from_name",type,"D_ProjectWorldToScreen",4):nullptr;
        auto* replacement=mono<void*>("mono_class_get_method_from_name",helper,"ProjectWorldToScreenHook",4);
        auto* bind=mono<void*>("mono_class_get_method_from_name",helper,"SetWorldProjection",3);
        if(!original||!replacement||!bind||
           !signature(original,false,{0x12,0x11,0x11,0x02},0x02,{false,true,true,false})||
           !signature(replacement,false,{0x1c,0x11,0x11,0x02},0x02,{false,true,true,false})||
           !signature(bind,false,{0x18,0x18,0x18}))return;
        if(!d_project_hook_.create_disabled(compiled(original),compiled(replacement)))return;
        uintptr_t trampoline=reinterpret_cast<uintptr_t>(d_project_hook_.original<void*>());
        uintptr_t seq_fn=reinterpret_cast<uintptr_t>(&world_project_seq);
        uintptr_t proj_fn=reinterpret_cast<uintptr_t>(&world_project);
        void* args[]{&trampoline,&seq_fn,&proj_fn};
        invoke(bind,args);
        if(enable_now&&!d_project_hook_.safe_enable())d_project_hook_.reset();
    }
    static int __cdecl project_lock(double x,double y,double z,int width,int height,double* screen_x,double* screen_y) {
        ++lock_calls_;
        const auto frame=wuwa_render_witness::bus.read();
        const auto now=GetTickCount64();
        if(!frame.pawn||!frame.tick||frame.tick>now||now-frame.tick>50||
           (frame.mode!=4&&frame.mode!=5&&!frame.first_person_output)||
           width<=0||height<=0||!(frame.fov>5&&frame.fov<175)){++lock_bad_frame_;return 0;}
        constexpr double radians=3.14159265358979323846/180;
        const auto p=frame.rotation[0]*radians,yaw=frame.rotation[1]*radians,r=frame.rotation[2]*radians;
        const auto cp=std::cos(p),sp=std::sin(p),cy=std::cos(yaw),sy=std::sin(yaw),cr=std::cos(r),sr=std::sin(r);
        x+=static_cast<double>(frame.root[0])-frame.eye[0];
        y+=static_cast<double>(frame.root[1])-frame.eye[1];
        z+=static_cast<double>(frame.root[2])-frame.eye[2];
        const double depth=x*cp*cy+y*cp*sy+z*sp;
        if(!(depth>0)){++lock_behind_;return 0;}
        const double right=x*(sr*sp*cy-cr*sy)+y*(sr*sp*sy+cr*cy)-z*sr*cp;
        const double up=x*(-cr*sp*cy-sr*sy)+y*(cy*sr-cr*sp*sy)+z*cr*cp;
        const double scale=width/(2*std::tan(frame.fov*radians/2)*depth);
        const double px=width/2.0+right*scale,py=height/2.0-up*scale;
        if(!(px>=0&&px<width&&py>=0&&py<height)){
            ++lock_outside_;
            return 0;
        }
        *screen_x=px;
        *screen_y=py;
        ++lock_accepted_;
        return 1;
    }
    void prepare_lock(void* game,void* helper) {
        auto* type=mono<void*>("mono_class_from_name",game,"","LockCursorHandle");
        auto* original=type?mono<void*>("mono_class_get_method_from_name",type,"OnTick",1):nullptr;
        auto* tick=mono<void*>("mono_class_get_method_from_name",helper,"LockTick",2);
        auto* bind=mono<void*>("mono_class_get_method_from_name",helper,"SetLockProjection",2);
        if(!original||!tick||!bind||!signature(original,true,{0x0c})||
           !signature(tick,false,{0x1c,0x0c})||!signature(bind,false,{0x18,0x18}))return;
        if(!lock_hook_.create_disabled(compiled(original),compiled(tick)))return;
        uintptr_t trampoline=reinterpret_cast<uintptr_t>(lock_hook_.original<void*>()),projection=reinterpret_cast<uintptr_t>(&project_lock);
        void* args[]{&trampoline,&projection};
        invoke(bind,args);
        if(!lock_hook_.safe_enable())lock_hook_.reset();
    }
    void prepare_marker(void* game,void* helper,wuwa_safe_hook::ManagedInlineHook& hook,
                        const char* type_name,const char* original_name,const char* replacement_name,const char* binder_name,bool delta) {
        auto* type=mono<void*>("mono_class_from_name",game,"CSharpScript.Game.Module.BattleUi.Views",type_name);
        auto* original=type?mono<void*>("mono_class_get_method_from_name",type,original_name,delta?1:0):nullptr;
        auto* replacement=mono<void*>("mono_class_get_method_from_name",helper,replacement_name,delta?2:1);
        auto* bind=mono<void*>("mono_class_get_method_from_name",helper,binder_name,1);
        if(!original||!replacement||!bind||!(delta?signature(original,true,{0x0c}):signature(original,true,{}))||
           !(delta?signature(replacement,false,{0x1c,0x0c}):signature(replacement,false,{0x1c}))||
           !signature(bind,false,{0x18}))return;
        if(!hook.create_disabled(compiled(original),compiled(replacement)))return;
        uintptr_t trampoline=reinterpret_cast<uintptr_t>(hook.original<void*>());
        void* args[]{&trampoline};
        invoke(bind,args);
        if(!hook.safe_enable())hook.reset();
    }
    void prepare_strength(void* game,void* helper) {
        auto* type=mono<void*>("mono_class_from_name",game,"","StrengthUnit");
        auto* original=type?mono<void*>("mono_class_get_method_from_name",type,"Tick",1):nullptr;
        auto* tick=mono<void*>("mono_class_get_method_from_name",helper,"StrengthTick",2);
        auto* bind=mono<void*>("mono_class_get_method_from_name",helper,"SetStrengthOriginal",2);
        if(!original||!tick||!bind||!signature(original,true,{0x0c})||
           !signature(tick,false,{0x1c,0x0c})||!signature(bind,false,{0x18,0x18}))return;
        if(!strength_hook_.create_disabled(compiled(original),compiled(tick)))return;
        uintptr_t trampoline=reinterpret_cast<uintptr_t>(strength_hook_.original<void*>()),camera=reinterpret_cast<uintptr_t>(&strength_layout);
        void* args[]{&trampoline,&camera};
        invoke(bind,args);
        if(!strength_hook_.safe_enable())strength_hook_.reset();
    }
    void prepare(void* game,bool verify_contract,const std::array<void*,3>& images) {
        if(!helper_image_){
            stage_="VERIFY_STANDALONE_HUD_HELPER";
            const auto path=directory_/wuwa_managed_cache::directory(L"immersive-hud-",helper_sha256)/L"WuWaCamera.ImmersiveHud.dll";
            std::ifstream file(path,std::ios::binary);capture::Hash hash;std::array<unsigned char,65536> bytes{};
            while(file){file.read(reinterpret_cast<char*>(bytes.data()),bytes.size());if(file.gcount()>0)hash.add(bytes.data(),static_cast<size_t>(file.gcount()));}
            if(!file.eof()||hash.finish()!=helper_sha256)throw std::runtime_error("Standalone HUD helper fingerprint changed");
            const auto utf8=path.u8string();
            auto* assembly=mono<void*>("mono_domain_assembly_open",mono<void*>("mono_domain_get"),reinterpret_cast<const char*>(utf8.c_str()));
            helper_image_=assembly?mono<void*>("mono_assembly_get_image",assembly):nullptr;
            if(!helper_image_)throw std::runtime_error("Standalone HUD helper load failed");
        }
        wuwa_managed_context::bind([this](const char* name){return GetProcAddress(runtime_,name);},helper_image_,mono<void*>("mono_domain_get"),images);
        const bool audit=wuwa_client::update38()&&GetPrivateProfileIntW(L"Diagnostic",L"ValidateKnown38Contract",0,(directory_.parent_path()/L"WuWaCameraReShade.ini").c_str())==1;
        if(verify_contract||audit){
            stage_="WAITING_FOR_HUD_CONTRACT";
            auto* contract=mono<void*>("mono_class_from_name",helper_image_,"WuWaCamera","ManagedCompatibility");
            compatibility_entry_=audit?"PollBaseline38":"Poll";
            auto* poll=contract?mono<void*>("mono_class_get_method_from_name",contract,compatibility_entry_,0):nullptr;
            if(!poll||!signature(poll,false,{},0x0e))throw std::runtime_error("HUD compatibility poll contract changed");
            const auto status=string_value(invoke(poll));
            if(status=="WAIT")return;
            if(status!="PASS")throw std::runtime_error(status);
        }
        auto* helper=mono<void*>("mono_class_from_name",helper_image_,"WuWaCamera","ImmersiveHud");
        auto find=[&](const char* name,int count){return helper?mono<void*>("mono_class_get_method_from_name",helper,name,count):nullptr;};
        auto* initialize=find("Initialize",2);auto* set_original=find("SetOriginal",1);auto* after_tick=find("AfterTick",2);
        auto* set_visibility=find("SetOriginalVisibility",1);auto* visibility=find("SetUiActive",2);
        report_method_=find("Report",0);
        auto* type=mono<void*>("mono_class_from_name",game,"CSharpScript.Game.Ui","UiManager");
        auto* target=type?mono<void*>("mono_class_get_method_from_name",type,"AfterTick",1):nullptr;
        auto* panel_type=mono<void*>("mono_class_from_name",game,"CSharpScript.Game.Ui","UiPanelBase");
        auto* show_target=panel_type?mono<void*>("mono_class_get_method_from_name",panel_type,"SetUiActive",1):nullptr;
        if(!initialize||!set_original||!after_tick||!report_method_||!target||!signature(initialize,false,{0x18,0x18})||!signature(set_original,false,{0x18})||
            !signature(after_tick,false,{0x1c,0x0c})||!signature(report_method_,false,{},0x0e)||!signature(target,true,{0x0c}))throw std::runtime_error("HUD after-tick contract changed");
        if(!set_visibility||!visibility||!show_target||!signature(set_visibility,false,{0x18})||!signature(visibility,false,{0x1c,0x02})||
            !signature(show_target,true,{0x02}))throw std::runtime_error("HUD before-show contract changed");
        stage_="INITIALIZE_STANDALONE_HUD_HELPER";
        uintptr_t config=reinterpret_cast<uintptr_t>(&settings),time=reinterpret_cast<uintptr_t>(&clock);
        void* args[]{&config,&time};invoke(initialize,args);
        auto* entry=compiled(target);auto* replacement=compiled(after_tick);
        stage_="PREPARE_HUD_AFTER_TICK_DETOUR";
        if(!hook_.create_disabled(entry,replacement))throw std::runtime_error("HUD detour preparation failed");
        auto* show_entry=compiled(show_target);auto* show_replacement=compiled(visibility);
        if(!show_hook_.create_disabled(show_entry,show_replacement)){hook_.reset();throw std::runtime_error("HUD show detour preparation failed");}
        const auto cfg=wuwa_settings::store.get();
        const bool want_hud=cfg.immersive_hud||(cfg.enable_shoulder&&cfg.shoulder_idle_cinema&&wuwa_settings::idle_cinema_hud_wanted);
        const bool want_cam=cfg.enable_first_person||cfg.enable_shoulder||want_hud;
        uintptr_t trampoline=reinterpret_cast<uintptr_t>(hook_.original<void*>());void* original_args[]{&trampoline};invoke(set_original,original_args);
        uintptr_t show_trampoline=reinterpret_cast<uintptr_t>(show_hook_.original<void*>());void* show_args[]{&show_trampoline};invoke(set_visibility,show_args);
        if(want_hud){
            if(!show_hook_.safe_enable()||!hook_.safe_enable()){hook_.reset();show_hook_.reset();throw std::runtime_error("HUD detour enable failed");}
            hooks_active_=true;
            disabled_=false;
            stage_="GLOBAL_UI_TICK_AND_SHOW_HOOKS_READY";
        }else{
            hooks_active_=false;
            disabled_=true;
            stage_="WORLD_PROJECTION_ONLY_READY";
        }
        target_=reinterpret_cast<uintptr_t>(entry);replacement_=reinterpret_cast<uintptr_t>(replacement);
        show_target_=reinterpret_cast<uintptr_t>(show_entry);show_replacement_=reinterpret_cast<uintptr_t>(show_replacement);
        disable_requested_at_=0;prepared_.store(true,std::memory_order_release);
        try{prepare_world_projection(images[2],helper,want_cam);}catch(...){d_project_hook_.reset();}
        if(!d_project_hook_){
            try{prepare_lock(game,helper);}catch(...){lock_hook_.reset();}
            if(lock_hook_){
                try{prepare_marker(game,helper,tracked_hook_,"TrackedMark","UpdatePositionAndRotation","TrackedTick","SetTrackedOriginal",true);}
                catch(...){tracked_hook_.reset();}
                try{prepare_marker(game,helper,grapple_hook_,"GrapplingHookPoint","AfterTick","GrappleTick","SetGrappleOriginal",false);}
                catch(...){grapple_hook_.reset();}
            }
            if(!want_cam){
                for(auto* h:{&lock_hook_,&tracked_hook_,&grapple_hook_})if(*h&&h->enabled())(void)h->safe_disable();
            }
        }
        try{
            prepare_strength(game,helper);
            if(!want_cam&&strength_hook_&&strength_hook_.enabled())(void)strength_hook_.safe_disable();
        }catch(...){strength_hook_.reset();}
        cam_hooks_active_=want_cam&&(d_project_hook_.enabled()||lock_hook_.enabled()||strength_hook_.enabled());
    }
    void write_status(uint64_t now,bool force=false) {
        const bool detailed=wuwa_log::sink.detailed();
        const bool changed=stage_!=last_reported_stage_||error_!=last_reported_error_;
        const bool is_failed=failed_.load(std::memory_order_acquire);
        const bool active=hooks_active_&&!is_failed&&!disabled_;
        const bool fresh=active&&last_hud_progress_&&now<=last_hud_progress_+3000;
        const bool applied=fresh&&(hud_stage_=="EXPLORATION"||hud_stage_=="COMBAT"||hud_stage_=="FADING_OUT"||
            hud_stage_=="OUT_OF_COMBAT_DELAY"||hud_stage_=="HUD_VISIBLE"||hud_stage_=="CINEMATIC_HUD");
        const bool stopped=active&&hud_stage_=="HUD_STOPPED_CAMERA_UNCHANGED";
        const bool hud_wait=!disabled_&&!applied&&!stopped&&error_.empty()&&!is_failed;
        wuwa_settings::diagnostics.set_hud(applied,hud_wait,!active?stage_:fresh||stopped?hud_stage_:"WAITING_FOR_HUD_TICK",error_,disabled_);
        if(directory_.empty())return;
        if(!force&&!changed&&now<next_report_)return;
        next_report_=now+(detailed?2000ULL:60000ULL);
        last_reported_stage_=stage_;last_reported_error_=error_;
        try {
            std::ostringstream file;
            file<<'{';wuwa_diagnostic_identity::write(file);
            file<<",\"version\":\"hud.2\",\"tick\":"<<now<<",\"compatibility_entry\":"<<capture::quoted(compatibility_entry_)<<",\"native_stage\":"<<capture::quoted(stage_)
                <<",\"native_error\":"<<capture::quoted(error_)<<",\"hook_installed\":"<<(hook_.enabled()?"true":"false")<<",\"original_target\":"<<target_
                <<",\"replacement\":"<<replacement_<<",\"show_hook_installed\":"<<(show_hook_.enabled()?"true":"false")
                <<",\"show_target\":"<<show_target_<<",\"show_replacement\":"<<show_replacement_
                <<",\"d_project_hook\":"<<(d_project_hook_.enabled()?"true":"false")
                <<",\"d_project_calls\":"<<d_project_calls_.load()<<",\"d_project_rewrites\":"<<d_project_rewrites_.load()
                <<",\"d_project_behind\":"<<d_project_behind_.load()<<",\"d_project_bad_frame\":"<<d_project_bad_frame_.load()
                <<",\"lock_projection_hook\":"<<(lock_hook_.enabled()?"true":"false")
                <<",\"lock_projection_in_view\":"<<lock_accepted_.load()<<",\"lock_projection_outside\":"<<lock_outside_.load()
                <<",\"lock_projection_calls\":"<<lock_calls_.load()<<",\"lock_projection_bad_frame\":"<<lock_bad_frame_.load()
                <<",\"lock_projection_behind\":"<<lock_behind_.load()
                <<",\"tracked_projection_hook\":"<<(tracked_hook_.enabled()?"true":"false")<<",\"grapple_projection_hook\":"<<(grapple_hook_.enabled()?"true":"false")
                <<",\"strength_hook\":"<<(strength_hook_.enabled()?"true":"false")
                <<",\"managed\":"<<managed_<<",\"visual_verified\":false}";
            wuwa_log::sink.write(wuwa_log::Topic::hud,file.str());
        }catch(...){}
    }
public:
    bool is_prepared()const{return prepared_.load(std::memory_order_acquire);}
    bool is_failed()const{return failed_.load(std::memory_order_acquire);}
    std::string describe(HMODULE runtime,void* exception)noexcept {
        try{std::scoped_lock lock(mutex_);runtime_=runtime;return exception_text(exception);}
        catch(...){return "Managed exception text unavailable";}
    }
#ifdef WUWA_SIDE_FIXTURE
    void fixture_runtime(HMODULE runtime){runtime_=runtime;}
    std::string fixture_string(void* value,size_t limit=8192){return string_value(value,limit);}
#endif
    inline static constexpr const char* helper_sha256="182b5307746a7754cbcb4f67c923b53db1c49b5ce687ce3a4502ed2954c0b816";
    void reconcile(bool enable_hud,bool enable_cam=true)noexcept {
        try {
            std::unique_lock lock(mutex_,std::try_to_lock);
            if(!lock.owns_lock()||busy_)return;
            const auto now=GetTickCount64();
            if(failed_.load(std::memory_order_acquire))return;
            const bool want_cam=enable_cam||enable_hud;
            if(!prepared_.load(std::memory_order_acquire)){
                if(!enable_hud&&!want_cam){
                    if(!disabled_||std::strcmp(stage_,"DISABLED_BY_USER")!=0){
                        disabled_=true;stage_="DISABLED_BY_USER";write_status(now,true);
                    }
                }else if(disabled_){
                    disabled_=false;stage_="WAITING_FOR_VERIFIED_RUNTIME";write_status(now,true);
                }
                return;
            }
            bool status_changed=false;
            if(want_cam){
                if(!cam_hooks_active_){
                    if(d_project_hook_)(void)d_project_hook_.safe_enable();
                    else{
                        if(lock_hook_)(void)lock_hook_.safe_enable();
                        if(tracked_hook_)(void)tracked_hook_.safe_enable();
                        if(grapple_hook_)(void)grapple_hook_.safe_enable();
                    }
                    if(strength_hook_)(void)strength_hook_.safe_enable();
                    cam_hooks_active_=d_project_hook_.enabled()||lock_hook_.enabled()||strength_hook_.enabled();
                    status_changed=true;
                }
            }else if(cam_hooks_active_){
                for(auto* h:{&d_project_hook_,&lock_hook_,&tracked_hook_,&grapple_hook_,&strength_hook_}){
                    if(*h&&h->enabled())(void)h->safe_disable();
                }
                cam_hooks_active_=false;
                status_changed=true;
            }
            if(enable_hud){
                disable_requested_at_=0;
                if(!hooks_active_){
                    const bool core_ok=show_hook_.safe_enable()&&hook_.safe_enable();
                    hooks_active_=core_ok||hook_.enabled();
                    disabled_=false;
                    stage_="GLOBAL_UI_TICK_AND_SHOW_HOOKS_READY";
                    status_changed=true;
                }
            }else if(hooks_active_){
                // Give ImmersiveHud.bin ~400 ms while bit 0 == 0 so AfterTick / StrengthTick
                // cleanly restore all hidden panels and stamina bar anchors before unhooking.
                if(!disable_requested_at_){disable_requested_at_=now;return;}
                if(now>=disable_requested_at_&&now-disable_requested_at_<400)return;
                bool any_kept=false,kept=false;
                for(auto* h:{&hook_,&show_hook_}){
                    if(*h&&h->enabled()){(void)h->safe_disable(&kept);any_kept|=kept;}
                }
                hooks_active_=false;
                disabled_=true;
                stage_=want_cam?"WORLD_PROJECTION_ONLY_READY":(any_kept?"DISABLED_PASSTHROUGH_COEXIST":"DISABLED_UNHOOKED");
                status_changed=true;
            }
            if(status_changed)write_status(now,true);
        }catch(...){}
    }
    void observe(HMODULE runtime,void* game,const std::filesystem::path& directory,bool verify_contract,const std::array<void*,3>& images)noexcept {
        const auto saved=GetLastError();
        try {
            std::scoped_lock lock(mutex_);if(busy_){SetLastError(saved);return;}
            const auto now=GetTickCount64();if(now-last_poll_<250){SetLastError(saved);return;}last_poll_=now;
            runtime_=runtime;directory_=directory;
            if(!runtime_||!game){SetLastError(saved);return;}
            const auto cfg=wuwa_settings::store.get();
            const bool want_any=cfg.immersive_hud||cfg.enable_first_person||cfg.enable_shoulder;
            if(!want_any&&!prepared_.load(std::memory_order_acquire)){
                disabled_=true;stage_="DISABLED_BY_USER";write_status(now);SetLastError(saved);return;
            }
            busy_=true;
            if(!prepared_.load(std::memory_order_acquire)&&!failed_.load(std::memory_order_acquire))prepare(game,verify_contract,images);
            if(report_method_&&(hooks_active_||cam_hooks_active_)&&(wuwa_log::sink.detailed()||now>=next_report_||
                stage_!=last_reported_stage_||(hooks_active_&&now>=next_hud_sample_))){
                next_hud_sample_=now+1000;
                managed_=string_value(invoke(report_method_));
                // Read only the fixed prefix emitted by ImmersiveHud.Report. A cached report is not a new tick.
                const auto calls=managed_.find("\"calls\":");
                const auto stage=managed_.find("\"stage\":\"");
                hud_stage_.clear();
                if(calls!=std::string::npos&&stage!=std::string::npos){
                    const auto count=managed_.substr(calls+8,managed_.find(',',calls+8)-(calls+8));
                    hud_stage_=managed_.substr(stage+9,managed_.find('"',stage+9)-(stage+9));
                    if(count!=hud_calls_){hud_calls_=count;last_hud_progress_=now;}
                }
            }
            write_status(now);busy_=false;
        }catch(const std::exception& exception){busy_=false;failed_.store(true,std::memory_order_release);error_=exception.what();stage_="STANDALONE_HUD_STOPPED_CAMERA_UNCHANGED";write_status(GetTickCount64(),true);}
        catch(...){busy_=false;failed_.store(true,std::memory_order_release);error_="Unidentified HUD bridge exception";stage_="STANDALONE_HUD_STOPPED_CAMERA_UNCHANGED";write_status(GetTickCount64(),true);}
        SetLastError(saved);
    }
};
inline Bridge bridge;
}
