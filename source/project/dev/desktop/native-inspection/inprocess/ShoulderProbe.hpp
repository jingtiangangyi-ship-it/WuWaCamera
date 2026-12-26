#pragma once
#include <sstream>
#include "ShoulderPipeline.hpp"
#include "DispatchAudit.hpp"
#include "RuntimeDiagnosticIdentity.hpp"
#include "RuntimeLog.hpp"
#include "SafeHookToggle.hpp"
#ifdef WUWA_BODY_ENGINE_REQUEST
#include "BodyMoveEvidence.hpp"
#if defined(WUWA_BODY_UPSTREAM_FACING)||defined(WUWA_BODY_MANAGED_FACING)
#include "BodyFacingBridge.hpp"
#ifdef WUWA_BODY_MANAGED_FACING
#include "BodyManagedFacingV2.hpp"
#endif
#endif
#ifdef WUWA_BODY_UPSTREAM_EVIDENCE
#include "BodyUpstreamEvidence.hpp"
#endif
#ifdef WUWA_BODY_MOVE_ARBITRATION
#include "BodyMoveArbitration.hpp"
#endif
#endif

namespace wuwa_probe {
struct Context {
    wuwa_safe_hook::ManagedInlineHook hook;
    wuwa_native::Viewpoint original{};
#ifdef WUWA_SETTINGS_PANEL
    wuwa_safe_hook::ManagedInlineHook projection_hook;
    wuwa_near_clip::Builder projection_original{};
    std::atomic<bool> projection_faulted{false};
    wuwa_safe_hook::ManagedInlineHook body_rotation_hook;
    wuwa_tick_body::Native body_original{};
    wuwa_safe_hook::ManagedInlineHook body_physics_hook;
    wuwa_tick_body::NativePhysics body_physics_original{};
#ifdef WUWA_BODY_ENGINE_REQUEST
    wuwa_safe_hook::ManagedInlineHook body_move_hook;
    wuwa_body_move::Native body_move_original{};
    wuwa_body_move::Observer body_move_observer;
    bool body_move_attempted{};
#ifdef WUWA_BODY_MOVE_ARBITRATION
    wuwa_body_arbitration::Controller body_move_control;
    std::atomic<bool> body_move_fix_verified{};
#endif
#endif
#endif
    uintptr_t base{};
    std::atomic<HWND> candidate{};
    wuwa_side::Pipeline pipeline;
    wuwa_dispatch::Audit dispatch;
};
inline std::atomic<Context*> context{};
#ifdef WUWA_BODY_UPSTREAM_FACING
inline wuwa_body_evidence::Target facing_target(){auto* ctx=context.load();return ctx?ctx->pipeline.body_evidence_target():wuwa_body_evidence::Target{};}
inline wuwa_body_input::Input* facing_input(){auto* ctx=context.load();return ctx?&ctx->pipeline.input.body_input:nullptr;}
#endif
#ifdef WUWA_BODY_ENGINE_REQUEST
__declspec(noinline) inline bool body_move(uintptr_t root,const float* delta,const float* rotation,
                                          bool sweep,uintptr_t hit,uint32_t flags,uint8_t teleport){
    auto* ctx=context.load();const auto error=GetLastError();
    wuwa_body_move::Event event;bool observed{};
    try{observed=ctx->body_move_observer.begin(root,delta,rotation,reinterpret_cast<uintptr_t>(_ReturnAddress()),event);}catch(...){ }
#if defined(WUWA_BODY_MOVE_ARBITRATION) && !defined(WUWA_BODY_UPSTREAM_EVIDENCE) && !defined(WUWA_BODY_UPSTREAM_FACING)
    alignas(16) wuwa_body_move_policy::Quaternion adjusted;
    if(observed&&ctx->body_move_fix_verified)try{
        if(ctx->body_move_control.choose(event,ctx->pipeline.body_evidence_target(),ctx->pipeline.input.body_input,adjusted,
                                        ctx->pipeline.input.manual_look(GetTickCount64()))){
            rotation=adjusted.data();event.submitted=adjusted;event.adjusted=true;
        }
    }catch(...){ctx->body_move_control.cancel();}
#endif
    SetLastError(error);
    const auto result=ctx->body_move_original(root,delta,rotation,sweep,hit,flags,teleport);
    const auto after_error=GetLastError();
    if(observed)try{ctx->body_move_observer.end(event,result);}catch(...){ }
    SetLastError(after_error);return result;
}
inline void prepare_body_move(Context& ctx,const wuwa_body_evidence::Target& target){
    ctx.body_move_observer.publish(target);
    if(!target||ctx.body_move_attempted||!wuwa_client::matches(wuwa_client::cn_hash))return;
    ctx.body_move_attempted=true;uintptr_t slot{};
    std::array<unsigned char,wuwa_body_move::entry.size()> bytes{};
    if(!wuwa_anchor::copy(target.root_type+0x4f0,&slot,sizeof(slot))||slot!=ctx.base+wuwa_body_move::cn_rva||
       !wuwa_anchor::copy(slot,bytes.data(),bytes.size())||bytes!=wuwa_body_move::entry)return;
    if(!ctx.body_move_hook.create_disabled(reinterpret_cast<void*>(slot),&body_move))return;
    ctx.body_move_original=ctx.body_move_hook.original<wuwa_body_move::Native>();
    const bool enabled=ctx.body_move_hook.safe_enable();
#ifdef WUWA_BODY_MOVE_ARBITRATION
    bool paths=true;
    for(const auto& call:std::array<std::pair<uintptr_t,std::vector<unsigned char>>,4>{{
        {0x4ffe173,{0xff,0xd3}},{0x4d92330,{0xe8,0xeb,0xbb,0x26,0x00}},
        {0x4f6121c,{0xff,0x90,0xd8,0x04,0x00,0x00}},{0x500a6e6,{0x41,0xff,0x92,0xf0,0x04,0x00,0x00}}}}){
        std::array<unsigned char,8> actual{};
        paths=paths&&wuwa_anchor::copy(ctx.base+call.first,actual.data(),call.second.size())&&
            std::equal(call.second.begin(),call.second.end(),actual.begin());
    }
#if defined(WUWA_BODY_UPSTREAM_EVIDENCE) || defined(WUWA_BODY_UPSTREAM_FACING)
    ctx.body_move_fix_verified=false;
    (void)enabled;(void)paths;
#else
    ctx.body_move_fix_verified=enabled&&paths&&ctx.pipeline.input.body_input.configured();
#endif
#else
    (void)enabled;
#endif
}
#endif
#ifdef WUWA_SETTINGS_PANEL
__declspec(noinline) inline void body_physics(uintptr_t movement,float dt){
    if(!wuwa_settings::store.get().enable_first_person){context.load()->body_physics_original(movement,dt);return;}
#ifdef WUWA_BODY_MANAGED_FACING
    wuwa_body_facing::bridge.physics(movement,dt,context.load()->body_physics_original);return;
#else
#ifdef WUWA_BODY_UPSTREAM_FACING
    if(wuwa_client::matches(wuwa_client::cn_hash)){wuwa_body_facing::bridge.physics(movement,dt,context.load()->body_physics_original);return;}
#endif
#ifdef WUWA_BODY_MOVE_ARBITRATION
    if(wuwa_client::matches(wuwa_client::cn_hash)){context.load()->body_physics_original(movement,dt);return;}
#endif
    auto* ctx=context.load();ctx->pipeline.body_physics(movement,dt,ctx->body_physics_original);
#endif
}
__declspec(noinline) inline void body_rotation(uintptr_t pawn,float* rotation,float dt){
    if(!wuwa_settings::store.get().enable_first_person){context.load()->body_original(pawn,rotation,dt);return;}
#ifdef WUWA_BODY_MANAGED_FACING
    context.load()->body_original(pawn,rotation,dt);return;
#else
#ifdef WUWA_BODY_MOVE_ARBITRATION
    if(wuwa_client::matches(wuwa_client::cn_hash)){context.load()->body_original(pawn,rotation,dt);return;}
#endif
    auto* ctx=context.load();
    ctx->pipeline.body_rotation(pawn,rotation,dt,reinterpret_cast<uintptr_t>(_ReturnAddress()),ctx->body_original);
#endif
}
__declspec(noinline) inline void projection(void* view,uint8_t axis,void* viewport,void* output){
    auto* ctx=context.load();
    if(!wuwa_settings::store.get().enable_first_person){
        ctx->projection_original(view,axis,viewport,output);return;
    }
    const auto site=reinterpret_cast<uintptr_t>(_ReturnAddress())-ctx->base;
    const auto ticket=wuwa_near_clip::take(view,site,GetTickCount64());
    ctx->projection_original(view,axis,viewport,output);
    const DWORD error=GetLastError();
    if(ticket.owner&&!ctx->projection_faulted)try{(void)ctx->pipeline.apply_near_clip(ticket,output);}
    catch(...){ctx->projection_faulted=true;}
    SetLastError(error);
}
#endif
__declspec(noinline) inline void viewpoint(void* player,void* output,int32_t pass,int32_t index) {
    const auto return_address=reinterpret_cast<uintptr_t>(_ReturnAddress());
    auto* ctx=context.load();
#ifdef WUWA_SETTINGS_PANEL
    wuwa_near_clip::clear();
#endif
    ctx->original(player,output,pass,index);
    const DWORD error=GetLastError();
    if (ctx->pipeline.enabled.load() && !ctx->pipeline.fatal.load()) try {
        wuwa_projection::Stack image_stack{};
        void* stack[24]{};
        const auto frames=CaptureStackBackTrace(0,24,stack,nullptr);
        size_t saved{};
        for (USHORT i=0;i<frames && saved<image_stack.size();++i) {
            const auto address=reinterpret_cast<uintptr_t>(stack[i]);
            if (address>=ctx->base && address<ctx->base+wuwa_client::image_size()) image_stack[saved++]=address-ctx->base;
        }
        const auto site=return_address-ctx->base;
        const auto role=wuwa_projection::classify(site,pass,index,image_stack);
        ctx->dispatch.record(site,pass,index,role,image_stack);
#ifdef WUWA_BODY_MANAGED_FACING
        // Only poll CoreCLR/Mono embedding APIs from pure native UE scene frames;
        // Role::blocked includes managed P/Invoke callers such as D_ProjectWorldToScreen
        // where calling mono_domain_assembly_open corrupts CoreCLR state.
        if (role==wuwa_projection::Role::scene && ctx->pipeline.live_world_settled.load(std::memory_order_acquire)) {
            wuwa_body_managed::bridge.admit_live_world();
            wuwa_body_managed::bridge.poll();
        }
#endif
        if (role!=wuwa_projection::Role::blocked) {
            wuwa_native::ViewHeader before{};
            if (!wuwa_anchor::copy(reinterpret_cast<uintptr_t>(output),&before,sizeof(before))) {
#ifdef WUWA_SETTINGS_PANEL
                ctx->pipeline.release_body_control();
#endif
                ctx->pipeline.fatal.store(true);
            }
            else (void)ctx->pipeline.process(reinterpret_cast<uintptr_t>(player),static_cast<wuwa_native::ViewHeader*>(output),
                before,site,pass,index,image_stack,ctx->base,ctx->candidate.load(),true);
        }
    } catch (...) { wuwa_fade::gate.clear();
#ifdef WUWA_SETTINGS_PANEL
        ctx->pipeline.release_body_control();
#endif
        ctx->pipeline.fatal.store(true); }
    SetLastError(error);
}
inline void verify_profile(uintptr_t base) {
    using wuwa_observer::verify_bytes;
    if (base!=0x140000000ULL || !wuwa_client::matches_disk(capture::hash_file(capture::target_file())))
        throw std::runtime_error("Client identity changed; no writer");
    for(const auto& entry:wuwa_client_data::fingerprints)try{
        verify_bytes(base+wuwa_client::rva(entry.key),entry.size,wuwa_client::fingerprint(entry.key,entry.size));
    }catch(const std::exception& error){
        throw std::runtime_error("Client profile range "+capture::hex(wuwa_client::rva(entry.key))+": "+error.what());
    }
    uintptr_t slot{};
    if (!wuwa_anchor::copy(base+wuwa_client::rva(wuwa_native::localplayer_vtable_rva)+0x2a0,&slot,sizeof(slot)) || slot!=base+wuwa_client::rva(wuwa_native::viewpoint_rva))
        throw std::runtime_error("LocalPlayer viewpoint slot changed; no writer");
}
inline void report(Context& ctx,const capture::fs::path& path,const char* status,bool restored,bool window_restored,const std::string& error={}) {
#ifdef WUWA_RESHADE_ADDON
    (void)path;std::ostringstream file;
#else
    std::ofstream file(path,std::ios::binary|std::ios::trunc);
#endif
    if (!file) throw std::runtime_error("Shoulder result open failed");
    const auto now=GetTickCount64(),activation=ctx.pipeline.input.first_activation_at.load();
    const auto deadline=ctx.pipeline.input.phase_end();
#ifdef WUWA_FIRST_PERSON_PROBE
    (void)now;(void)deadline;
#endif
    file << '{';wuwa_diagnostic_identity::write(file);
    file << ",\"status\":" << capture::quoted(status) << ",\"client_profile\":" << capture::quoted(wuwa_client::name()) << ',';
#ifdef WUWA_BODY_ENGINE_REQUEST
    file<<"\"body_move_hook_ready\":"<<(ctx.body_move_hook.enabled()?"true":"false")
        <<",\"body_move_hook_attempted\":"<<(ctx.body_move_attempted?"true":"false")<<",\"body_move_observation\":";
    ctx.body_move_observer.report(file);file<<',';
#ifdef WUWA_BODY_UPSTREAM_FACING
    file<<"\"body_facing_bridge\":";wuwa_body_facing::bridge.report(file);file<<',';
#ifdef WUWA_BODY_MANAGED_FACING
    file<<"\"body_managed_facing\":";wuwa_body_managed::bridge.report(file);file<<',';
#endif
#endif
#ifdef WUWA_BODY_MOVE_ARBITRATION
    file<<"\"body_move_fix_verified\":"<<(ctx.body_move_fix_verified?"true":"false")<<",\"body_move_arbitration\":";
    ctx.body_move_control.report(file);file<<',';
#endif
#endif
    ctx.dispatch.report(file);
    CURSORINFO cursor{sizeof(CURSORINFO)};
    const bool cursor_read=GetCursorInfo(&cursor)!=FALSE;
    file << "\"os_cursor_readable\":" << (cursor_read?"true":"false")
         << ",\"os_cursor_flags\":" << cursor.flags
         << ",\"game_window_foreground\":" << (GetForegroundWindow()==ctx.candidate?"true":"false") << ',';
    file << "\"camera_compatibility\":\"NOT_TESTED\",\"function_bytes_restored\":"
         << (restored ? "true" : "false") << ",\"window_procedure_cleanup_completed\":" << (window_restored ? "true" : "false")
         << ",\"window_hook_was_installed\":" << (ctx.pipeline.input.ever_installed ? "true" : "false")
         << ",\"window_currently_installed\":" << (ctx.pipeline.input.installed ? "true" : "false")
         << ",\"window_restore_identity_verified\":" << (ctx.pipeline.input.restored ? "true" : "false")
         << ",\"input_eligible\":" << (ctx.pipeline.input.eligible ? "true" : "false")
         << ",\"window_restore_reason\":" << capture::quoted(ctx.pipeline.input.restore_reason.load()) << ",\"error\":" << capture::quoted(error)
#ifdef WUWA_FIRST_PERSON_PROBE
         << ",\"first_person_enabled\":true,\"first_person_eye_anchor_verified\":false,\"first_person_candidate_experiment\":true"
#ifdef WUWA_SETTINGS_PANEL
         << ",\"first_person_hotkey\":\"CONFIGURED_CYCLE\",\"settings_hotkey\":\"F11\",\"settings_panel_failed\":" << (ctx.pipeline.input.panel_failed?"true":"false")
         << ",\"settings_save_failed\":" << (ctx.pipeline.input.panel.save_failed?"true":"false")
#else
         << ",\"first_person_hotkey\":" << capture::quoted(ctx.pipeline.input.configurable_keys.config.first_name)
#endif
         << ",\"first_person_seconds_per_activation\":null,\"first_person_continuous_selection\":true,\"first_person_forward_offset\":18"
#ifdef WUWA_ANIMATED_HEAD_PROBE
         << ",\"first_person_height_adjustment\":0,\"first_person_anchor\":\"NAMED_NECK_RECONSTRUCTED_HEAD_REFERENCE\""
#else
         << ",\"first_person_height_adjustment\":-6"
#endif
         << ",\"first_person_placement\":\"FIXED_FORWARD_CAMERA_SPHERE_BODY_TEST\",\"first_person_max_forward\":18"
#ifdef WUWA_ANIMATED_HEAD_PROBE
         << ",\"first_person_down_limit\":85,\"first_person_down_forward\":18"
#ifdef WUWA_WORLD_COLLISION
         << ",\"world_camera_collision_implemented\":true,\"world_camera_collision_runtime_verified\":false,\"world_camera_collision_experimental\":true"
#else
         << ",\"world_camera_collision_implemented\":false"
#endif
#else
         << ",\"first_person_down_limit\":82.5"
#endif
         << ",\"first_person_automatic_resume_supported\":true,\"first_person_automatic_resume\":" << (ctx.pipeline.input.remember_selection ? "true" : "false") << ",\"mesh_visibility_modified\":false"
#else
         << ",\"first_person_enabled\":false"
#endif
#ifdef WUWA_CONFIGURABLE_SHOULDER
#ifdef WUWA_SETTINGS_PANEL
         << ",\"configurable_hotkeys\":true,\"remember_selection\":" << (ctx.pipeline.input.remember_selection ? "true" : "false")
#else
         << ",\"configurable_hotkeys\":true,\"remember_selection\":" << (ctx.pipeline.input.remember_selection ? "true" : "false")
#endif
#ifdef WUWA_Z_CYCLE
         << ",\"cycle_hotkey\":\"CONFIGURED_CYCLE\",\"cycle_order\":[0,3,4],\"cycle_requires_gameplay\":true"
#endif
         << ",\"desired_mode\":" << ctx.pipeline.input.desired_mode.load() << ",\"automatic_resumes\":" << ctx.pipeline.input.auto_resumes.load()
         << ",\"original_binding\":" << capture::quoted(ctx.pipeline.input.configurable_keys.config.names[0])
         << ",\"left_binding\":" << capture::quoted(ctx.pipeline.input.configurable_keys.config.names[1])
         << ",\"right_binding\":" << capture::quoted(ctx.pipeline.input.configurable_keys.config.names[2])
         << ",\"stop_binding\":" << (ctx.pipeline.input.configurable_keys.config.stop_key_enabled ? capture::quoted(ctx.pipeline.input.configurable_keys.config.names[3]) : "null")
         << ",\"stop_hotkey_enabled\":" << (ctx.pipeline.input.configurable_keys.config.stop_key_enabled ? "true" : "false")
#endif
#ifdef WUWA_CONFIGURABLE_SHOULDER
         << ",\"continuous_selection\":true,\"active_seconds_per_hotkey\":null"
#ifdef WUWA_FIRST_PERSON_PROBE
         << ",\"total_test_seconds\":null,\"runtime_time_limit_enabled\":false,\"ends_on\":\"GAME_EXIT_OR_RUNTIME_FAILURE\""
#else
         << ",\"total_test_seconds\":600"
#endif
         << ",\"left_hotkey\":" << capture::quoted(ctx.pipeline.input.configurable_keys.config.names[1])
         << ",\"right_hotkey\":" << capture::quoted(ctx.pipeline.input.configurable_keys.config.names[2])
         << ",\"original_hotkey\":" << capture::quoted(ctx.pipeline.input.configurable_keys.config.names[0])
         << ",\"stop_hotkey\":" << (ctx.pipeline.input.configurable_keys.config.stop_key_enabled ? capture::quoted(ctx.pipeline.input.configurable_keys.config.names[3]) : "null")
#elif defined(WUWA_CONTINUOUS_SHOULDER)
         << ",\"continuous_selection\":true,\"active_seconds_per_hotkey\":null"
         << ",\"left_hotkey\":\"Ctrl+Shift+F7\",\"right_hotkey\":\"Ctrl+Shift+F8\",\"original_hotkey\":\"Ctrl+Shift+F1\",\"stop_hotkey\":\"Ctrl+Shift+End\",\"total_test_seconds\":600"
#elif defined(WUWA_F7F8_SHOULDER_PROBE)
         << ",\"active_seconds_per_hotkey\":8"
         << ",\"left_hotkey\":\"Ctrl+Shift+F7\",\"right_hotkey\":\"Ctrl+Shift+F8\",\"maximum_wait_seconds\":180,\"maximum_active_seconds\":180,\"total_test_seconds\":360"
#else
         << ",\"active_seconds_per_hotkey\":8"
         << ",\"left_hotkey\":\"Ctrl+Shift+F3\",\"right_hotkey\":\"Ctrl+Shift+F4\",\"total_test_seconds\":180"
#endif
         << ",\"stop_requested\":" << (ctx.pipeline.input.stop_requested ? "true" : "false")
         << ",\"first_activation_tick\":" << activation << ",\"phase\":" << capture::quoted(ctx.pipeline.input.stop_requested ? "STOP_REQUESTED" : activation ? "ACTIVE_TEST" : "WAITING_FOR_FIRST_HOTKEY")
#ifdef WUWA_FIRST_PERSON_PROBE
         << ",\"phase_remaining_seconds\":null"
#else
         << ",\"phase_remaining_seconds\":" << (!ctx.pipeline.input.stop_requested && deadline && now<deadline ? (deadline-now+999)/1000 : 0)
#endif
         << ",\"pipeline\":{";
    // Serialize under the camera lock into memory; file I/O happens after that lock is released.
    std::ostringstream pipeline;
    ctx.pipeline.report(pipeline,std::string_view(status)!="RUNNING_WINDOW_AND_CAMERA_UNTESTED");
    file<<pipeline.str();
    file << "},\"hotkey_events\":[";
    {
        std::scoped_lock lock(ctx.pipeline.input.events_mutex);
        const auto count=(std::min<uint64_t>)(ctx.pipeline.input.event_count,ctx.pipeline.input.events.size());
        for (uint64_t i=0;i<count;++i) {
            if (i) file<<',';
            const auto& event=ctx.pipeline.input.events[static_cast<size_t>((ctx.pipeline.input.event_count-count+i)%ctx.pipeline.input.events.size())];
            file << "{\"tick\":" << event.tick << ",\"message\":" << event.message << ",\"key\":" << event.key
                 << ",\"requested\":" << event.requested << ",\"selected\":" << event.selected
                 << ",\"mapped_key\":" << event.mapped_key << ",\"allowed\":" << (event.allowed ? "true" : "false")
                 << ",\"ctrl_before\":" << (event.ctrl ? "true" : "false") << ",\"shift_before\":" << (event.shift ? "true" : "false")
                 << ",\"alt_before\":" << (event.alt ? "true" : "false")
                 << ",\"repeated\":" << (event.repeated ? "true" : "false") << ",\"consumed\":" << (event.consumed ? "true" : "false")
                 << ",\"input_reset_count\":" << event.input_resets << '}';
        }
    }
    file<<"],\"hotkey_summary\":{";
    {
        std::scoped_lock lock(ctx.pipeline.input.events_mutex);
        const auto& input=ctx.pipeline.input;
        file << "\"total_events\":" << input.event_count << ",\"retained_events\":" << (std::min<uint64_t>)(input.event_count,input.events.size())
             << ",\"overwritten_events\":" << (input.event_count>input.events.size() ? input.event_count-input.events.size() : 0)
             << ",\"accepted_original\":" << input.accepted_modes[0] << ",\"accepted_left\":" << input.accepted_modes[4]
             << ",\"accepted_right\":" << input.accepted_modes[5] << ",\"accepted_stop\":" << input.accepted_stop;
        file << ",\"accepted_first_person\":" << input.accepted_modes[3];
    }
    file<<"}}\n";
#ifdef WUWA_RESHADE_ADDON
    const auto text=file.str();
    if(wuwa_log::sink.detailed()){
        std::ofstream full(path,std::ios::binary|std::ios::trunc);full<<text;full.close();
        if(!full)throw std::runtime_error("Camera full report write failed");
    }
    (void)wuwa_log::sink.write(wuwa_log::Topic::camera,text);
#else
    file.close();if(!file)throw std::runtime_error("Shoulder result write failed");
#endif
}
inline void run(const capture::fs::path& output,int64_t expiry
#ifdef WUWA_CONFIGURABLE_SHOULDER
    ,const wuwa_keys::Config& keys
#endif
) {
#ifdef WUWA_RESHADE_ADDON
    const bool detailed_output=wuwa_log::sink.detailed();
#else
    const bool detailed_output=true;
#endif
    const auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    verify_profile(base);
    auto* ctx=new Context;
#ifdef WUWA_WORLD_COLLISION
    // run() is reached only after the distinct engine-query admission setting is checked.
    ctx->pipeline.collision_backend.approved=true;
    ctx->pipeline.collision_backend.profile_verified=true;
#endif
#ifdef WUWA_CONFIGURABLE_SHOULDER
    ctx->pipeline.input.configurable_keys.config=keys;
    ctx->pipeline.input.remember_selection.store(keys.remember);
#endif
    ctx->base=base; ctx->candidate=wuwa_window::find();
    if (!ctx->candidate) throw std::runtime_error("Owned UnrealWindow was not found; no writer or retry");
#ifdef WUWA_SETTINGS_PANEL
    wuwa_overlay_panel::state.owner(ctx->candidate.load());
#endif
#ifdef WUWA_BODY_MOVE_ARBITRATION
    ctx->pipeline.input.body_input.configure(wuwa_body_input::load(capture::fs::path(capture::target_file()).parent_path().parent_path().parent_path()/
        "Saved"/"Config"/"WindowsNoEditor"/"Input.ini"));
#endif
    context.store(ctx);
#ifdef WUWA_BODY_UPSTREAM_FACING
    wuwa_body_facing::bridge.providers(&facing_target,&facing_input);
#endif
    struct Cleanup {
        Context* ctx;
        bool attempted{};
        ~Cleanup() {
            ctx->pipeline.stop();
            if (!attempted) {
                (void)wuwa_window::restore(ctx->pipeline.input);
                if (ctx->hook.enabled()) (void)ctx->hook.safe_disable();
#ifdef WUWA_SETTINGS_PANEL
                if(ctx->projection_hook.enabled())(void)ctx->projection_hook.safe_disable();
                if(ctx->body_rotation_hook.enabled())(void)ctx->body_rotation_hook.safe_disable();
                if(ctx->body_physics_hook.enabled())(void)ctx->body_physics_hook.safe_disable();
#ifdef WUWA_BODY_ENGINE_REQUEST
                if(ctx->body_move_hook.enabled())(void)ctx->body_move_hook.safe_disable();
#endif
                ctx->pipeline.body_hook_ready(false);
#endif
            }
        }
    } cleanup{ctx};
#ifdef WUWA_SETTINGS_PANEL
    bool body_profile_checked{},body_profile_ok{};
    uint64_t viewpoint_disable_since{};
    auto ensure_viewpoint_hook=[&](bool strict){
        if(!ctx->hook){
            if(!ctx->hook.create_disabled(reinterpret_cast<void*>(base+wuwa_client::rva(wuwa_native::viewpoint_rva)),&viewpoint)){
                if(strict)throw std::runtime_error("Shoulder hook preparation failed; no retry");
                return false;
            }
            ctx->original=ctx->hook.original<wuwa_native::Viewpoint>();
        }
        if(!ctx->hook.enabled()&&!ctx->hook.safe_enable()){
            if(strict)throw std::runtime_error("Shoulder hook enable failed; no retry");
            return false;
        }
        return true;
    };
    auto ensure_first_person_hooks=[&](bool strict){
        if(!ctx->projection_hook){
            if(!ctx->projection_hook.create_disabled(reinterpret_cast<void*>(base+wuwa_client::rva(wuwa_near_clip::builder_rva)),&projection)){
                if(strict)throw std::runtime_error("Projection hook preparation failed; no retry");
                return;
            }
            ctx->projection_original=ctx->projection_hook.original<wuwa_near_clip::Builder>();
        }
        if(!ctx->projection_hook.enabled()&&!ctx->projection_hook.safe_enable()){
            if(strict)throw std::runtime_error("Projection hook enable failed; no retry");
        }
        if(!body_profile_checked){
            body_profile_checked=true;
            body_profile_ok=ctx->pipeline.verify_body_profile(base);
        }
        if(body_profile_ok){
            if(!ctx->body_physics_hook){
                const auto physics=ctx->pipeline.body_physics_address();
                if(physics&&ctx->body_physics_hook.create_disabled(reinterpret_cast<void*>(physics),&body_physics))
                    ctx->body_physics_original=ctx->body_physics_hook.original<wuwa_tick_body::NativePhysics>();
                else if(strict)throw std::runtime_error("Native movement rotation hook preparation failed");
            }
            if(!ctx->body_rotation_hook&&ctx->pipeline.body_face_address()){
                if(ctx->body_rotation_hook.create_disabled(reinterpret_cast<void*>(ctx->pipeline.body_face_address()),&body_rotation))
                    ctx->body_original=ctx->body_rotation_hook.original<wuwa_tick_body::Native>();
            }
        }
        const bool physics_ready=ctx->body_physics_original&&ctx->body_physics_hook.safe_enable();
        const bool rot_ready=ctx->body_original&&ctx->body_rotation_hook.safe_enable();
        ctx->pipeline.body_hook_ready(physics_ready&&rot_ready);
    };
    auto reconcile_modules=[&](bool initial){
        const auto cfg=wuwa_settings::store.get();
        const bool want_fp=cfg.enable_first_person;
        const bool want_sh=cfg.enable_shoulder;
        const bool want_cam=want_fp||want_sh;
        [[maybe_unused]] const bool want_hud=cfg.immersive_hud||(want_sh&&cfg.shoulder_idle_cinema&&wuwa_settings::idle_cinema_hud_wanted);
        const auto now=GetTickCount64();
        if(!want_fp){
            if(ctx->pipeline.input.desired_mode.load()==3)ctx->pipeline.input.desired_mode.store(0);
            if(ctx->pipeline.input.session&&ctx->pipeline.input.session->selected_mode()==3){
                (void)ctx->pipeline.input.session->select(0);ctx->pipeline.input.selected(0,now);
                ctx->pipeline.release_body_control();wuwa_fade::gate.clear();
            }
        }
        if(!want_sh){
            const auto d=ctx->pipeline.input.desired_mode.load();
            if(d==4||d==5)ctx->pipeline.input.desired_mode.store(0);
            const auto m=ctx->pipeline.input.session?ctx->pipeline.input.session->selected_mode():0;
            if(m==4||m==5){
                (void)ctx->pipeline.input.session->select(0);ctx->pipeline.input.selected(0,now);
                wuwa_shoulder_action::control.publish({});
                wuwa_shoulder_zoom::control.publish({});
            }
        }
#ifdef WUWA_BODY_MANAGED_FACING
        wuwa_body_managed::bridge.reconcile(want_fp,want_sh);
        wuwa_immersive_hud::bridge.reconcile(want_hud,want_cam);
#endif
        if(want_fp){
            ensure_first_person_hooks(initial);
        }else{
            if(ctx->projection_hook.enabled())(void)ctx->projection_hook.safe_disable();
            if(ctx->body_rotation_hook.enabled())(void)ctx->body_rotation_hook.safe_disable();
            if(ctx->body_physics_hook.enabled())(void)ctx->body_physics_hook.safe_disable();
#ifdef WUWA_BODY_ENGINE_REQUEST
            if(ctx->body_move_hook.enabled())(void)ctx->body_move_hook.safe_disable();
#endif
            ctx->pipeline.body_hook_ready(false);
        }
        bool need_hud_bootstrap=false;
#ifdef WUWA_BODY_MANAGED_FACING
        if(want_hud&&wuwa_body_managed::bridge.needs_poll(false,false,true))need_hud_bootstrap=true;
#endif
        if(want_cam||need_hud_bootstrap||wuwa_settings::idle_cinema_managed_owned){
            viewpoint_disable_since=0;
            (void)ensure_viewpoint_hook(initial&&want_cam);
        }else if(ctx->hook.enabled()){
            if(!viewpoint_disable_since)viewpoint_disable_since=now;
            else if(now>=viewpoint_disable_since&&now-viewpoint_disable_since>=150){
                (void)ctx->hook.safe_disable();
            }
        }
    };
    reconcile_modules(true);
#else
    if(!ctx->hook.create_disabled(reinterpret_cast<void*>(base+wuwa_client::rva(wuwa_native::viewpoint_rva)),&viewpoint))
        throw std::runtime_error("Shoulder hook preparation failed; no retry");
    ctx->original=ctx->hook.original<wuwa_native::Viewpoint>();
    if (!ctx->hook.safe_enable()) throw std::runtime_error("Shoulder hook enable failed; no retry");
#endif
    const auto started=GetTickCount64();
#ifdef WUWA_FIRST_PERSON_PROBE
    (void)started;
    // Arm expiry is an admission check, never a running camera timeout.
    (void)expiry;
    ctx->pipeline.input.wait_end.store(0);
    ctx->pipeline.input.hard_end.store(0);
#elif defined(WUWA_CONTINUOUS_SHOULDER)
    ctx->pipeline.input.wait_end.store(started+wuwa_window::session_limit_ms);
    ctx->pipeline.input.hard_end.store(started+wuwa_window::session_limit_ms);
#elif defined(WUWA_F7F8_SHOULDER_PROBE)
    ctx->pipeline.input.wait_end.store(started+180000);
    ctx->pipeline.input.hard_end.store(started+360000);
#else
    ctx->pipeline.input.wait_end.store(started+180000);
    ctx->pipeline.input.hard_end.store(started+180000);
#endif
    ctx->pipeline.enabled.store(true);
    auto next_report=GetTickCount64()+5000;
#ifdef WUWA_BODY_ENGINE_REQUEST
    std::ofstream body_trace;
    if(detailed_output)body_trace.open(output/"body-request-trace.csv",std::ios::binary|std::ios::trunc);
    body_trace<<"tick,qpc_begin,qpc_end,thread,generation,pawn,root,pawn_flags,incoming,control,before,target,after,applied,reason,vx,vy,movement_mode,movement_flags\n";
    wuwa_body_evidence::Capture body_code;
#ifdef WUWA_BODY_UPSTREAM_EVIDENCE
    wuwa_body_upstream::Capture upstream_code;
#endif
#if !(defined(WUWA_RESHADE_ADDON) && defined(WUWA_BODY_UPSTREAM_FACING))
    // Managed release builds do not arbitrate movement in this native hook.
    wuwa_body_move::CodeCapture move_code;
    std::set<uintptr_t> move_callers{0x4ff9341,0x4d9a5d1};
    std::ofstream move_trace(output/"body-move-trace.csv",std::ios::binary|std::ios::trunc);
    move_trace<<"tick,qpc_begin,qpc_end,thread,generation,root,caller,pawn_flags,mode,result,after_read";
    for(const auto* name:{"before","requested","after"})for(int i=0;i<4;++i)move_trace<<','<<name<<i;
    for(const auto* name:{"delta","control","velocity"})for(int i=0;i<3;++i)move_trace<<','<<name<<i;
    for(int i=0;i<12;++i)move_trace<<",stack"<<i;
    for(int i=0;i<4;++i)move_trace<<",submitted"<<i;move_trace<<",adjusted\n";
#endif
#endif
#ifdef WUWA_ACTION_POSE_TRACE
    std::ofstream action_trace;
    if(detailed_output)action_trace.open(output/"action-pose-trace.jsonl",std::ios::binary|std::ios::trunc);
#endif
    uint64_t window_missing_since{};
    while (ctx->pipeline.input.time_allows(GetTickCount64()) && !ctx->pipeline.fatal.load()
#ifndef WUWA_FIRST_PERSON_PROBE
        && std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count()<expiry
#endif
    ) {
#ifdef WUWA_FIRST_PERSON_PROBE
        const auto cur_window=ctx->candidate.load();
        if(!IsWindow(cur_window)){
            if(const auto replacement=wuwa_window::find()){
                ctx->candidate.store(replacement);window_missing_since=0;
#ifdef WUWA_SETTINGS_PANEL
                wuwa_overlay_panel::state.owner(replacement);
#endif
            }else{
                const auto now=GetTickCount64();
                if(!window_missing_since)window_missing_since=now;
                else if(now-window_missing_since>=5000)break;
            }
        }else window_missing_since=0;
#endif
#ifdef WUWA_ACTION_POSE_TRACE
        wuwa_action_trace::trace.drain(action_trace);
#endif
#ifdef WUWA_SETTINGS_PANEL
        ctx->pipeline.expire_body_target();
        reconcile_modules(false);
#endif
#ifdef WUWA_BODY_ENGINE_REQUEST
        if(detailed_output){
            (void)ctx->pipeline.body_request_trace(body_trace);
            if(ctx->body_rotation_hook){
                const wuwa_body_evidence::Hooks body_hooks{
                    ctx->body_rotation_hook.target_address(),ctx->body_rotation_hook.destination_address(),
                    reinterpret_cast<uintptr_t>(ctx->body_original),ctx->body_rotation_hook.original_bytes()};
                try{body_code.poll(output,[&]{return ctx->pipeline.body_evidence_target();},body_hooks);}catch(...){ }
            }
        }
#ifdef WUWA_BODY_UPSTREAM_EVIDENCE
        try{upstream_code.poll(output,ctx->pipeline.body_evidence_target());}catch(...){ }
#endif
#if !(defined(WUWA_RESHADE_ADDON) && defined(WUWA_BODY_UPSTREAM_FACING))
        try{
            prepare_body_move(*ctx,ctx->pipeline.body_evidence_target());
            (void)ctx->body_move_observer.drain(move_trace,move_callers);
            if(ctx->body_move_hook.enabled())move_code.poll(output,base,move_callers);
        }catch(...){ }
#endif
#endif
        if (GetTickCount64()>=next_report) {
#ifdef WUWA_ACTION_POSE_TRACE
            action_trace.flush();
#endif
            report(*ctx,output/"shoulder-live-status.json","RUNNING_WINDOW_AND_CAMERA_UNTESTED",false,false);
#ifdef WUWA_BODY_ENGINE_REQUEST
            body_trace.flush();
#if !(defined(WUWA_RESHADE_ADDON) && defined(WUWA_BODY_UPSTREAM_FACING))
            move_trace.flush();
#endif
#endif
            next_report=GetTickCount64()+(detailed_output?5000ULL:60000ULL);
        }
        Sleep(100);
    }
#ifdef WUWA_ACTION_POSE_TRACE
    wuwa_action_trace::trace.drain(action_trace);action_trace.flush();
#endif
    ctx->pipeline.stop();
#ifdef WUWA_BODY_ENGINE_REQUEST
    if(detailed_output)(void)ctx->pipeline.body_request_trace(body_trace);
    ctx->body_move_observer.publish({});
#ifdef WUWA_BODY_MOVE_ARBITRATION
    ctx->body_move_fix_verified=false;ctx->body_move_control.cancel();
#endif
#if !(defined(WUWA_RESHADE_ADDON) && defined(WUWA_BODY_UPSTREAM_FACING))
    (void)ctx->body_move_observer.drain(move_trace,move_callers);
#endif
#endif
    cleanup.attempted=true;
    const bool window_restored=wuwa_window::restore(ctx->pipeline.input);
    bool vp_kept{},proj_kept{},rot_kept{},phys_kept{},move_kept{};
    bool disabled=(!ctx->hook.enabled()||ctx->hook.safe_disable(&vp_kept)||vp_kept);
#ifdef WUWA_SETTINGS_PANEL
    if(ctx->projection_hook.enabled())disabled=(ctx->projection_hook.safe_disable(&proj_kept)||proj_kept)&&disabled;
    if(ctx->body_rotation_hook.enabled())disabled=(ctx->body_rotation_hook.safe_disable(&rot_kept)||rot_kept)&&disabled;
    if(ctx->body_physics_hook.enabled())disabled=(ctx->body_physics_hook.safe_disable(&phys_kept)||phys_kept)&&disabled;
#ifdef WUWA_BODY_ENGINE_REQUEST
    if(ctx->body_move_hook.enabled())disabled=(ctx->body_move_hook.safe_disable(&move_kept)||move_kept)&&disabled;
#endif
    ctx->pipeline.body_hook_ready(false);
#endif
    bool restored{};
    std::string error;
    if (disabled) try {
        if(!vp_kept)wuwa_observer::verify_bytes(base+wuwa_client::rva(wuwa_native::viewpoint_rva),0x375,wuwa_client::fingerprint(wuwa_native::viewpoint_rva,0x375));
#ifdef WUWA_SETTINGS_PANEL
        if(ctx->projection_hook&&!proj_kept)wuwa_observer::verify_bytes(base+wuwa_client::rva(wuwa_near_clip::builder_rva),0x782,wuwa_client::fingerprint(wuwa_near_clip::builder_rva,0x782));
        if(ctx->body_original&&!rot_kept&&!phys_kept&&!ctx->pipeline.verify_body_profile(base))throw std::runtime_error("Body rotation function restore failed");
#ifdef WUWA_BODY_ENGINE_REQUEST
        if(ctx->body_move_original&&!move_kept){
            std::array<unsigned char,wuwa_body_move::entry.size()> bytes{};
            if(!wuwa_anchor::copy(base+wuwa_body_move::cn_rva,bytes.data(),bytes.size())||bytes!=wuwa_body_move::entry)
                throw std::runtime_error("Body move observation function restore failed");
        }
#endif
#endif
        restored=true;
    } catch (const std::exception& e) { error=e.what(); }
    else error="Viewpoint hook disable failed";
    const char* status=!restored ? "FUNCTION_RESTORE_FAILED" : !window_restored ? "WINDOW_CHAIN_REQUIRES_PROCESS_EXIT" :
        ctx->pipeline.fatal ? "STOPPED_WITH_RUNTIME_FAILURE_NO_RETRY" : "SHOULDER_TEST_ENDED_NOT_COMPATIBILITY";
    report(*ctx,output/"shoulder-probe-result.json",status,restored,window_restored,error);
    if (!restored || !window_restored || ctx->pipeline.fatal) throw std::runtime_error(status);
}
}
