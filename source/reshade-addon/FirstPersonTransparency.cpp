// Shader matching and patching: WuwaTFR v1.1.0, GPL-3.0-only. See vendor/wuwatfr.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "ViewSwitchOverlay.hpp"
#include "FirstPersonTransparency.hpp"
#include "EmbeddedDxc.hpp"
#include "FirstPersonFadeState.hpp"
#include "NativeHeadMaskState.hpp"
#include "ViewSwitchFade.hpp"
#include "FirstPersonSettings.hpp"
#include "FirstPersonSensory.hpp"
#include "WuWaCameraExtensionHost.hpp"
#include "fade_primitive_runtime.hpp"
#include "PartMarkerRuntime.hpp"
#include "HeadTopologyRuntime.hpp"
#include "RuntimeLog.hpp"
#include <atomic>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <type_traits>

namespace wuwa_transparency {
namespace {
using namespace reshade::api;
wuwa_tfr::FadePrimitiveRuntime runtime;
// Reuse only draw identity tracking. The old geometry recorder and recolor UI stay inactive.
template<class F>void marker_guarded(F work)noexcept{try{work();}catch(...){wuwa_part_marker::marker.fault();wuwa_topology::runtime.fault();}}
std::atomic<bool> live{false},faulted{false};
std::atomic<bool> client_verified{false};
std::mutex lifecycle_mutex;
bool runtime_prepared{};
bool overlay_registered{};
bool settings_overlay_registered{};
std::mutex settings_overlay_mutex;
std::filesystem::path dxc_path;
std::atomic<uint64_t> next_report{0},gated_binds{0},stock_binds{0};
std::atomic<uintptr_t> cached_fg_window{0};
std::atomic<uint64_t> next_fg_poll{0};
std::atomic<bool> head_mask_frame_active{false};
uintptr_t foreground_window() noexcept {
#ifdef WUWA_ADDON_LIFECYCLE_FIXTURE
    return 1;
#else
    return reinterpret_cast<uintptr_t>(GetForegroundWindow());
#endif
}
uintptr_t fast_foreground_window(uint64_t now) noexcept {
    auto cached=cached_fg_window.load(std::memory_order_relaxed);
    if(!cached||now>=next_fg_poll.load(std::memory_order_relaxed)){
        next_fg_poll.store(now+50,std::memory_order_relaxed);
        cached=foreground_window();
        cached_fg_window.store(cached,std::memory_order_relaxed);
    }
    return cached;
}
std::mutex report_mutex;
wuwa_tfr::PreparationQueue report_queue;
std::atomic<bool> report_pending{};

void switch_overlay(reshade::api::effect_runtime* effect){
    std::scoped_lock lock(settings_overlay_mutex);
    wuwa_switch_overlay::draw(GetTickCount64(),effect?static_cast<HWND>(effect->get_hwnd()):nullptr);
    if(settings_overlay_registered&&imgui_function_table_instance())wuwa_overlay_panel::draw_frame(effect);
}
void draw_docked_overlay(reshade::api::effect_runtime* effect){
    std::scoped_lock lock(settings_overlay_mutex);
    if(settings_overlay_registered&&imgui_function_table_instance())wuwa_overlay_panel::draw_docked(effect);
}
void destroy_overlay_runtime(reshade::api::effect_runtime* effect){
    std::scoped_lock lock(settings_overlay_mutex);
    if(wuwa_overlay_panel::state.destroy_runtime(effect))wuwa_overlay_panel::renderer.reset();
}

// Daily reports retain counters; serialize the failure ring on request or shutdown.
void report(uint64_t now,bool final=false) noexcept {
    try{
        std::scoped_lock lock(report_mutex);
        wuwa_part_marker::marker.diagnostic_status(now);
        const auto counters=runtime.memory_telemetry_snapshot();
        const auto lease=wuwa_fade::gate.snapshot(now,foreground_window());
        std::ostringstream file;
        file<<'{';wuwa_diagnostic_identity::write(file);
        file<<",\"implementation\":\"WuwaTFR-1.1.0-integrated\",\"scope\":\"FIRST_PERSON_RENDER_LEASE_ONLY\","
            <<"\"registered\":"<<(live?"true":"false")<<",\"faulted\":"<<(faulted?"true":"false")
            <<",\"active\":"<<(lease.active?"true":"false")<<",\"lease_armed\":"<<(lease.armed?"true":"false")
            <<",\"lease_reason\":\""<<lease.reason<<"\",\"lease_revision\":"<<lease.revision
            <<",\"lease_published_revision\":"<<lease.published_revision<<",\"lease_tick\":"<<lease.tick
            <<",\"lease_window\":"<<lease.window<<",\"lease_publication_attempts\":"<<lease.publication_attempts
            <<",\"lease_publications\":"<<lease.publications<<",\"lease_stale_publications\":"<<lease.stale_publications
            <<",\"lease_clears\":"<<lease.clears
            <<",\"gated_bind_callbacks\":"<<gated_binds<<",\"stock_bind_callbacks\":"<<stock_binds
            <<",\"matched_shaders\":"<<counters.matched_shaders_total<<",\"prepared_shaders\":"<<counters.prepared_shaders_total
            <<",\"replacement_pipelines\":"<<counters.live_replacement_pipelines<<",\"replacement_binds\":"<<counters.replacement_binds_total
            <<",\"replacement_failures\":"<<counters.replacements_failed_total
            <<",\"legacy_geometry_capture\":false,\"native_head_mask_requested\":"<<(wuwa_native_mask::state.requested()?"true":"false")
            <<",\"panini_paused_nr\":"<<(wuwa_fp_sensory::panini_state.load()==wuwa_fp_sensory::PaniniState::paused_nr?"true":"false")
            <<",\"native_head_mask_active\":"<<(wuwa_native_mask::state.any_active(now)?"true":"false")
            <<",\"native_mask_newer_ack_rechecks\":"<<wuwa_native_mask::state.newer_ack_rechecks()<<",\"topology_head_mask\":";
        wuwa_topology::runtime.report(file);file<<",\"auto_skin_preparation\":";wuwa_auto_skin::service.report(file);file<<",\"topology_identity\":";wuwa_part_marker::marker.topology_report(file,final||wuwa_log::sink.detailed()||faulted.load());file<<",\"tick\":"<<now<<"}\n";
        // Runtime locks have been released before touching the report file.
        wuwa_log::sink.write(wuwa_log::Topic::render,file.str());
    }catch(...){}
}
template<class Work> void guarded(Work work) noexcept {
    if(!live.load()||faulted.load())return;
    try{work();}catch(...){faulted=true;wuwa_fade::gate.arm(false);}
}
void init_device(device* owner){guarded([&]{runtime.OnInitDevice(owner);});}
bool d3d12(device* owner){return owner&&owner->get_api()==device_api::d3d12;}
bool d3d12_list(command_list* list){return list&&d3d12(list->get_device());}
void destroy_device(device* owner){if(wuwa_part_marker::internal||!d3d12(owner))return;marker_guarded([&]{runtime.OnDestroyDevice(owner);wuwa_part_marker::marker.destroy_device(owner);wuwa_topology::runtime.destroy_device(owner);});}
void init_pipeline(device* owner,pipeline_layout layout,uint32_t count,const pipeline_subobject* objects,pipeline pipeline){
    if(wuwa_part_marker::internal)return;
    guarded([&]{runtime.OnInitPipeline(owner,layout,count,objects,pipeline);});
    marker_guarded([&]{wuwa_part_marker::marker.init_pipeline(owner,layout,count,objects,pipeline);});
}
void destroy_pipeline(device* owner,pipeline pipeline){if(wuwa_part_marker::internal)return;marker_guarded([&]{runtime.OnDestroyPipeline(owner,pipeline);wuwa_part_marker::marker.destroy_pipeline(owner,pipeline);});}
void bind_pipeline(command_list* list,pipeline_stage stages,pipeline pipeline){
    if(wuwa_part_marker::internal)return;
    if((stages&pipeline_stage::pixel_shader)==pipeline_stage::pixel_shader){
        guarded([&]{
            const auto now=GetTickCount64();
            if(wuwa_fade::gate.active(now,fast_foreground_window(now))){
                ++gated_binds;runtime.OnBindPipeline(list,stages,pipeline);
            }else ++stock_binds;
        });
    }
    if(!head_mask_frame_active.load(std::memory_order_relaxed)||!d3d12_list(list))return;
    marker_guarded([&]{wuwa_part_marker::marker.bind(list,stages,pipeline);});
}
void refresh_panini_route(uint64_t /*now*/){
    using namespace wuwa_fp_sensory;
    const auto state=panini_state.load();
    if(state==PaniniState::off||state==PaniniState::allowed)return;
    check_panini_route(state,false,[](const char*){return -1;});
}
void present(command_queue* queue,swapchain*,const rect*,const rect*,uint32_t,const rect*){
    if(queue&&!d3d12(queue->get_device()))return;
    const auto now=GetTickCount64();
    refresh_panini_route(now);
    const auto fg=fast_foreground_window(now);
    const auto settings=wuwa_settings::store.get();
    const bool requested=settings.enable_first_person&&(settings.hide_head||settings.hide_hair);
    wuwa_native_mask::state.request(requested);
    const auto witness=wuwa_render_witness::bus.read();
    const bool active=requested&&(witness.mode==3||wuwa_switch_fade::state.pending()||wuwa_fade::gate.active(now,fg));
    const bool was_active=head_mask_frame_active.exchange(active,std::memory_order_relaxed);
    if(was_active&&!active)marker_guarded([&]{wuwa_part_marker::marker.clear_commands();});
    marker_guarded([&]{wuwa_topology::runtime.present(queue);});
    auto next=next_report.load();
    if(now>=next&&next_report.compare_exchange_strong(next,now+5000)&&!report_pending.exchange(true)){
        if(!report_queue.submit([]{report(GetTickCount64());report_pending=false;}))report_pending=false;
    }
}
void probe_resource(device* d,const resource_desc& desc,const subresource_data* data,resource_usage,resource r){if(!d3d12(d))return;marker_guarded([&]{wuwa_part_marker::marker.resource(d,desc,r);wuwa_topology::runtime.resource_created(d,desc,data,r);});}
void probe_destroy_resource(device* d,resource r){if(wuwa_part_marker::internal||!d3d12(d))return;marker_guarded([&]{wuwa_part_marker::marker.destroy_resource(d,r);wuwa_topology::runtime.resource_destroyed(d,r);});}
void probe_destroy_view(device* d,resource_view v){if(!d3d12(d))return;marker_guarded([&]{wuwa_part_marker::marker.topology_destroy_view(d,v);});}
void probe_targets(command_list* c,uint32_t n,const resource_view* r,resource_view d){if(!head_mask_frame_active.load(std::memory_order_relaxed)||!d3d12_list(c))return;marker_guarded([&]{wuwa_part_marker::marker.targets(c,n,r,d);});}
bool probe_begin(command_list* c,uint32_t n,const render_pass_render_target_desc* r,const render_pass_depth_stencil_desc* d,render_pass_flags){
    if(!head_mask_frame_active.load(std::memory_order_relaxed))return false;
    std::array<resource_view,8> views{};for(uint32_t i=0;i<std::min(n,8U)&&r;++i)views[i]=r[i].view;
    probe_targets(c,std::min(n,8U),views.data(),d?d->view:resource_view{});return false;
}
bool probe_end(command_list* c){if(!head_mask_frame_active.load(std::memory_order_relaxed))return false;probe_targets(c,0,nullptr,{});return false;}
void probe_vertices(command_list* c,uint32_t first,uint32_t count,const resource* buffers,const uint64_t* offsets,const uint32_t* strides){if(!head_mask_frame_active.load(std::memory_order_relaxed)||!d3d12_list(c))return;marker_guarded([&]{wuwa_part_marker::marker.vertices(c,first,count,buffers,offsets,strides);});}
void probe_index(command_list* c,resource b,uint64_t o,uint32_t size){if(!head_mask_frame_active.load(std::memory_order_relaxed)||!d3d12_list(c))return;marker_guarded([&]{wuwa_part_marker::marker.index(c,b,o,size);wuwa_topology::runtime.bound(c,b,o,size);});}
void probe_viewport(command_list* c,uint32_t first,uint32_t count,const viewport* v){if(!head_mask_frame_active.load(std::memory_order_relaxed)||!d3d12_list(c))return;if(count&&v)marker_guarded([&]{wuwa_part_marker::marker.viewport(c,*v,!first&&count==1);});}
void probe_bindings(command_list* c,shader_stage stages,pipeline_layout layout,uint32_t param,const descriptor_table_update& u){if(!head_mask_frame_active.load(std::memory_order_relaxed)||!d3d12_list(c))return;marker_guarded([&]{wuwa_part_marker::marker.binding(c,stages,layout,param,u);});}
void probe_reset(command_list* c){if(!head_mask_frame_active.load(std::memory_order_relaxed)||!d3d12_list(c))return;marker_guarded([&]{wuwa_part_marker::marker.reset(c);wuwa_topology::runtime.reset_list(c);});}
void probe_destroy_list(command_list* c){if(d3d12_list(c))marker_guarded([&]{wuwa_part_marker::marker.destroy_list(c);wuwa_topology::runtime.reset_list(c);});}
bool marker_draw(command_list* c,bool indexed,uint32_t n,uint32_t instances,uint32_t first,int32_t offset,uint32_t instance){
    if(wuwa_part_marker::internal||!indexed||!client_verified||!head_mask_frame_active.load(std::memory_order_relaxed))return false;
    bool replaced=false;marker_guarded([&]{replaced=wuwa_topology::runtime.draw(wuwa_part_marker::marker,c,n,instances,first,offset,instance);});return replaced;
}
bool probe_draw(command_list*,uint32_t,uint32_t,uint32_t,uint32_t){return false;}
bool probe_indexed(command_list* c,uint32_t n,uint32_t instances,uint32_t first,int32_t offset,uint32_t instance){return marker_draw(c,true,n,instances,first,offset,instance);}
void probe_execute(command_queue* queue,command_list* c){if(!head_mask_frame_active.load(std::memory_order_relaxed))return;marker_guarded([&]{wuwa_topology::runtime.executed(queue,c);});}
void probe_secondary(command_list* c,command_list* secondary){if(!head_mask_frame_active.load(std::memory_order_relaxed)||!d3d12_list(c))return;marker_guarded([&]{wuwa_part_marker::marker.secondary(c);wuwa_topology::runtime.secondary(c,secondary);});}
void marker_layout(device* d,uint32_t n,const pipeline_layout_param* p,pipeline_layout l){if(!d3d12(d))return;marker_guarded([&]{wuwa_part_marker::marker.layout(d,n,p,l);});}
void marker_destroy_layout(device* d,pipeline_layout l){if(!d3d12(d))return;marker_guarded([&]{wuwa_part_marker::marker.destroy_layout(d,l);});}
void marker_map(device* d,resource r,uint64_t o,uint64_t n,map_access access,void** data){
    if(wuwa_part_marker::internal||!d3d12(d))return;
    marker_guarded([&]{
        wuwa_part_marker::marker.mapped(d,r,o,n,data);
        if(access!=map_access::read_only)wuwa_topology::runtime.mapped(d,r,o,n,access,data);
    });
}
void marker_unmap(device* d,resource r){if(wuwa_part_marker::internal||!d3d12(d))return;marker_guarded([&]{wuwa_part_marker::marker.unmapped(d,r);wuwa_topology::runtime.unmapped(d,r);});}
void marker_tables(command_list* c,shader_stage s,pipeline_layout l,uint32_t f,uint32_t n,const descriptor_table* t,uint32_t,const uint32_t*){if(!head_mask_frame_active.load(std::memory_order_relaxed)||!d3d12_list(c))return;marker_guarded([&]{wuwa_part_marker::marker.tables(c,s,l,f,n,t);});}
bool marker_update(device* d,uint32_t n,const descriptor_table_update* u){if(d3d12(d))marker_guarded([&]{wuwa_part_marker::marker.update_tables(d,n,u);});return false;}
bool marker_copy(device* d,uint32_t n,const descriptor_table_copy* c){if(d3d12(d))marker_guarded([&]{wuwa_part_marker::marker.copy_tables(d,n,c);});return false;}
void marker_constants(command_list* c,shader_stage s,pipeline_layout l,uint32_t p,uint32_t f,uint32_t n,const void* v){if(!head_mask_frame_active.load(std::memory_order_relaxed)||!d3d12_list(c))return;marker_guarded([&]{wuwa_part_marker::marker.constants(c,s,l,p,f,n,v);});}
void marker_dynamic(command_list* c,uint32_t n,const dynamic_state* states,const uint32_t* values){if(wuwa_part_marker::internal||!head_mask_frame_active.load(std::memory_order_relaxed)||!d3d12_list(c))return;marker_guarded([&]{wuwa_part_marker::marker.dynamic(c,n,states);wuwa_part_marker::marker.topology_dynamic(c,n,states,values);});}
bool topology_update(device* d,const void* data,resource dest,uint64_t offset,uint64_t size){if(d3d12(d))marker_guarded([&]{wuwa_topology::runtime.update(d,data,dest,offset,size);});return false;}
bool topology_update_command(command_list* c,const void* data,resource dest,uint64_t offset,uint64_t size){if(d3d12_list(c))marker_guarded([&]{wuwa_topology::runtime.update(c->get_device(),data,dest,offset,size,false);});return false;}
bool topology_copy(command_list* c,resource source,uint64_t source_offset,resource dest,uint64_t dest_offset,uint64_t size){if(d3d12_list(c))marker_guarded([&]{wuwa_topology::runtime.copied(c,source,source_offset,dest,dest_offset,size);});return false;}
bool topology_copy_resource(command_list* c,resource,resource dest){if(d3d12_list(c))marker_guarded([&]{wuwa_topology::runtime.copied_resource(c,dest);});return false;}
void events(bool enable,bool overlay,bool settings_overlay){
#define PROBE_EVENT(event,callback) if(enable)reshade::register_event<reshade::addon_event::event>(callback);else reshade::unregister_event<reshade::addon_event::event>(callback)
    if(overlay){PROBE_EVENT(reshade_overlay,switch_overlay);}
    if(settings_overlay){PROBE_EVENT(destroy_effect_runtime,destroy_overlay_runtime);}
    PROBE_EVENT(init_device,init_device);PROBE_EVENT(destroy_device,destroy_device);
    PROBE_EVENT(init_pipeline,init_pipeline);PROBE_EVENT(destroy_pipeline,destroy_pipeline);
    PROBE_EVENT(bind_pipeline,bind_pipeline);PROBE_EVENT(present,present);
    PROBE_EVENT(bind_pipeline_states,marker_dynamic);
    PROBE_EVENT(update_buffer_region,topology_update);PROBE_EVENT(update_buffer_region_command,topology_update_command);PROBE_EVENT(copy_buffer_region,topology_copy);
    PROBE_EVENT(copy_resource,topology_copy_resource);
    PROBE_EVENT(init_resource,probe_resource);PROBE_EVENT(destroy_resource,probe_destroy_resource);
    PROBE_EVENT(destroy_resource_view,probe_destroy_view);
    PROBE_EVENT(bind_render_targets_and_depth_stencil,probe_targets);PROBE_EVENT(begin_render_pass,probe_begin);PROBE_EVENT(end_render_pass,probe_end);
    PROBE_EVENT(bind_vertex_buffers,probe_vertices);PROBE_EVENT(bind_index_buffer,probe_index);PROBE_EVENT(bind_viewports,probe_viewport);
    PROBE_EVENT(push_descriptors,probe_bindings);PROBE_EVENT(reset_command_list,probe_reset);PROBE_EVENT(destroy_command_list,probe_destroy_list);
    PROBE_EVENT(draw,probe_draw);PROBE_EVENT(draw_indexed,probe_indexed);
    PROBE_EVENT(execute_command_list,probe_execute);PROBE_EVENT(execute_secondary_command_list,probe_secondary);
    PROBE_EVENT(init_pipeline_layout,marker_layout);PROBE_EVENT(destroy_pipeline_layout,marker_destroy_layout);
    PROBE_EVENT(map_buffer_region,marker_map);PROBE_EVENT(unmap_buffer_region,marker_unmap);PROBE_EVENT(bind_descriptor_tables,marker_tables);
    PROBE_EVENT(update_descriptor_tables,marker_update);PROBE_EVENT(copy_descriptor_tables,marker_copy);PROBE_EVENT(push_constants,marker_constants);
#undef PROBE_EVENT
}
}
bool initialize(HMODULE self,const std::filesystem::path& directory) noexcept {
    std::unique_lock lock(lifecycle_mutex);
    try{
        if(faulted.load())return false;
        if(live.load())return true;
        report_queue.restart();
        if(!runtime_prepared){
            dxc_path=wuwa_embedded_dxc::prepare(self,directory);runtime.set_dxc_runtime_directory(dxc_path);
            runtime_prepared=true;
        }
        runtime.set_enabled(true);
        wuwa_auto_skin::service.start();
        wuwa_topology::runtime.initialize(self);
        marker_guarded([&]{wuwa_part_marker::marker.initialize_identity_only(dxc_path,directory);});marker_guarded([&]{wuwa_part_marker::marker.verified(client_verified);});
        imgui_function_table_instance()=nullptr;
        const auto table=reinterpret_cast<const imgui_function_table*(*)(uint32_t)>(
            GetProcAddress(reshade::internal::get_reshade_module_handle(),"ReShadeGetImGuiFunctionTable"));
        if(table)imgui_function_table_instance()=table(IMGUI_VERSION_NUM);
        overlay_registered=imgui_function_table_instance()!=nullptr;
        const auto host=reshade::internal::get_reshade_module_handle();
        settings_overlay_registered=overlay_registered&&GetProcAddress(host,"ReShadeRegisterOverlay")&&GetProcAddress(host,"ReShadeUnregisterOverlay");
        if(settings_overlay_registered){
            wuwa_overlay_panel::state.enable(true);
            reshade::register_overlay("WuWaCamera",draw_docked_overlay);
        }
        live=true;
        events(true,overlay_registered,settings_overlay_registered);
        wuwa_switch_fade::state.available(overlay_registered);
        wuwa_fade::gate.arm(client_verified);
        next_report=0;
        report(GetTickCount64());
        return true;
    }catch(...){faulted=true;live=false;wuwa_fade::gate.arm(false);report(GetTickCount64());return false;}
}
void set_client_verified(bool verified) noexcept {
    std::unique_lock lock(lifecycle_mutex);
    client_verified=verified;
    marker_guarded([&]{wuwa_part_marker::marker.verified(verified);});
    wuwa_fade::gate.arm(client_verified&&live.load()&&!faulted.load());
}
void shutdown() noexcept {
    std::unique_lock lock(lifecycle_mutex);
    wuwa_fp_sensory::panini_state=wuwa_fp_sensory::PaniniState::off;
    wuwa_fade::gate.arm(false);
    wuwa_switch_fade::state.available(false);
    runtime.set_enabled(false);
    runtime.wait_for_preparations();
    const bool was_live=live.exchange(false);
    if(settings_overlay_registered)reshade::unregister_overlay("WuWaCamera",draw_docked_overlay);
    if(was_live)events(false,overlay_registered,settings_overlay_registered);
    {
        std::scoped_lock overlay_lock(settings_overlay_mutex);
        settings_overlay_registered=false;
        overlay_registered=false;
        wuwa_overlay_panel::state.enable(false);
        wuwa_overlay_panel::renderer.reset();
        imgui_function_table_instance()=nullptr;
    }
    if(!was_live)return;
    head_mask_frame_active=false;
    report_queue.wait();report_queue.stop();
    runtime.reset_devices();
    wuwa_topology::runtime.stop();
    wuwa_auto_skin::service.stop();
    marker_guarded([&]{wuwa_part_marker::marker.shutdown();});
    report(GetTickCount64(),true);
}
#ifdef WUWA_ADDON_LIFECYCLE_FIXTURE
extern "C" __declspec(dllexport) void FixtureHoldTransparencyReport(bool hold){if(hold)report_mutex.lock();else report_mutex.unlock();}
extern "C" __declspec(dllexport) bool FixtureTransparencyReportPending(){return report_pending.load();}
extern "C" __declspec(dllexport) void FixtureWaitTransparencyReport(){report_queue.wait();}
extern "C" __declspec(dllexport) bool FixtureImGuiTableCached(bool seed){
    static const imgui_function_table fixture{};
    if(seed)imgui_function_table_instance()=&fixture;
    return imgui_function_table_instance()!=nullptr;
}
#endif
}

extern "C" __declspec(dllexport) const WuWaCameraExtensionHostV1* __cdecl WuWaCamera_GetExtensionHostV1() {
    return wuwa_ext_host::get_host_v1();
}
