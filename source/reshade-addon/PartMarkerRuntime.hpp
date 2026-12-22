#pragma once
#include "RuntimeLog.hpp"
#include "PartMarkerShader.hpp"
#include "DrawIdentity.hpp"
#include "HeadSectionIdentity.hpp"
#include "MappedBufferEvidence.hpp"
#include "HeadProbeCheckpoint.hpp"
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
#include "EyeIdentityAudit.hpp"
#endif
#include "RenderIdentityWitness.hpp"
#include "TopologyIdentityDiagnostics.hpp"
#include "RuntimeDiagnosticIdentity.hpp"
#include "dxc_bridge.hpp"
#include "pixel_shader_identity.hpp"
#include "deferred_pipeline.hpp"
#include <reshade.hpp>
#include <atomic>
#include <cmath>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <tuple>
#include <unordered_map>

namespace wuwa_part_marker {
using namespace reshade::api;
inline thread_local bool internal{};
struct Internal {bool old=internal;Internal(){internal=true;}~Internal(){internal=old;}};
struct Need {shader_stage stage{};uint32_t reg{},space{},bytes{};};
template<class Bind,class Draw,class Restore>void scoped_marker(Bind bind,Draw draw,Restore restore){
    struct Reset {Restore& restore;~Reset(){restore();}} reset{restore};bind();draw();
}
inline std::vector<Need> shader_needs(const std::string& ir,shader_stage stage){
    const auto end=ir.find("; Resource Bindings:");if(end==std::string::npos)return {};
    const auto definitions=ir.substr(0,end);
    std::vector<uint32_t> sizes;
    const std::regex size_pattern(R"(;\s+\[([0-9]+) x i8\])");
    for(auto it=std::sregex_iterator(definitions.begin(),definitions.end(),size_pattern);it!=std::sregex_iterator();++it)
        sizes.push_back(static_cast<uint32_t>(std::stoul((*it)[1])));
    std::vector<Need> needs;
    const std::regex binding(R"(cbuffer\s+NA\s+NA\s+CB([0-9]+)\s+cb([0-9]+)(?:,space([0-9]+))?)");
    for(auto it=std::sregex_iterator(ir.begin()+static_cast<ptrdiff_t>(end),ir.end(),binding);it!=std::sregex_iterator();++it){
        const auto id=std::stoul((*it)[1]);if(id>=sizes.size())return {};
        needs.push_back({stage,static_cast<uint32_t>(std::stoul((*it)[2])),(*it)[3].matched?static_cast<uint32_t>(std::stoul((*it)[3])):0,sizes[id]});
    }
    return needs;
}
class Marker {
    friend struct MarkerFixture;
    friend struct TopologyFixture;
    bool topology_identity_only_{};
    using Key=std::pair<uintptr_t,uint64_t>;
    struct KeyHash {
        size_t operator()(const Key& k)const noexcept{
            return std::hash<uintptr_t>{}(k.first)^(std::hash<uint64_t>{}(k.second)*0x9e3779b97f4a7c15ULL);
        }
    };
    struct TupleHash {
        size_t operator()(const std::tuple<uintptr_t,uint64_t,uint32_t>& t)const noexcept{
            const auto h1=std::hash<uintptr_t>{}(std::get<0>(t));
            const auto h2=std::hash<uint64_t>{}(std::get<1>(t));
            const auto h3=std::hash<uint32_t>{}(std::get<2>(t));
            return h1^(h2*0x9e3779b97f4a7c15ULL)^(h3*0x517cc1b727220a95ULL);
        }
    };
    using HeapSlot=std::pair<uint64_t,uint32_t>;
    static HeapSlot native_slot(uintptr_t owner,uint64_t table,uint32_t binding,uint32_t array){
        descriptor_heap heap{};uint32_t offset{};reinterpret_cast<device*>(owner)->get_descriptor_heap_offset({table},binding,array,&heap,&offset);return {heap.handle,offset};
    }
    HeapSlot (*resolve_slot_)(uintptr_t,uint64_t,uint32_t,uint32_t)=native_slot;
    struct ViewInfo {uint64_t view{},resource{};uint32_t width{},height{},format{},layers{};};
    static ViewInfo native_view(uintptr_t owner,uint64_t view){
        auto* device=reinterpret_cast<reshade::api::device*>(owner);const auto resource=device->get_resource_from_view({view});
        const auto desc=device->get_resource_desc(resource);
        if(desc.type==resource_type::unknown||desc.type==resource_type::buffer)return {view};
        return {view,resource.handle,desc.texture.width,desc.texture.height,static_cast<uint32_t>(desc.texture.format),desc.texture.depth_or_layers};
    }
    ViewInfo (*describe_view_)(uintptr_t,uint64_t)=native_view;
    struct Shader {std::vector<uint8_t> bytes;std::vector<Need> needs;};
    struct Pipeline {uint64_t hash{},vertex{};pipeline replacement{};std::vector<Need> needs;bool live{},constants_known{};uint64_t layout{};wuwa_draw_identity::Rule identity;bool pixel_contract{},depth_known{};depth_stencil_desc depth_state;};
    struct Range {uint32_t param{};descriptor_range value;bool table{};};
    struct Binding {uint64_t layout{};uint32_t param{},binding{},array{};shader_stage stages{};buffer_range value;};
    struct Table {uint64_t layout{};uint32_t param{};shader_stage stages{};descriptor_table value;};
    struct Constants {uint64_t layout{};uint32_t param{};shader_stage stages{};std::array<uint32_t,64> values{};std::array<bool,64> valid{};};
    struct Command {bool active{true};uintptr_t owner{};uint64_t application{};uint32_t targets{};std::array<uint64_t,8> rts{};uint64_t depth{},index{},index_offset{};uint32_t index_size{};std::array<uint64_t,4> vertices{},vertex_offsets{};std::array<uint32_t,4> strides{};std::array<float,6> viewport{};std::vector<Binding> bindings;std::vector<Table> tables;std::vector<Constants> constants;bool single_viewport{true},depth_changed{};
        void reset_state(){active=false;application=0;targets=0;rts={};depth=0;index=0;index_offset=0;index_size=0;vertices={};vertex_offsets={};strides={};viewport={};bindings.clear();tables.clear();constants.clear();single_viewport=true;depth_changed=false;}
    };
    struct MainPassProof {uintptr_t owner{};std::array<uint64_t,8> rts{};uint64_t depth{},epoch{};std::array<float,6> viewport{};wuwa_render_witness::Frame frame;std::array<unsigned char,144> view;std::array<unsigned char,64> model;};
    std::vector<MainPassProof> main_pass_proofs_;
    uint64_t topology_strict_{},topology_cached_{},topology_pass_continuity_{},topology_async_main_{};std::array<uint64_t,12> topology_rejects_{};
    wuwa_topology_diagnostics::Recorder topology_diagnostics_;
    struct Part {uint64_t hash{},marked_binds{},draws{},samples{},ready_samples{},ready_sequence{};int label{};};
    struct Evidence {Need need;uint32_t param{};uint64_t resource{},offset{},generation{};const char* status{"MISSING_BINDING"};std::vector<unsigned char> bytes;};
    std::mutex mutex_,shader_mutex_;
    std::unordered_map<uint64_t,Shader> shaders_;
    std::unordered_map<uint64_t,std::vector<Need>> vertex_needs_;
    std::unordered_map<uint64_t,wuwa_draw_identity::Rule> vertex_identity_;
    std::unordered_map<uint64_t,bool> pixel_contracts_;
    wuwa_tfr::PreparationQueue preparation_;
    wuwa_tfr::PreparationQueue reports_;
    std::atomic<bool> report_pending_{false};
    std::atomic<uint64_t> report_failures_{};
    using ShaderJob=std::pair<bool,uint64_t>;
    std::map<ShaderJob,std::function<void()>> pending_shaders_;
    std::set<ShaderJob> queued_shaders_;
    std::map<ShaderJob,size_t> pending_shader_bytes_;
    size_t pending_bytes_{};
    void queue_shader(ShaderJob key){
        const auto it=pending_shaders_.find(key);if(it==pending_shaders_.end()||queued_shaders_.contains(key))return;
        if(preparation_.submit([this,key,work=it->second]{
            try{work();}catch(...){++shader_failures_;}
            std::scoped_lock done(shader_mutex_);queued_shaders_.erase(key);pending_shaders_.erase(key);
            if(const auto bytes=pending_shader_bytes_.find(key);bytes!=pending_shader_bytes_.end()){pending_bytes_-=bytes->second;pending_shader_bytes_.erase(bytes);}
            for(const auto& [next,task]:pending_shaders_){(void)task;queue_shader(next);}
        }))queued_shaders_.insert(key);
    }
    bool retain_shader(ShaderJob key,size_t bytes,std::function<void()> work){
        if(pending_shaders_.contains(key))return true;
        if(bytes>64*1024*1024-pending_bytes_)return false;
        pending_bytes_+=bytes;pending_shader_bytes_[key]=bytes;pending_shaders_[key]=std::move(work);queue_shader(key);return true;
    }
    std::filesystem::path runtime_path_;
    std::unordered_map<Key,Pipeline,KeyHash> pipelines_;
    std::unordered_map<uintptr_t,Command> commands_;
    std::unordered_map<uintptr_t,uint32_t> topology_lists_;
    std::unordered_map<Key,uint32_t,KeyHash> topology_primitives_;
    std::unordered_map<Key,std::vector<Range>,KeyHash> layouts_;
    std::unordered_map<Key,std::vector<std::pair<uint32_t,constant_range>>,KeyHash> root_constants_;
    std::unordered_map<std::tuple<uintptr_t,uint64_t,uint32_t>,buffer_range,TupleHash> descriptors_;
    std::vector<std::pair<device*,pipeline>> retained_;
    std::vector<Part> parts_;
    std::map<std::pair<uint64_t,uint32_t>,Part> auxiliary_;
    MappedBuffers buffers_;
    wuwa_head_probe::CheckpointWriter writer_;
    std::filesystem::path directory_;
    uint64_t sequence_{},next_sample_{},next_status_{},limits_{},pipeline_failures_{},samples_ready_{},samples_incomplete_{};
    uint64_t color_scheduled_{},auxiliary_scheduled_{},unmatched_auxiliary_scheduled_{};
    std::array<uint64_t,10> limit_reasons_{};
    std::atomic<uint64_t> shader_failures_{},shader_dump_bytes_{};
    void archive_ir(uint64_t hash,bool vertex,const std::string& ir){
        if((topology_identity_only_&&!wuwa_log::sink.detailed())||directory_.empty()||ir.empty())return;
        shader_dump_bytes_+=ir.size();
        const auto path=directory_/"shaders"/(std::to_string(hash)+(vertex?".vs.ll":".ps.ll"));
        if(!reports_.submit([this,path,text=ir]{
            try{std::ofstream output(path,std::ios::binary);output.write(text.data(),static_cast<std::streamsize>(text.size()));output.close();if(!output)++report_failures_;}
            catch(...){++report_failures_;}
        })){shader_dump_bytes_-=ir.size();++report_failures_;}
    }
    std::atomic<uint64_t> pixel_limit_failures_{},vertex_limit_failures_{},marker_preparation_failures_{},vertex_inspection_failures_{};
    std::atomic<bool> enabled_{false},verified_{false},live_{false};
    std::atomic<bool> faulted_{false};
    std::atomic<size_t> selected_{0};
    using Scope=std::array<uint64_t,4>;
    Scope scope_{};
    uint64_t identity_matches_{},identity_rejections_{};
    std::atomic<bool> head_requested_{false};
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
    wuwa_eye_audit::Budget eye_audit_;
    uint64_t head_would_exclude_{};
#endif
    wuwa_head_sections::Tracker head_sections_;
    uint64_t head_excluded_{},head_body_preserved_{},head_depth_blocked_{},head_unconfirmed_{},head_adopted_resources_{};
    uint64_t head_slice_rejected_{},head_identity_checks_{},head_model_rejected_{},head_view_rejected_{},head_readonly_excluded_{};
    uint64_t head_sample_ceiling_{256};
    std::atomic<uint64_t> capture_until_{UINT64_MAX};
    uint64_t head_scope_reacquisitions_{};
    std::string_view head_model_{};
    struct HeadTrace {uint64_t tick{};Scope scope{};bool requested{},fresh{},output{};int mode{};std::array<uint64_t,13> decisions{};};
    std::array<uint64_t,13> head_decisions_{};
    std::array<HeadTrace,256> head_trace_{};
    uint64_t head_trace_count_{};
    struct HeadEvent {uint64_t tick{};bool requested{};};
    std::array<HeadEvent,32> head_events_{};
    uint64_t head_event_count_{};
    struct HeadIdentityTrace {uint64_t tick{},pixel{},vertex{},index{},offset{};uint32_t first{},count{};wuwa_render_witness::Frame witness;
        bool model{},view{};const char* model_status{};const char* view_status{};std::array<float,16> primitive{},projection{},inverse{};std::array<float,3> translation{};
        uint64_t buffer_generation{},depth{};std::array<uint64_t,8> targets{};std::array<float,6> viewport{};
        unsigned decision{},part{};bool part_confirmed{};};
    std::array<HeadIdentityTrace,64> head_identity_trace_{};
    uint64_t head_identity_trace_count_{},next_identity_trace_{};
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
    std::array<HeadIdentityTrace,16> eye_head_trace_{},eye_hair_trace_{};
    uint64_t eye_head_count_{},eye_hair_count_{};
#endif
    static bool fresh(const wuwa_render_witness::Frame& w,uint64_t now){
        return w.tick&&now>=w.tick&&now-w.tick<=250&&w.pawn&&w.mesh&&w.asset&&w.view_info&&
            std::isfinite(w.fov)&&w.fov>5&&w.fov<175&&
            std::all_of(w.mesh_transform.begin(),w.mesh_transform.end(),[](float v){return std::isfinite(v);});
    }
    void scope(const wuwa_render_witness::Frame& w,uint64_t now){
        if(!fresh(w,now))return;
        const Scope next{w.pawn,w.mesh,w.asset,w.generation};if(next==scope_)return;
        if(scope_[0]){enabled_=false;++head_scope_reacquisitions_;}
        head_sections_.clear();head_model_={};
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
        eye_audit_.clear_scope();
#endif
        scope_=next;
        for(auto& p:parts_){p.label=0;p.samples=0;p.ready_samples=0;p.ready_sequence=0;}
        auxiliary_.clear();next_sample_=0;next_status_=0;
    }
    struct Identity {bool source{},model{},view{};const char* model_status{"NOT_READ"};const char* view_status{"NOT_READ"};
        std::array<float,16> primitive{},projection{},inverse{};std::array<float,3> translation{};bool matched()const{return source&&model&&view;}};
    Identity identity(const Command& state,const Pipeline& p,const wuwa_render_witness::Frame& w,uint64_t now,bool stop_after_model=false,bool detail=false){
        Identity out;out.source=p.identity.valid;
        if(!out.source||!fresh(w,now)||!state.single_viewport)return out;
        const auto& m=p.identity.model;const auto& v=p.identity.view;
        const auto model=constant(state,{shader_stage::vertex,m.reg,m.space,m.bytes},p.layout,64);
        out.model_status=model.status;
        if(detail&&model.bytes.size()==64)std::memcpy(out.primitive.data(),model.bytes.data(),64);
        out.model=model.bytes.size()==64&&wuwa_draw_identity::model_matches(model.bytes.data(),model.bytes.size(),w.mesh_transform);
        if(stop_after_model&&!out.model&&!detail)return out;
        const auto view=constant(state,{shader_stage::vertex,v.reg,v.space,v.bytes},p.layout,1136);
        out.view_status=view.status;
        if(detail&&view.bytes.size()==1136){std::memcpy(out.projection.data(),view.bytes.data(),64);std::memcpy(out.inverse.data(),view.bytes.data()+768,64);std::memcpy(out.translation.data(),view.bytes.data()+1120,12);}
        out.view=view.bytes.size()==1136&&wuwa_draw_identity::view_matches(view.bytes.data(),view.bytes.size(),w.eye,w.rotation,w.fov,state.viewport[2],state.viewport[3]);
        return out;
    }
    void refresh(Pipeline& p){
        if(p.pixel_contract&&p.identity.valid&&p.constants_known)return;
        std::unique_lock ready(shader_mutex_,std::try_to_lock);if(!ready.owns_lock())return;
        queue_shader({true,p.vertex});queue_shader({false,p.hash});
        if(const auto it=vertex_identity_.find(p.vertex);it!=vertex_identity_.end())p.identity=it->second;
        if(const auto it=pixel_contracts_.find(p.hash);it!=pixel_contracts_.end())p.pixel_contract=it->second;
        if(!p.constants_known){const auto it=vertex_needs_.find(p.vertex);
            if(it!=vertex_needs_.end()&&!it->second.empty()){p.needs=it->second;p.constants_known=true;
                if(p.replacement.handle)if(const auto ps=shaders_.find(p.hash);ps!=shaders_.end())p.needs.insert(p.needs.end(),ps->second.needs.begin(),ps->second.needs.end());}}
    }
    bool pipeline_capacity(const Key& key){
        // Identity metadata follows each live game PSO until destroy_pipeline.
        // A cache cutoff drops newly used character materials after scene changes.
        if(topology_identity_only_||pipelines_.contains(key)||pipelines_.size()<8192)return true;
        limit(1);return false;
    }
    static bool foreground(){
        static std::atomic<uint64_t> next_poll{};
        static std::atomic<bool> cached{true};
        const auto now=GetTickCount64();
        if(now>=next_poll.load(std::memory_order_relaxed)){
            next_poll.store(now+50,std::memory_order_relaxed);
            DWORD process{};GetWindowThreadProcessId(GetForegroundWindow(),&process);
            cached.store(process==GetCurrentProcessId(),std::memory_order_relaxed);
        }
        return cached.load(std::memory_order_relaxed);
    }
    bool (*foreground_)()=foreground;
    using Restore=void(*)(command_list*,pipeline);
    static void emit(command_list* list,pipeline original,pipeline replacement,bool indexed,uint32_t count,uint32_t instances,uint32_t first,int32_t vertex,uint32_t first_instance,Restore restore){
        Internal guard;
        // Restore before returning to the host; no clone survives into another draw or ExecuteIndirect.
        scoped_marker([&]{list->bind_pipeline(pipeline_stage::all_graphics,replacement);},
            [&]{if(indexed)list->draw_indexed(count,instances,first,vertex,first_instance);else list->draw(count,instances,first,first_instance);},
            [&]{list->bind_pipeline(pipeline_stage::all_graphics,original);if(restore)restore(list,original);});
    }
    decltype(&emit) emit_=emit;
    void limit(size_t reason){++limits_;++limit_reasons_.at(reason);}
    static uint64_t hash_bytes(const void* bytes,size_t size){const auto* p=static_cast<const uint8_t*>(bytes);uint64_t hash=14695981039346656037ULL;for(size_t i=0;i<size;++i){hash^=p[i];hash*=1099511628211ULL;}return hash;}
    Command* command(command_list* list){
        if(!list)return nullptr;const auto key=reinterpret_cast<uintptr_t>(list);
        if(auto it=commands_.find(key);it!=commands_.end()){it->second.active=true;return &it->second;}
        if(commands_.size()>=128){limit(0);return nullptr;}
        auto& out=commands_[key];out.active=true;out.owner=reinterpret_cast<uintptr_t>(list->get_device());return &out;
    }
    static bool visible(shader_stage flags,shader_stage stage){return (flags&stage)==stage;}
    static void activate_layout(Command& state,uint64_t layout,shader_stage stages){
        // A root signature switch invalidates its arguments, independently for graphics and compute.
        auto scope=stages;
        if((stages&shader_stage::all_graphics)!=static_cast<shader_stage>(0))scope=scope|shader_stage::all_graphics;
        auto prune=[&](auto& values){std::erase_if(values,[&](auto& item){
            if(item.layout!=layout)item.stages=item.stages&~scope;
            return item.stages==static_cast<shader_stage>(0);
        });};
        prune(state.bindings);prune(state.tables);prune(state.constants);
    }
    const Range* range(const Command& command_state,uint64_t layout,uint32_t param,const Need& need){
        const auto it=layouts_.find({command_state.owner,layout});if(it==layouts_.end())return nullptr;
        for(const auto& item:it->second){const auto& r=item.value;
            if(item.param==param&&r.type==descriptor_type::constant_buffer&&r.dx_register_space==need.space&&
                visible(r.visibility,need.stage)&&need.reg>=r.dx_register_index&&need.reg-r.dx_register_index<r.count)return &item;
        }
        return nullptr;
    }
    Evidence constant(const Command& state,const Need& need,uint64_t active_layout,size_t prefix=0){
        Evidence out;out.need=need;buffer_range buffer{};bool found=false;
        const auto capture=prefix?(std::min)(prefix,static_cast<size_t>(need.bytes)):need.bytes;
        for(const auto& item:state.bindings){
            if(item.layout!=active_layout||!visible(item.stages,need.stage))continue;
            const auto* r=range(state,item.layout,item.param,need);
            if(!r||r->table||item.binding!=r->value.binding+need.reg-r->value.dx_register_index)continue;
            buffer=item.value;out.param=item.param;found=true;break;
        }
        if(!found)for(const auto& item:state.tables){
            if(item.layout!=active_layout||!visible(item.stages,need.stage))continue;
            const auto* r=range(state,item.layout,item.param,need);if(!r||!r->table)continue;
            const auto slot=resolve_slot_(state.owner,item.value.handle,r->value.binding+need.reg-r->value.dx_register_index,0);
            const auto descriptor=descriptors_.find({state.owner,slot.first,slot.second});if(descriptor==descriptors_.end())continue;
            buffer=descriptor->second;out.param=item.param;found=true;break;
        }
        if(!found){
            for(const auto& item:state.constants){
                const auto layout=root_constants_.find({state.owner,item.layout});if(item.layout!=active_layout||layout==root_constants_.end()||!visible(item.stages,need.stage))continue;
                for(const auto& [param,r]:layout->second){
                    if(param!=item.param||r.dx_register_index!=need.reg||r.dx_register_space!=need.space||!visible(r.visibility,need.stage)||
                       need.bytes>r.count*4||need.bytes>256||need.bytes%4)continue;
                    const auto words=need.bytes/4;
                    if(!std::all_of(item.valid.begin(),item.valid.begin()+words,[](bool value){return value;}))continue;
                    out.param=param;out.status="OK_ROOT_CONSTANTS";out.bytes.resize(need.bytes);std::memcpy(out.bytes.data(),item.values.data(),need.bytes);return out;
                }
            }
            out.status="MISSING_LAYOUT_OR_CBV";return out;
        }
        out.resource=buffer.buffer.handle;out.offset=buffer.offset;
        if(buffer.size<need.bytes){out.status="CBV_SMALLER_THAN_SHADER_LAYOUT";return out;}
        auto read=buffers_.read(state.owner,buffer.buffer.handle,buffer.offset,capture,need.bytes);
        out.generation=read.generation;out.status=read.status;out.bytes=std::move(read.bytes);
        if(out.bytes.empty()&&need.bytes<=MappedBuffers::max_constant_bytes){
            auto* owner=reinterpret_cast<device*>(state.owner);const auto desc=owner->get_resource_desc(buffer.buffer);
            if(desc.type==resource_type::buffer&&(desc.heap==memory_heap::upload||desc.heap==memory_heap::scratch)&&
                buffer.offset<=desc.buffer.size&&need.bytes<=desc.buffer.size-buffer.offset){
                Internal guard;
                void* pointer{};
                if(owner->map_buffer_region(buffer.buffer,buffer.offset,capture,map_access::read_only,&pointer)){
                    struct Unmap {device* owner;reshade::api::resource buffer;~Unmap(){owner->unmap_buffer_region(buffer);}} unmap{owner,buffer.buffer};
                    if(MappedBuffers::copy_visible(pointer,capture,out.bytes))out.status="OK_CPU_VISIBLE_API_MAPPING";
                    else out.status="CPU_VISIBLE_MAPPING_UNSTABLE";
                }else out.status="CPU_VISIBLE_MAPPING_FAILED";
            }else if(desc.heap==memory_heap::default_)out.status="GPU_ONLY_CONSTANT_NOT_READ_BACK";
        }
        return out;
    }
    void status(uint64_t now){
        if(directory_.empty()&&!topology_identity_only_)return;
        const auto witness=wuwa_render_witness::bus.read();
        head_trace_[head_trace_count_++%head_trace_.size()]={now,scope_,head_requested_,fresh(witness,now),witness.first_person_output,witness.mode,head_decisions_};
        if(report_pending_)return;
        std::ostringstream file;
        file<<'{';wuwa_diagnostic_identity::write(file);file<<',';
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
        eye_audit_.report(file,now);
        file<<"\"head_would_exclude_draws\":"<<head_would_exclude_<<",";
        file<<"\"head_actual_suppressed_draws\":"<<head_excluded_<<",\"head_exclusion_requested\":false,";
        file<<"\"kind\":\"EYE_IDENTITY_READ_ONLY\",\"tick\":"<<now<<",\"enabled\":"<<(enabled_?"true":"false")
#else
        file<<"\"kind\":\"PART_MARKER_DIAGNOSTIC\",\"tick\":"<<now<<",\"enabled\":"<<(enabled_?"true":"false")
#endif
            <<",\"verified_client\":"<<(verified_?"true":"false")<<",\"selected\":"<<selected_+1<<",\"materials\":"<<parts_.size()
            <<",\"faulted\":"<<(faulted_?"true":"false")
            <<",\"shader_failures\":"<<shader_failures_<<",\"pipeline_failures\":"<<pipeline_failures_<<",\"limits\":"<<limits_
            <<",\"pixel_shader_limit_failures\":"<<pixel_limit_failures_<<",\"vertex_shader_limit_failures\":"<<vertex_limit_failures_
            <<",\"marker_preparation_failures\":"<<marker_preparation_failures_<<",\"vertex_inspection_failures\":"<<vertex_inspection_failures_
            <<",\"samples_ready\":"<<samples_ready_<<",\"samples_incomplete\":"<<samples_incomplete_
            <<",\"scheduled\":"<<sequence_<<",\"committed\":"<<writer_.committed()<<",\"write_failures\":"<<writer_.failures()
            <<",\"color_scheduled\":"<<color_scheduled_<<",\"auxiliary_scheduled\":"<<auxiliary_scheduled_
            <<",\"unmatched_auxiliary_scheduled\":"<<unmatched_auxiliary_scheduled_
            <<",\"model_view_matches\":"<<identity_matches_<<",\"model_view_rejections\":"<<identity_rejections_
#ifndef WUWA_EYE_IDENTITY_READ_ONLY
            <<",\"head_exclusion_requested\":"<<(head_requested_?"true":"false")
#endif
            <<",\"head_excluded_draws\":"<<head_excluded_
            <<",\"head_body_preserved\":"<<head_body_preserved_<<",\"head_depth_blocked\":"<<head_depth_blocked_<<",\"head_unconfirmed\":"<<head_unconfirmed_
            <<",\"head_model_candidate\":\""<<head_model_<<"\",\"head_adopted_resources\":"<<head_adopted_resources_
            <<",\"head_slice_rejected\":"<<head_slice_rejected_<<",\"head_identity_checks\":"<<head_identity_checks_
            <<",\"head_model_rejected\":"<<head_model_rejected_<<",\"head_view_rejected\":"<<head_view_rejected_
            <<",\"head_readonly_excluded\":"<<head_readonly_excluded_<<",\"head_sample_ceiling\":"<<head_sample_ceiling_
            <<",\"head_scope_reacquisitions\":"<<head_scope_reacquisitions_
            <<",\"capture_until\":"<<capture_until_<<",\"capture_active\":"<<(now<=capture_until_?"true":"false")
            <<",\"label_pawn\":"<<scope_[0]<<",\"label_mesh\":"<<scope_[1]<<",\"label_asset\":"<<scope_[2]<<",\"label_generation\":"<<scope_[3]
            <<",\"tracked_commands\":"<<commands_.size()<<",\"tracked_pipelines\":"<<pipelines_.size()<<",\"tracked_layouts\":"<<layouts_.size()<<",\"tracked_descriptors\":"<<descriptors_.size()
            <<",\"map_events\":"<<buffers_.map_events<<",\"unmap_events\":"<<buffers_.unmap_events
            <<",\"nested_map_events\":"<<buffers_.nested_map_events<<",\"retained_mapping_unmaps\":"<<buffers_.retained_mapping_unmaps
            <<",\"unmap_copied_bytes\":"<<buffers_.unmap_copied_bytes<<",\"background_status_failures\":"<<report_failures_
            <<",\"cpu_read_failures\":"<<buffers_.read_failures<<",\"buffer_limits\":"<<buffers_.limits<<",\"auxiliary_routes\":"<<auxiliary_.size()
            <<",\"shader_dump_bytes\":"<<shader_dump_bytes_<<",\"limit_reasons\":{";
        const char* reasons[]{"commands","pipelines","clones","layouts","root_constants","root_cbv","tables","descriptor_batch","descriptor_slots","auxiliary_routes"};
        for(size_t i=0;i<limit_reasons_.size();++i){if(i)file<<',';file<<'"'<<reasons[i]<<"\":"<<limit_reasons_[i];}
        file<<"},\"head_hidden\":false,\"game_visual_result_verified\":false,\"actor_identified\":false,\"main_view_identified\":false,\"materials_list\":[";
        for(size_t i=0;i<parts_.size();++i){const auto& part=parts_[i];if(i)file<<',';
            file<<"{\"id\":"<<i+1<<",\"pixel_hash\":"<<part.hash<<",\"label\":"<<part.label<<",\"marked_binds\":"<<part.marked_binds
                <<",\"draws\":"<<part.draws<<",\"samples\":"<<part.samples<<",\"ready_samples\":"<<part.ready_samples<<'}';}
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
        file<<"],\"head_decision_names\":[\"command\",\"attachments\",\"pipeline\",\"witness\",\"buffer\",\"bounds\",\"slice\",\"model\",\"view\",\"consensus\",\"body\",\"depth\",\"would_exclude\"],\"head_trace\":[";
#else
        file<<"],\"head_decision_names\":[\"command\",\"attachments\",\"pipeline\",\"witness\",\"buffer\",\"bounds\",\"slice\",\"model\",\"view\",\"consensus\",\"body\",\"depth\",\"excluded\"],\"head_trace\":[";
#endif
        const auto trace_begin=head_trace_count_>head_trace_.size()?head_trace_count_-head_trace_.size():0;
        for(auto i=trace_begin;i<head_trace_count_;++i){const auto& row=head_trace_[i%head_trace_.size()];if(i!=trace_begin)file<<',';
            file<<"{\"tick\":"<<row.tick<<",\"scope\":[";for(size_t n=0;n<row.scope.size();++n){if(n)file<<',';file<<row.scope[n];}
            file<<"],\"requested\":"<<(row.requested?"true":"false")<<",\"witness_fresh\":"<<(row.fresh?"true":"false")<<",\"first_person_output\":"<<(row.output?"true":"false")<<",\"mode\":"<<row.mode<<",\"decisions\":[";
            for(size_t n=0;n<row.decisions.size();++n){if(n)file<<',';file<<row.decisions[n];}file<<"]}";}
        file<<"],\"head_request_events\":[";
        const auto event_begin=head_event_count_>head_events_.size()?head_event_count_-head_events_.size():0;
        for(auto i=event_begin;i<head_event_count_;++i){const auto& e=head_events_[i%head_events_.size()];if(i!=event_begin)file<<',';file<<"{\"tick\":"<<e.tick<<",\"requested\":"<<(e.requested?"true":"false")<<'}';}
        file<<"],\"head_identity_trace\":[";
        const auto identity_begin=head_identity_trace_count_>head_identity_trace_.size()?head_identity_trace_count_-head_identity_trace_.size():0;
        const auto floats=[&](const auto& values){file<<'[';for(size_t n=0;n<values.size();++n){if(n)file<<',';if(std::isfinite(values[n]))file<<values[n];else file<<"null";}file<<']';};
        const auto write_identity=[&](const HeadIdentityTrace& e){
            file<<"{\"tick\":"<<e.tick<<",\"pixel\":"<<e.pixel<<",\"vertex\":"<<e.vertex<<",\"index\":"<<e.index<<",\"offset\":"<<e.offset<<",\"first\":"<<e.first<<",\"count\":"<<e.count
                <<",\"model\":"<<(e.model?"true":"false")<<",\"view\":"<<(e.view?"true":"false")<<",\"model_status\":\""<<e.model_status<<"\",\"view_status\":\""<<e.view_status<<"\",\"witness_tick\":"<<e.witness.tick
                <<",\"pawn\":"<<e.witness.pawn<<",\"mesh\":"<<e.witness.mesh<<",\"asset\":"<<e.witness.asset<<",\"generation\":"<<e.witness.generation<<",\"fov\":"<<e.witness.fov<<",\"mesh_transform\":";floats(e.witness.mesh_transform);
            file<<",\"eye\":";floats(e.witness.eye);file<<",\"rotation\":";floats(e.witness.rotation);file<<",\"primitive\":";floats(e.primitive);file<<",\"projection\":";floats(e.projection);file<<",\"inverse\":";floats(e.inverse);file<<",\"translation\":";floats(e.translation);
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
            file<<",\"buffer_generation\":"<<e.buffer_generation<<",\"depth\":"<<e.depth<<",\"render_targets\":[";
            for(size_t n=0;n<e.targets.size();++n){if(n)file<<',';file<<e.targets[n];}
            file<<"],\"viewport\":";floats(e.viewport);file<<",\"decision\":"<<e.decision<<",\"part\":"<<e.part<<",\"part_confirmed\":"<<(e.part_confirmed?"true":"false");
#endif
            file<<'}';};
        for(auto i=identity_begin;i<head_identity_trace_count_;++i){if(i!=identity_begin)file<<',';write_identity(head_identity_trace_[i%head_identity_trace_.size()]);}
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
        file<<"],\"eye_head_matches\":"<<eye_head_count_<<",\"eye_hair_matches\":"<<eye_hair_count_<<",\"eye_positive_identity_trace\":[";
        bool positive_comma=false;
        const auto write_positives=[&](const auto& rows,uint64_t count){
            const auto begin=count>rows.size()?count-rows.size():0;
            for(auto i=begin;i<count;++i){if(positive_comma)file<<',';positive_comma=true;write_identity(rows[i%rows.size()]);}
        };
        write_positives(eye_head_trace_,eye_head_count_);write_positives(eye_hair_trace_,eye_hair_count_);
#endif
        file<<"]}\n";
        report_pending_=true;
        if(!reports_.submit([this,text=file.str()]{
            if(topology_identity_only_){if(!wuwa_log::sink.write(wuwa_log::Topic::marker,text))++report_failures_;}
            else{try{std::ofstream output(directory_/"status.json",std::ios::binary|std::ios::trunc);output<<text;output.close();if(!output)++report_failures_;}catch(...){++report_failures_;}}
            report_pending_=false;
        })){report_pending_=false;++report_failures_;}
    }
public:
    ~Marker(){preparation_.stop();reports_.stop();}
    void diagnostic_status(uint64_t now){std::scoped_lock lock(mutex_);if(live_)status(now);}
    struct Ui {bool enabled{},ready{};size_t selected{},count{};uint64_t draws{},marked{},samples{},incomplete{};int label{};};
    Ui ui(){std::scoped_lock lock(mutex_);const auto w=wuwa_render_witness::bus.read();const auto now=GetTickCount64();scope(w,now);const auto i=selected_.load();Ui out{enabled_,false,i,parts_.size(),0,0,samples_ready_,samples_incomplete_,0};if(i<parts_.size()){out.draws=parts_[i].draws;out.marked=parts_[i].marked_binds;out.label=fresh(w,now)?parts_[i].label:0;out.ready=fresh(w,now)&&parts_[i].ready_sequence&&writer_.committed()>=parts_[i].ready_sequence&&!writer_.failures()&&!faulted_&&!limits_;}return out;}
    void select(int direction){std::scoped_lock lock(mutex_);if(parts_.empty())return;const auto count=static_cast<int>(parts_.size());selected_=static_cast<size_t>((static_cast<int>(selected_.load())+direction+count)%count);next_status_=0;}
    void enable(bool value){std::scoped_lock lock(mutex_);scope(wuwa_render_witness::bus.read(),GetTickCount64());enabled_=value&&verified_&&!faulted_;}
    void fault()noexcept{faulted_=true;enabled_=false;head_requested_=false;live_=false;}
    void head_enable(bool value){std::scoped_lock lock(mutex_);scope(wuwa_render_witness::bus.read(),GetTickCount64());head_requested_=value&&verified_&&!faulted_;head_sections_.clear();head_model_={};next_status_=0;
        head_events_[head_event_count_++%head_events_.size()]={GetTickCount64(),head_requested_};
        if(head_requested_){head_sample_ceiling_=(std::max)(head_sample_ceiling_,(std::min)(sequence_+64,uint64_t{384}));
            for(auto& item:auxiliary_){item.second.samples=0;item.second.ready_samples=0;}next_sample_=0;capture_until_=GetTickCount64()+30000;}
    }
    bool head_enabled()const{return head_requested_.load();}
    void label(int value){std::scoped_lock lock(mutex_);const auto now=GetTickCount64();const auto w=wuwa_render_witness::bus.read();scope(w,now);if(fresh(w,now)&&selected_<parts_.size()&&parts_[selected_].ready_sequence&&writer_.committed()>=parts_[selected_].ready_sequence&&!writer_.failures()&&!faulted_)parts_[selected_].label=std::clamp(value,0,5);next_status_=0;status(now);}
    void verified(bool value){verified_=value;if(!value){enabled_=false;head_requested_=false;}}
    void initialize(const std::filesystem::path& runtime,const std::filesystem::path& directory){
        preparation_.restart();reports_.restart();
        {std::scoped_lock lock(shader_mutex_);runtime_path_=runtime;}
        std::scoped_lock lock(mutex_);if(directory_.empty()){
            directory_=directory/"WuWaCameraData"/("part-marker-p"+std::to_string(GetCurrentProcessId())+"-t"+std::to_string(GetTickCount64()));
            std::filesystem::create_directories(directory_/"shaders");
        }
        live_=true;enabled_=false;head_requested_=false;head_sections_.clear();head_model_={};capture_until_=GetTickCount64()+30000;status(GetTickCount64());
    }
    void initialize_identity_only(const std::filesystem::path& runtime,const std::filesystem::path& directory={}){
        topology_identity_only_=true;preparation_.restart();reports_.restart();
        if(!directory.empty()&&wuwa_log::sink.detailed()){
            directory_=directory/"WuWaCameraData"/("head-mask-p"+std::to_string(GetCurrentProcessId()));
            std::filesystem::create_directories(directory_/"shaders");
        }
        {std::scoped_lock lock(shader_mutex_);runtime_path_=runtime;}
        std::scoped_lock lock(mutex_);commands_.clear();topology_lists_.clear();topology_primitives_.clear();main_pass_proofs_.clear();
        live_=true;enabled_=false;head_requested_=false;capture_until_=0;
    }
    struct TopologyBinding {uintptr_t owner{};uint64_t index{},offset{};uint32_t width{},targets{};};
    TopologyBinding topology_binding(command_list* list){
        std::scoped_lock lock(mutex_);const auto found=commands_.find(reinterpret_cast<uintptr_t>(list));
        if(found==commands_.end()||!found->second.active)return {};const auto& c=found->second;
        return {c.owner,c.index,c.index_offset,c.index_size,c.targets};
    }
    void topology_dynamic(command_list* list,uint32_t count,const dynamic_state* states,const uint32_t* values){
        if(!list||!states||!values)return;std::scoped_lock lock(mutex_);
        for(uint32_t i=0;i<count;++i)if(states[i]==dynamic_state::primitive_topology)
            topology_lists_[reinterpret_cast<uintptr_t>(list)]=values[i];
    }
    bool topology_identity(command_list* list,const TopologyBinding& binding,wuwa_render_witness::Frame& matched,uint32_t* failure=nullptr,uint64_t* vertex=nullptr,bool profile_confirmed=false){
        if(failure)*failure=UINT32_MAX;if(vertex)*vertex=0;
        if(!live_||!verified_||faulted_||!foreground_())return false;
        std::scoped_lock lock(mutex_);const auto key=reinterpret_cast<uintptr_t>(list);
        const auto reject=[&](size_t reason){++topology_rejects_[reason];if(failure)*failure=static_cast<uint32_t>(reason);return false;};
        const auto found=commands_.find(key);if(found==commands_.end()||!found->second.active)return reject(0);const auto& c=found->second;
        if(c.owner!=binding.owner||c.index!=binding.index||c.index_offset!=binding.offset||c.index_size!=binding.width||
           c.targets>8||!c.depth||!c.single_viewport)return reject(1);
        const auto primitive=topology_lists_.find(key);const auto declared=topology_primitives_.find({c.owner,c.application});
        const auto topology=primitive!=topology_lists_.end()?primitive->second:declared!=topology_primitives_.end()?declared->second:0;
        if(topology!=static_cast<uint32_t>(primitive_topology::triangle_list))return reject(2);
        const auto pipeline=pipelines_.find({c.owner,c.application});if(pipeline==pipelines_.end())return reject(3);
        auto& p=pipeline->second;refresh(p);if(vertex)*vertex=p.vertex;if(!p.live||!p.identity.valid)return reject(4);
        const auto& m=p.identity.model;const auto& v=p.identity.view;
        const auto model=constant(c,{shader_stage::vertex,m.reg,m.space,m.bytes},p.layout,64);
        if(model.bytes.size()!=64)return reject(5);
        const auto view=constant(c,{shader_stage::vertex,v.reg,v.space,v.bytes},p.layout,1136);
        if(view.bytes.size()!=1136)return reject(6);
        const auto now=GetTickCount64();const auto snapshots=wuwa_render_witness::bus.snapshot();
        if(!fresh(snapshots.current,now)||!snapshots.current.asset_family||
           (snapshots.current.mode==3&&!snapshots.current.first_person_output))return reject(7);
        std::array<unsigned char,144> signature{};std::memcpy(signature.data(),view.bytes.data(),64);std::memcpy(signature.data()+64,view.bytes.data()+768,64);std::memcpy(signature.data()+128,view.bytes.data()+1120,16);
        const bool color=c.targets==7&&std::all_of(c.rts.begin(),c.rts.begin()+7,[](uint64_t value){return value!=0;});
        auto proof=std::find_if(main_pass_proofs_.begin(),main_pass_proofs_.end(),[&](const auto& v){
            return color&&v.owner==c.owner&&v.depth==c.depth&&v.rts==c.rts&&v.viewport==c.viewport&&
                v.epoch==snapshots.scope_epoch&&wuwa_render_witness::Bus::same_scope(v.frame,snapshots.current)&&
                std::memcmp(v.model.data(),model.bytes.data(),v.model.size())==0;
        });
        const bool proven=proof!=main_pass_proofs_.end()&&now>=proof->frame.tick&&now-proof->frame.tick<=100;
        if(proven&&proof->view==signature&&proof->frame.high_eye==snapshots.current.high_eye){matched=proof->frame;++topology_cached_;return true;}
        const auto remember=[&](const wuwa_render_witness::Frame& frame){
            if(!color)return;
            MainPassProof value;value.owner=c.owner;value.rts=c.rts;value.depth=c.depth;value.epoch=snapshots.scope_epoch;value.viewport=c.viewport;value.frame=frame;value.view=signature;std::memcpy(value.model.data(),model.bytes.data(),64);
            if(proof!=main_pass_proofs_.end()){
                *proof=value;
                std::rotate(proof,proof+1,main_pass_proofs_.end());
            }else{
                if(main_pass_proofs_.size()>=32)main_pass_proofs_.erase(main_pass_proofs_.begin());
                main_pass_proofs_.push_back(value);
            }
        };
        std::array<const wuwa_render_witness::Frame*,64> matching_frames{};
        size_t matching_models{};auto candidate=snapshots.current;
        for(size_t i=0;i<snapshots.count;++i){const auto& frame=snapshots.frames[i];
            if(!wuwa_render_witness::Bus::same_scope(frame,snapshots.current)||!fresh(frame,now)||now-frame.tick>100)continue;
            if(!wuwa_draw_identity::model_matches(model.bytes.data(),model.bytes.size(),frame.mesh_transform))continue;
            matching_frames[matching_models++]=&frame;candidate=frame;
            if(wuwa_draw_identity::view_matches(view.bytes.data(),view.bytes.size(),frame.eye,frame.rotation,frame.fov,c.viewport[2],c.viewport[3])){matched=frame;remember(frame);++topology_strict_;return true;}
            // Only previously proven main G-buffer attachments can continue at a
            // new render angle. Actor, eye, FOV and complete perspective remain checked.
            if(proven&&wuwa_draw_identity::perspective_at_eye(view.bytes.data(),view.bytes.size(),frame.eye,frame.fov,c.viewport[2],c.viewport[3])){matched=frame;remember(frame);++topology_pass_continuity_;return true;}
            // Recorded draws retain the same character's earlier model transform
            // while their main view already uses the current camera constants.
            if(proven&&
               frame.tick<snapshots.current.tick&&wuwa_draw_identity::view_matches(view.bytes.data(),view.bytes.size(),
                   snapshots.current.eye,snapshots.current.rotation,snapshots.current.fov,c.viewport[2],c.viewport[3])){
                matched=snapshots.current;remember(matched);++topology_async_main_;return true;
            }
        }
        // Exhaust strict matches before admitting a small camera-origin residual.
        if(c.targets==0||color)for(size_t i=0;i<matching_models;++i){
            const auto& frame=*matching_frames[i];
            constexpr auto tolerance=wuwa_draw_identity::idle_eye_tolerance_cm;
            if(wuwa_draw_identity::view_matches(view.bytes.data(),view.bytes.size(),frame.eye,frame.rotation,frame.fov,c.viewport[2],c.viewport[3],tolerance)){
                matched=frame;remember(frame);++topology_strict_;return true;
            }
            if(proven&&wuwa_draw_identity::perspective_at_eye(view.bytes.data(),view.bytes.size(),frame.eye,frame.fov,c.viewport[2],c.viewport[3],tolerance)){
                matched=frame;remember(frame);++topology_pass_continuity_;return true;
            }
        }
        const uint32_t reason=matching_models?9U:8U;
        if((profile_confirmed||matching_models)&&(c.targets==7||c.targets==0)&&snapshots.current.mode==3&&snapshots.current.first_person_output&&topology_diagnostics_.due(reason,now,snapshots.current.asset_family)){
            wuwa_topology_diagnostics::Sample s;s.tick=now;s.reason=reason;s.epoch=snapshots.scope_epoch;s.pipeline=c.application;s.vertex=p.vertex;
            s.targets=c.targets;s.rts=c.rts;s.depth=c.depth;s.viewport=c.viewport;s.native_count=snapshots.count;s.matching_models=matching_models;
            s.pass_proof=proven;s.profile_confirmed=profile_confirmed;s.current=snapshots.current;s.candidate=candidate;
            s.model_reg=m.reg;s.model_space=m.space;s.model_resource=model.resource;s.model_offset=model.offset;s.model_generation=model.generation;
            s.view_reg=v.reg;s.view_space=v.space;s.view_resource=view.resource;s.view_offset=view.offset;s.view_generation=view.generation;
            s.model_status=model.status;s.view_status=view.status;
            std::memcpy(s.model.data(),model.bytes.data(),s.model.size());std::memcpy(s.view.data(),view.bytes.data(),s.view.size());topology_diagnostics_.record(s);
        }
        return reject(reason);
    }
    void topology_destroy_view(device* owner,resource_view view){
        if(internal)return;std::scoped_lock lock(mutex_);const auto id=reinterpret_cast<uintptr_t>(owner);
        std::erase_if(main_pass_proofs_,[&](const auto& p){return p.owner==id&&(p.depth==view.handle||std::find(p.rts.begin(),p.rts.end(),view.handle)!=p.rts.end());});
    }
    void topology_report(std::ostream& out,bool detailed=true){std::scoped_lock lock(mutex_);detailed=detailed||faulted_;out<<"{\"strict\":"<<topology_strict_<<",\"exact_pass_reuse\":"<<topology_cached_<<",\"main_pass_rotation_continuity\":"<<topology_pass_continuity_<<",\"main_async_model_view\":"<<topology_async_main_<<",\"rejects\":[";for(size_t i=0;i<topology_rejects_.size();++i){if(i)out<<',';out<<topology_rejects_[i];}out<<"],\"detailed_diagnostics\":"<<(detailed?"true":"false")<<",\"diagnostics\":";topology_diagnostics_.report(out,detailed);out<<'}';}
    void shader(uint64_t hash,const std::string& original){
        std::filesystem::path runtime;
        {std::scoped_lock lock(shader_mutex_);if(shaders_.contains(hash)||runtime_path_.empty())return;
        if(shaders_.size()>=128){++shader_failures_;++pixel_limit_failures_;return;}runtime=runtime_path_;}
        try{
            Shader prepared;prepared.needs=shader_needs(original,shader_stage::pixel);
            // Release compiler COM objects before returning to the host, never in DLL detach.
            wuwa_tfr::DxcBridge compiler(runtime);
            const auto patched=marker_shader(original);std::string error;wuwa_tfr::DxilAssemblyValidationOutput validation;
            if(prepared.needs.empty()||!compiler.AssembleAndValidate(patched,prepared.bytes,error,validation))throw std::runtime_error("Marker preparation failed");
            if(!directory_.empty()){std::ofstream file(directory_/"shaders"/(std::to_string(hash)+".ps.ll"),std::ios::binary);file<<original;}
            std::scoped_lock lock(shader_mutex_);shaders_[hash]=std::move(prepared);
        }catch(...){++shader_failures_;++marker_preparation_failures_;}
    }
    void init_pipeline(device* owner,pipeline_layout layout,uint32_t count,const pipeline_subobject* objects,pipeline application){
        if(internal||!live_||!owner||owner->get_api()!=device_api::d3d12||!objects)return;
        bool seven_targets=false,has_rt_count=false,has_depth_format=false,depth_known=false,dynamic_depth=false,post_vertex=false;
        uint32_t rt_count{};format depth_format{};depth_stencil_desc depth_state;uint32_t topology{};
        for(uint32_t i=0;i<count;++i){
            if(objects[i].type==pipeline_subobject_type::render_target_formats){has_rt_count=true;rt_count=objects[i].count;if(objects[i].count==7)seven_targets=true;}
            if(objects[i].type==pipeline_subobject_type::depth_stencil_format&&objects[i].count==1&&objects[i].data){has_depth_format=true;depth_format=*static_cast<const format*>(objects[i].data);}
            if(objects[i].type==pipeline_subobject_type::primitive_topology&&objects[i].count==1&&objects[i].data)topology=static_cast<uint32_t>(*static_cast<const primitive_topology*>(objects[i].data));
            if(objects[i].type==pipeline_subobject_type::depth_stencil_state&&objects[i].count==1&&objects[i].data){depth_state=*static_cast<const depth_stencil_desc*>(objects[i].data);depth_known=true;}
            if(objects[i].type==pipeline_subobject_type::dynamic_pipeline_states&&objects[i].data){
                const auto* values=static_cast<const dynamic_state*>(objects[i].data);
                for(uint32_t j=0;j<objects[i].count;++j)if(values[j]==dynamic_state::depth_enable||values[j]==dynamic_state::depth_write_mask||values[j]==dynamic_state::depth_func)dynamic_depth=true;
            }
            if(objects[i].data&&(objects[i].type==pipeline_subobject_type::geometry_shader||objects[i].type==pipeline_subobject_type::hull_shader||objects[i].type==pipeline_subobject_type::domain_shader||objects[i].type==pipeline_subobject_type::mesh_shader||objects[i].type==pipeline_subobject_type::amplification_shader)){
                const auto& shader=*static_cast<const shader_desc*>(objects[i].data);if(shader.code_size)post_vertex=true;
            }
        }
        if(dynamic_depth)depth_known=false;
        if(post_vertex)return;
        if(!seven_targets&&!enabled_&&!topology_identity_only_)return;
        if(topology_identity_only_&&has_rt_count&&!seven_targets&&!(rt_count==0&&has_depth_format&&depth_format!=format::unknown))return;
        const shader_desc* pixel{};uint64_t hash{};(void)wuwa_tfr::FindDxilPixelShader(count,objects,pixel,hash);
        Shader prepared;std::vector<Need> needs;uint64_t vertex{};bool vertex_known=false,pixel_contract=false;wuwa_draw_identity::Rule rule;
        {std::scoped_lock lock(shader_mutex_);const auto found=shaders_.find(hash);
            if(seven_targets&&enabled_&&found!=shaders_.end()){prepared=found->second;needs=prepared.needs;}
            for(uint32_t i=0;i<count;++i)if(objects[i].type==pipeline_subobject_type::vertex_shader&&objects[i].data){
                const auto& vs=*static_cast<const shader_desc*>(objects[i].data);vertex=hash_bytes(vs.code,vs.code_size);
                if(!topology_identity_only_&&!vertex_needs_.contains(vertex)&&vertex_needs_.size()>=512){
                    const auto stale=std::find_if(vertex_identity_.begin(),vertex_identity_.end(),[&](const auto& entry){return !entry.second.valid&&!pending_shaders_.contains({true,entry.first});});
                    if(stale!=vertex_identity_.end()){vertex_needs_.erase(stale->first);vertex_identity_.erase(stale);}
                    else{++shader_failures_;++vertex_limit_failures_;return;}
                }
                if(!vertex_needs_.contains(vertex)){
                    if(!vs.code||!vs.code_size||vs.code_size>4*1024*1024)return;
                    auto bytes=std::make_shared<std::vector<uint8_t>>(vs.code_size);std::memcpy(bytes->data(),vs.code,vs.code_size);
                    vertex_needs_[vertex]={};vertex_identity_[vertex]={};const auto runtime=runtime_path_;
                    if(!retain_shader({true,vertex},vs.code_size,[this,vertex,runtime,bytes]{
                        wuwa_tfr::DxcBridge compiler(runtime);const auto inspected=compiler.InspectShader(bytes->data(),bytes->size());
                        auto needs=inspected.success?shader_needs(inspected.original_ir,shader_stage::vertex):std::vector<Need>{};
                        auto identity=inspected.success?wuwa_draw_identity::inspect(inspected.original_ir):wuwa_draw_identity::Rule{};
                        const bool failed_main_layout=topology_identity_only_&&!identity.valid&&
                            std::any_of(needs.begin(),needs.end(),[](const auto& need){return need.bytes==6016;});
                        if((identity.valid&&!topology_identity_only_)||failed_main_layout)archive_ir(vertex,true,inspected.original_ir);
                        std::scoped_lock done(shader_mutex_);vertex_needs_[vertex]=std::move(needs);vertex_identity_[vertex]=std::move(identity);
                        if(!inspected.success){++shader_failures_;++vertex_inspection_failures_;}
                    })){vertex_needs_.erase(vertex);vertex_identity_.erase(vertex);++vertex_inspection_failures_;}
                }
                const auto& vertex_requirements=vertex_needs_[vertex];needs.insert(needs.end(),vertex_requirements.begin(),vertex_requirements.end());
                vertex_known=!vertex_requirements.empty();rule=vertex_identity_[vertex];
            }
            if(seven_targets&&pixel&&!topology_identity_only_){
                if(!pixel_contracts_.contains(hash)&&pixel_contracts_.size()<512){
                    if(!pixel->code||!pixel->code_size||pixel->code_size>4*1024*1024)return;
                    auto bytes=std::make_shared<std::vector<uint8_t>>(pixel->code_size);std::memcpy(bytes->data(),pixel->code,pixel->code_size);
                    pixel_contracts_[hash]=false;const auto runtime=runtime_path_;
                    if(!retain_shader({false,hash},pixel->code_size,[this,hash,runtime,bytes]{
                        wuwa_tfr::DxcBridge compiler(runtime);const auto inspected=compiler.InspectShader(bytes->data(),bytes->size());
                        const bool valid=inspected.success&&wuwa_head_sections::main_pixel_contract(inspected.original_ir);
                        if(valid)archive_ir(hash,false,inspected.original_ir);
                        std::scoped_lock done(shader_mutex_);pixel_contracts_[hash]=valid;
                    })){pixel_contracts_.erase(hash);++pixel_limit_failures_;}
                }
                if(const auto policy=pixel_contracts_.find(hash);policy!=pixel_contracts_.end())pixel_contract=policy->second;
            }
        }
        if(!vertex)return;if(post_vertex)pixel_contract=false;
        std::scoped_lock lock(mutex_);if(!live_)return;
        const Key pipeline_key{reinterpret_cast<uintptr_t>(owner),application.handle};
        if(!pipeline_capacity(pipeline_key))return;
        if(topology_identity_only_)topology_primitives_[pipeline_key]=topology;
        if(prepared.bytes.empty()){
            pipelines_[pipeline_key]={hash,vertex,{},std::move(needs),true,vertex_known,layout.handle,rule,pixel_contract,depth_known,depth_state};return;
        }
        if(retained_.size()>=256){limit(2);pipelines_[pipeline_key]={hash,vertex,{},std::move(needs),true,vertex_known,layout.handle,rule,pixel_contract,depth_known,depth_state};return;}
        std::vector<pipeline_subobject> copy(objects,objects+count);auto replacement_shader=*pixel;
        replacement_shader.code=prepared.bytes.data();replacement_shader.code_size=prepared.bytes.size();
        for(auto& object:copy)if(object.type==pipeline_subobject_type::pixel_shader&&object.data==pixel)object.data=&replacement_shader;
        pipeline replacement{};Internal guard;
        if(!owner->create_pipeline(layout,count,copy.data(),&replacement)||!replacement.handle){++pipeline_failures_;return;}
        pipelines_[{reinterpret_cast<uintptr_t>(owner),application.handle}]={hash,vertex,replacement,std::move(needs),true,vertex_known,layout.handle,rule,pixel_contract,depth_known,depth_state};
        retained_.push_back({owner,replacement});
        if(std::none_of(parts_.begin(),parts_.end(),[&](const auto& part){return part.hash==hash;}))parts_.push_back({hash});
    }
    void destroy_pipeline(device* owner,pipeline application){if(internal)return;std::scoped_lock lock(mutex_);const Key key{reinterpret_cast<uintptr_t>(owner),application.handle};pipelines_.erase(key);topology_primitives_.erase(key);}
    void destroy_device(device* owner){
        if(internal)return;std::scoped_lock lock(mutex_);Internal guard;
        for(auto it=retained_.begin();it!=retained_.end();)if(it->first==owner){owner->destroy_pipeline(it->second);it=retained_.erase(it);}else ++it;
        const auto id=reinterpret_cast<uintptr_t>(owner);
        std::erase_if(main_pass_proofs_,[&](const auto& p){return p.owner==id;});
        std::erase_if(pipelines_,[&](const auto& item){return item.first.first==id;});std::erase_if(layouts_,[&](const auto& item){return item.first.first==id;});
        std::erase_if(root_constants_,[&](const auto& item){return item.first.first==id;});std::erase_if(descriptors_,[&](const auto& item){return std::get<0>(item.first)==id;});
        commands_.clear();topology_lists_.clear();std::erase_if(topology_primitives_,[&](const auto& item){return item.first.first==id;});
        buffers_.clear_owner(id);head_sections_.clear();head_model_={};head_requested_=false;(void)writer_.wait();status(GetTickCount64());
    }
    void bind(command_list* list,pipeline_stage stages,pipeline application){
        if(internal||!live_)return;std::scoped_lock lock(mutex_);if(!live_)return;auto* state=command(list);if(!state)return;
        if(stages==pipeline_stage::all_compute||stages==pipeline_stage::ray_tracing_shader)return;
        if(stages!=pipeline_stage::all_graphics&&stages!=pipeline_stage::all){state->application=0;return;}
        state->application=application.handle;state->depth_changed=false;
    }
    void dynamic(command_list* list,uint32_t count,const dynamic_state* states){
        if(internal||!states)return;std::scoped_lock lock(mutex_);
        const auto found=commands_.find(reinterpret_cast<uintptr_t>(list));if(found==commands_.end())return;
        for(uint32_t i=0;i<count;++i)if(states[i]==dynamic_state::depth_enable||states[i]==dynamic_state::depth_write_mask||states[i]==dynamic_state::depth_func)found->second.depth_changed=true;
    }
    bool mark(command_list* list,bool indexed,uint32_t count,uint32_t instances,uint32_t first,int32_t vertex,uint32_t first_instance,Restore restore=nullptr){
        if(internal||!live_||!verified_||faulted_||!enabled_)return false;
        std::scoped_lock lock(mutex_);const auto now=GetTickCount64();const auto w=wuwa_render_witness::bus.read();scope(w,now);
        if(!enabled_||!foreground_()||selected_>=parts_.size()||!count||instances!=1||first_instance)return false;
        const auto recorded=commands_.find(reinterpret_cast<uintptr_t>(list));if(recorded==commands_.end())return false;
        auto* state=&recorded->second;if(state->targets!=7)return false;
        const auto found=pipelines_.find({state->owner,state->application});if(found==pipelines_.end())return false;const auto& p=found->second;
        if(!p.live||!p.replacement.handle||p.hash!=parts_[selected_].hash||!identity(*state,p,w,now).matched()){++identity_rejections_;return false;}
        ++identity_matches_;
        emit_(list,{state->application},p.replacement,indexed,count,instances,first,vertex,first_instance,restore);
        ++parts_[selected_].marked_binds;return true;
    }
    bool exclude_head(command_list* list,bool indexed,uint32_t count,uint32_t instances,uint32_t first,int32_t vertex,uint32_t first_instance){
        if(internal||!live_||!verified_||faulted_||!head_requested_||!indexed||!count||instances!=1||first_instance||vertex)return false;
        std::scoped_lock lock(mutex_);
        const auto reject=[&](size_t reason){++head_decisions_[reason];return false;};
        const auto command=commands_.find(reinterpret_cast<uintptr_t>(list));if(command==commands_.end())return reject(0);const auto& state=command->second;
        if(state.targets!=7||!state.depth||!state.index||(state.index_size!=2&&state.index_size!=4))return reject(1);
        const auto found=pipelines_.find({state.owner,state.application});if(found==pipelines_.end())return reject(2);auto& p=found->second;
        refresh(p);
        if(!p.live||!p.pixel_contract||!p.identity.valid)return reject(2);
        const auto now=GetTickCount64();const auto w=wuwa_render_witness::bus.read();scope(w,now);
        if(!head_requested_||!fresh(w,now)||!w.first_person_output||w.mode!=3)return reject(3);
        auto buffer=buffers_.identity(state.owner,state.index);
        if(!buffer.generation){
            const auto desc=reinterpret_cast<device*>(state.owner)->get_resource_desc({state.index});
            if(desc.type!=resource_type::buffer)return reject(4);buffers_.resource(state.owner,state.index,desc.buffer.size);buffer=buffers_.identity(state.owner,state.index);++head_adopted_resources_;
        }
        const uint64_t bytes=(static_cast<uint64_t>(first)+count)*state.index_size;
        if(!buffer.generation||state.index_offset>buffer.size||bytes>buffer.size-state.index_offset)return reject(5);
        const wuwa_head_sections::Key key{state.owner,state.index,buffer.generation,state.index_offset,state.index_size};
        if(!wuwa_head_sections::possible(first,count)&&!head_sections_.contains(key)){++head_slice_rejected_;return reject(6);}
        const auto known=head_sections_.known(key,first,count);
        if(known.confirmed&&known.part!=wuwa_head_sections::Part::head&&known.part!=wuwa_head_sections::Part::hair){++head_body_preserved_;return reject(10);}
        if(!foreground_())return false;
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
        if(!eye_audit_.take({state.owner,state.application,state.index,buffer.generation,state.index_offset,first,count},now))return false;
        const bool detail=true;
#else
        const bool detail=now>=next_identity_trace_&&known.confirmed&&
            (known.part==wuwa_head_sections::Part::head||known.part==wuwa_head_sections::Part::hair);
#endif
        ++head_identity_checks_;const auto matched=identity(state,p,w,now,true,detail);
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
        auto& audit_row=head_identity_trace_[head_identity_trace_count_++%head_identity_trace_.size()];
        audit_row={now,p.hash,p.vertex,state.index,state.index_offset,first,count,w,
            matched.model,matched.view,matched.model_status,matched.view_status,matched.primitive,matched.projection,matched.inverse,matched.translation};
        audit_row.buffer_generation=buffer.generation;audit_row.depth=state.depth;audit_row.targets=state.rts;audit_row.viewport=state.viewport;
        audit_row.decision=!matched.model?7:!matched.view?8:9;
#else
        if(detail&&(matched.model||(known.confirmed&&(known.part==wuwa_head_sections::Part::head||known.part==wuwa_head_sections::Part::hair)))){
            head_identity_trace_[head_identity_trace_count_++%head_identity_trace_.size()]={now,p.hash,p.vertex,state.index,state.index_offset,first,count,w,
                matched.model,matched.view,matched.model_status,matched.view_status,matched.primitive,matched.projection,matched.inverse,matched.translation};next_identity_trace_=now+500;
        }
#endif
        if(!matched.model){++head_model_rejected_;return reject(7);}if(!matched.view){++head_view_rejected_;return reject(8);}
        const auto part=head_sections_.observe(key,first,count);
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
        audit_row.part=static_cast<unsigned>(part.part);audit_row.part_confirmed=part.confirmed;
        audit_row.decision=!part.confirmed?9:(part.part!=wuwa_head_sections::Part::head&&part.part!=wuwa_head_sections::Part::hair)?10:11;
#endif
        if(!part.confirmed){++head_unconfirmed_;return reject(9);}head_model_=wuwa_head_sections::profiles[part.profile].name;
        if(part.part!=wuwa_head_sections::Part::head&&part.part!=wuwa_head_sections::Part::hair){++head_body_preserved_;return reject(10);}
        const auto compare=p.depth_state.depth_func;
        const bool ordered=compare==compare_op::less||compare==compare_op::less_equal||compare==compare_op::greater||compare==compare_op::greater_equal;
        if(!p.depth_known||state.depth_changed||!p.depth_state.depth_enable||!ordered){++head_depth_blocked_;return reject(11);}
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
        ++head_would_exclude_;++head_decisions_[12];audit_row.decision=12;
        if(part.part==wuwa_head_sections::Part::head)eye_head_trace_[eye_head_count_++%eye_head_trace_.size()]=audit_row;
        else eye_hair_trace_[eye_hair_count_++%eye_hair_trace_.size()]=audit_row;
        eye_audit_.prefer({state.owner,state.application,state.index,buffer.generation,state.index_offset,first,count});
        return false;
#else
        head_readonly_excluded_+=!p.depth_state.depth_write_mask;
        ++head_excluded_;++head_decisions_[12];return true;
#endif
    }
    void targets(command_list* list,uint32_t count,const resource_view* targets,resource_view depth){std::scoped_lock lock(mutex_);if(auto* state=command(list)){state->targets=count;state->depth=depth.handle;state->rts={};for(uint32_t i=0;i<std::min(count,8U)&&targets;++i)state->rts[i]=targets[i].handle;}}
    void index(command_list* list,resource buffer,uint64_t offset,uint32_t size){std::scoped_lock lock(mutex_);if(auto* state=command(list)){state->index=buffer.handle;state->index_offset=offset;state->index_size=size;}}
    void vertices(command_list* list,uint32_t first,uint32_t count,const reshade::api::resource* buffers,const uint64_t* offsets,const uint32_t* strides){
        if(!buffers||first>=4)return;std::scoped_lock lock(mutex_);if(auto* state=command(list))for(uint32_t i=0;i<std::min(count,4-first);++i){
            state->vertices[first+i]=buffers[i].handle;state->vertex_offsets[first+i]=offsets?offsets[i]:0;state->strides[first+i]=strides?strides[i]:0;
        }
    }
    void viewport(command_list* list,const reshade::api::viewport& v,bool single=true){std::scoped_lock lock(mutex_);if(auto* state=command(list)){state->viewport={v.x,v.y,v.width,v.height,v.min_depth,v.max_depth};state->single_viewport=single;}}
    void secondary(command_list* list){std::scoped_lock lock(mutex_);const auto key=reinterpret_cast<uintptr_t>(list);if(auto it=commands_.find(key);it!=commands_.end())it->second.reset_state();topology_lists_.erase(key);}
    void reset(command_list* list){std::scoped_lock lock(mutex_);const auto key=reinterpret_cast<uintptr_t>(list);if(auto it=commands_.find(key);it!=commands_.end())it->second.reset_state();topology_lists_.erase(key);}
    void destroy_list(command_list* list){std::scoped_lock lock(mutex_);const auto key=reinterpret_cast<uintptr_t>(list);commands_.erase(key);topology_lists_.erase(key);}
    void clear_commands(){std::scoped_lock lock(mutex_);for(auto& item:commands_)item.second.reset_state();topology_lists_.clear();}
    void layout(device* owner,uint32_t count,const pipeline_layout_param* params,pipeline_layout layout){
        if(!params||count>64)return;std::scoped_lock lock(mutex_);const Key key{reinterpret_cast<uintptr_t>(owner),layout.handle};
        if(!layouts_.contains(key)&&layouts_.size()>=8192){limit(3);return;}auto& saved=layouts_[key];saved.clear();
        auto& roots=root_constants_[key];roots.clear();
        for(uint32_t i=0;i<count;++i){const auto& p=params[i];
            if(p.type==pipeline_layout_param_type::push_constants)roots.push_back({i,p.push_constants});
            else if(p.type==pipeline_layout_param_type::push_descriptors)saved.push_back({i,p.push_descriptors,false});
            else if(p.type==pipeline_layout_param_type::descriptor_table||p.type==pipeline_layout_param_type::push_descriptors_with_ranges){
                if(p.descriptor_table.count>64)continue;
                for(uint32_t j=0;j<p.descriptor_table.count;++j)saved.push_back({i,p.descriptor_table.ranges[j],p.type==pipeline_layout_param_type::descriptor_table});
            }else if(p.type==pipeline_layout_param_type::descriptor_table_with_flags||p.type==pipeline_layout_param_type::push_descriptors_with_ranges_and_flags){
                if(p.descriptor_table_with_flags.count>64)continue;
                for(uint32_t j=0;j<p.descriptor_table_with_flags.count;++j)saved.push_back({i,p.descriptor_table_with_flags.ranges[j],p.type==pipeline_layout_param_type::descriptor_table_with_flags});
            }
        }
    }
    void destroy_layout(device* owner,pipeline_layout layout){std::scoped_lock lock(mutex_);const Key key{reinterpret_cast<uintptr_t>(owner),layout.handle};layouts_.erase(key);root_constants_.erase(key);}
    void constants(command_list* list,shader_stage stages,pipeline_layout layout,uint32_t param,uint32_t first,uint32_t count,const void* data){
        if(!data||first>64||count>64-first)return;std::scoped_lock lock(mutex_);auto* state=command(list);if(!state)return;
        activate_layout(*state,layout.handle,stages);
        auto found=std::find_if(state->constants.begin(),state->constants.end(),[&](const auto& item){return item.layout==layout.handle&&item.param==param&&item.stages==stages;});
        if(found==state->constants.end()){if(state->constants.size()>=64){limit(4);return;}state->constants.push_back({layout.handle,param,stages,{},{}});found=std::prev(state->constants.end());}
        std::copy_n(static_cast<const uint32_t*>(data),count,found->values.begin()+first);std::fill_n(found->valid.begin()+first,count,true);
    }
    void binding(command_list* list,shader_stage stages,pipeline_layout layout,uint32_t param,const descriptor_table_update& update){
        if(update.type!=descriptor_type::constant_buffer||!update.descriptors||update.count>32)return;
        std::scoped_lock lock(mutex_);auto* state=command(list);if(!state)return;
        activate_layout(*state,layout.handle,stages);
        for(uint32_t i=0;i<update.count;++i){const auto& range=static_cast<const buffer_range*>(update.descriptors)[i];
            std::erase_if(state->bindings,[&](const auto& old){return old.layout==layout.handle&&old.param==param&&old.binding==update.binding+i&&(old.stages&stages)!=static_cast<shader_stage>(0);});
            if(state->bindings.size()>=64){limit(5);return;}state->bindings.push_back({layout.handle,param,update.binding+i,update.array_offset,stages,range});
        }
    }
    void tables(command_list* list,shader_stage stages,pipeline_layout layout,uint32_t first,uint32_t count,const descriptor_table* tables){
        if(!tables||count>64)return;std::scoped_lock lock(mutex_);auto* state=command(list);if(!state)return;
        activate_layout(*state,layout.handle,stages);
        for(uint32_t i=0;i<count;++i){std::erase_if(state->tables,[&](const auto& old){return old.param==first+i&&(old.stages&stages)!=static_cast<shader_stage>(0);});if(state->tables.size()>=64){limit(6);return;}state->tables.push_back({layout.handle,first+i,stages,tables[i]});}
    }
    void update_tables(device* owner,uint32_t count,const descriptor_table_update* updates){
        if(!updates||count>4096)return;std::scoped_lock lock(mutex_);
        for(uint32_t i=0;i<count;++i){const auto& u=updates[i];if(u.count>4096||!u.descriptors){limit(7);continue;}
            for(uint32_t j=0;j<u.count;++j){const auto slot=resolve_slot_(reinterpret_cast<uintptr_t>(owner),u.table.handle,u.binding+j,u.array_offset);
                const auto key=std::make_tuple(reinterpret_cast<uintptr_t>(owner),slot.first,slot.second);
                if(u.type!=descriptor_type::constant_buffer){descriptors_.erase(key);continue;}
                if(descriptors_.size()>=65536&&!descriptors_.contains(key)){limit(8);return;}descriptors_[key]=static_cast<const buffer_range*>(u.descriptors)[j];
            }
        }
    }
    void copy_tables(device* owner,uint32_t count,const descriptor_table_copy* copies){
        if(!copies||count>4096)return;std::scoped_lock lock(mutex_);
        for(uint32_t i=0;i<count;++i){const auto& copy=copies[i];if(copy.count>4096){limit(7);continue;}
            for(uint32_t j=0;j<copy.count;++j){
                const auto from=resolve_slot_(reinterpret_cast<uintptr_t>(owner),copy.source_table.handle,copy.source_binding+j,copy.source_array_offset);
                const auto to=resolve_slot_(reinterpret_cast<uintptr_t>(owner),copy.dest_table.handle,copy.dest_binding+j,copy.dest_array_offset);
                const auto source=descriptors_.find({reinterpret_cast<uintptr_t>(owner),from.first,from.second});const auto dest=std::make_tuple(reinterpret_cast<uintptr_t>(owner),to.first,to.second);
                if(source==descriptors_.end())descriptors_.erase(dest);else if(descriptors_.size()<65536||descriptors_.contains(dest))descriptors_[dest]=source->second;else limit(8);
            }
        }
    }
    void resource(device* owner,const resource_desc& desc,resource buffer){if(desc.type==resource_type::buffer&&(!topology_identity_only_||desc.heap!=memory_heap::default_))buffers_.resource(reinterpret_cast<uintptr_t>(owner),buffer.handle,desc.buffer.size);}
    void destroy_resource(device* owner,reshade::api::resource buffer){const auto id=reinterpret_cast<uintptr_t>(owner);buffers_.destroy(id,buffer.handle);std::scoped_lock lock(mutex_);head_sections_.clear_resource(id,buffer.handle);}
    void mapped(device* owner,reshade::api::resource buffer,uint64_t offset,uint64_t size,void** data){buffers_.mapped(reinterpret_cast<uintptr_t>(owner),buffer.handle,offset,size,data?*data:nullptr);}
    void unmapped(device* owner,reshade::api::resource buffer){buffers_.unmapped(reinterpret_cast<uintptr_t>(owner),buffer.handle);}
    void draw(command_list* list,uint32_t count,uint32_t instances,uint32_t first,int32_t vertex,uint32_t first_instance,bool marked=false,bool excluded=false){
        if(internal||!live_||!verified_||(GetTickCount64()>capture_until_&&!enabled_))return;std::scoped_lock lock(mutex_);if(!live_||!verified_)return;
        const auto now=GetTickCount64();
        if(now>capture_until_&&!enabled_)return;
        if(now<next_sample_||writer_.busy()||sequence_>=head_sample_ceiling_||writer_.failures())return;
        const auto witness=wuwa_render_witness::bus.read();scope(witness,now);
        auto* state=command(list);if(!state)return;const auto pipeline=pipelines_.find({state->owner,state->application});
        if(pipeline==pipelines_.end()||!pipeline->second.live)return;
        refresh(pipeline->second);
        const bool color=pipeline->second.replacement.handle!=0;
        Part* part{};
        if(color){const auto found=std::find_if(parts_.begin(),parts_.end(),[&](const auto& item){return item.hash==pipeline->second.hash;});if(found!=parts_.end())part=&*found;}
        else{
            const auto key=std::make_pair(pipeline->second.vertex,state->targets);
            if(!auxiliary_.contains(key)&&auxiliary_.size()>=256){limit(9);return;}part=&auxiliary_[key];part->hash=pipeline->second.hash;
        }
        if(!part)return;++part->draws;
        if(now<next_sample_||writer_.busy()||sequence_>=head_sample_ceiling_||writer_.failures())return;
        // Background routes must leave room for the actual markable character materials.
        if(!color&&auxiliary_scheduled_>=(head_requested_?192U:96U))return;
        if((part->ready_samples>=2||part->samples>=4)&&(!color||!enabled_||selected_>=parts_.size()||part->hash!=parts_[selected_].hash))return;
        const bool reference_fresh=fresh(witness,now);if(!reference_fresh)return;
        const auto match=identity(*state,pipeline->second,witness,now);
        // Reserve half of the auxiliary quota for draws related to the current model/view.
        if(!color&&!match.matched()&&unmatched_auxiliary_scheduled_>=(head_requested_?96U:48U))return;
        const bool label_eligible=color&&match.matched()&&instances==1&&!first_instance&&state->targets==7;
        std::vector<Evidence> constants;bool constants_complete=!pipeline->second.needs.empty()&&pipeline->second.constants_known;
        for(const auto& need:pipeline->second.needs){constants.push_back(constant(*state,need,pipeline->second.layout));if(constants.back().bytes.size()!=need.bytes)constants_complete=false;}
        std::vector<ViewInfo> views;
        for(uint32_t i=0;i<std::min(state->targets,8U);++i)if(state->rts[i])views.push_back(describe_view_(state->owner,state->rts[i]));
        if(state->depth)views.push_back(describe_view_(state->owner,state->depth));
        const bool targets_complete=(state->targets>0||state->depth)&&!views.empty()&&std::all_of(views.begin(),views.end(),[](const auto& view){return view.resource&&view.width&&view.height;})&&
            std::isfinite(state->viewport[2])&&std::isfinite(state->viewport[3])&&state->viewport[2]>0&&state->viewport[3]>0;
        const bool complete=constants_complete&&targets_complete;
        std::ostringstream metadata;metadata<<"{\"tick\":"<<now<<",\"pixel_hash\":"<<part->hash<<",\"vertex_hash\":"<<pipeline->second.vertex
            <<",\"sample_scope\":\""<<(color?"MARKABLE_COLOR_VERTEX_AND_PIXEL_CONSTANTS":"AUXILIARY_VERTEX_CONSTANTS_ONLY")<<"\""
            <<",\"application_pipeline\":"<<state->application<<",\"pipeline_layout\":"<<pipeline->second.layout<<",\"label\":"<<(label_eligible?part->label:0)<<",\"marked\":"<<(marked?"true":"false")
            <<",\"label_eligible\":"<<(label_eligible?"true":"false")
            <<",\"head_excluded\":"<<(excluded?"true":"false")<<",\"head_model_candidate\":\""<<head_model_<<"\""
            <<",\"main_pixel_contract\":"<<(pipeline->second.pixel_contract?"true":"false")<<",\"depth_state_known\":"<<(pipeline->second.depth_known?"true":"false")
            <<",\"dynamic_depth_changed\":"<<(state->depth_changed?"true":"false")
            <<",\"depth_enable\":"<<(pipeline->second.depth_state.depth_enable?"true":"false")<<",\"depth_write\":"<<(pipeline->second.depth_state.depth_write_mask?"true":"false")
            <<",\"depth_compare\":"<<static_cast<uint32_t>(pipeline->second.depth_state.depth_func)
            <<",\"identity_source_rule\":"<<(match.source?"true":"false")<<",\"current_model_matches\":"<<(match.model?"true":"false")<<",\"actual_view_matches\":"<<(match.view?"true":"false")
            <<",\"model_view_matches\":"<<(match.matched()?"true":"false")
            <<",\"reference_fresh\":"<<(reference_fresh?"true":"false")<<",\"constants_complete\":"<<(constants_complete?"true":"false")
            <<",\"targets_complete\":"<<(targets_complete?"true":"false")<<",\"sample_complete\":"<<(complete?"true":"false")
            <<",\"pawn\":"<<witness.pawn<<",\"mesh\":"<<witness.mesh<<",\"asset\":"<<witness.asset<<",\"native_view\":"<<witness.view_info
            <<",\"reference_tick\":"<<witness.tick<<",\"generation\":"<<witness.generation<<",\"mode\":"<<witness.mode<<",\"fov\":"<<witness.fov;
        auto vector=[&](const char* name,const auto& values){metadata<<",\""<<name<<"\":[";for(size_t i=0;i<values.size();++i){if(i)metadata<<',';metadata<<values[i];}metadata<<']';};
        vector("root",witness.root);vector("eye",witness.eye);vector("rotation",witness.rotation);vector("head_reference",witness.head);vector("mesh_transform",witness.mesh_transform);vector("viewport",state->viewport);vector("render_targets",state->rts);
        vector("vertex_buffers",state->vertices);vector("vertex_offsets",state->vertex_offsets);vector("vertex_strides",state->strides);
        metadata<<",\"head_reference_valid\":"<<(witness.head_valid?"true":"false");
        metadata<<",\"first_person_output\":"<<(witness.first_person_output?"true":"false");
        metadata<<",\"target_descriptions\":[";
        for(size_t i=0;i<views.size();++i){const auto& view=views[i];if(i)metadata<<',';metadata<<"{\"view\":"<<view.view<<",\"resource\":"<<view.resource
            <<",\"width\":"<<view.width<<",\"height\":"<<view.height<<",\"format\":"<<view.format<<",\"layers\":"<<view.layers<<'}';}
        metadata<<']';
        metadata<<",\"depth\":"<<state->depth<<",\"index\":"<<state->index<<",\"index_offset\":"<<state->index_offset
            <<",\"index_size\":"<<state->index_size<<",\"index_count\":"<<count<<",\"instances\":"<<instances<<",\"first_index\":"<<first
            <<",\"vertex_offset\":"<<vertex<<",\"first_instance\":"<<first_instance<<",\"constants\":[";
        for(size_t i=0;i<constants.size();++i){const auto& e=constants[i];if(i)metadata<<',';
            metadata<<"{\"stage\":"<<static_cast<uint32_t>(e.need.stage)<<",\"register\":"<<e.need.reg<<",\"space\":"<<e.need.space
                <<",\"expected_bytes\":"<<e.need.bytes<<",\"root_param\":"<<e.param<<",\"resource\":"<<e.resource<<",\"offset\":"<<e.offset
                <<",\"generation\":"<<e.generation<<",\"status\":\""<<e.status<<"\",\"captured_bytes\":"<<e.bytes.size()<<'}';}
        metadata<<"],\"root_bindings\":[";
        std::set<uint64_t> layouts;
        for(size_t i=0;i<state->bindings.size();++i){const auto& b=state->bindings[i];layouts.insert(b.layout);if(i)metadata<<',';
            metadata<<"{\"layout\":"<<b.layout<<",\"param\":"<<b.param<<",\"binding\":"<<b.binding<<",\"stages\":"<<static_cast<uint32_t>(b.stages)
                <<",\"resource\":"<<b.value.buffer.handle<<",\"offset\":"<<b.value.offset<<",\"size\":"<<b.value.size<<'}';}
        metadata<<"],\"descriptor_tables\":[";
        for(size_t i=0;i<state->tables.size();++i){const auto& t=state->tables[i];layouts.insert(t.layout);if(i)metadata<<',';
            metadata<<"{\"layout\":"<<t.layout<<",\"param\":"<<t.param<<",\"stages\":"<<static_cast<uint32_t>(t.stages)<<",\"table\":"<<t.value.handle<<'}';}
        metadata<<"],\"layout_ranges\":[";bool comma=false;
        for(const auto layout:layouts){const auto found=layouts_.find({state->owner,layout});if(found==layouts_.end())continue;
            for(const auto& r:found->second){if(comma)metadata<<',';comma=true;
                metadata<<"{\"layout\":"<<layout<<",\"param\":"<<r.param<<",\"table\":"<<(r.table?"true":"false")
                    <<",\"type\":"<<static_cast<uint32_t>(r.value.type)<<",\"binding\":"<<r.value.binding<<",\"register\":"<<r.value.dx_register_index
                    <<",\"space\":"<<r.value.dx_register_space<<",\"count\":"<<r.value.count<<",\"stages\":"<<static_cast<uint32_t>(r.value.visibility)<<'}';}}
        metadata<<"],\"actor_identified\":false,\"main_view_identified\":false,\"head_hidden\":false,\"game_visual_result_verified\":false}\n";
        const auto text=metadata.str();
        if(writer_.submit(directory_,sequence_+1,[text,constants=std::move(constants)](const auto& path){
            std::ofstream json;json.exceptions(std::ios::failbit|std::ios::badbit);json.open(path/"sample.json");json<<text;json.close();
            for(size_t i=0;i<constants.size();++i)if(!constants[i].bytes.empty()){
                std::ofstream file;file.exceptions(std::ios::failbit|std::ios::badbit);file.open(path/("constant-"+std::to_string(i)+".bin"),std::ios::binary);
                file.write(reinterpret_cast<const char*>(constants[i].bytes.data()),static_cast<std::streamsize>(constants[i].bytes.size()));file.close();
            }
            std::ofstream commit;commit.exceptions(std::ios::failbit|std::ios::badbit);commit.open(path/"commit.json");commit<<"{\"schema\":1,\"complete_files\":true}\n";commit.close();
        })){
            ++sequence_;if(color)++color_scheduled_;else{++auxiliary_scheduled_;if(!match.matched())++unmatched_auxiliary_scheduled_;}
            ++part->samples;if(complete){++samples_ready_;++part->ready_samples;if(label_eligible)part->ready_sequence=sequence_;}else ++samples_incomplete_;
            next_sample_=now+250;next_status_=0;
        }
    }
    void present(){std::scoped_lock lock(mutex_);const auto now=GetTickCount64();const auto w=wuwa_render_witness::bus.read();scope(w,now);
#ifdef WUWA_EYE_IDENTITY_READ_ONLY
        eye_audit_.frame(now,live_&&verified_&&!faulted_&&foreground_()&&fresh(w,now)&&w.first_person_output&&w.mode==3);
        head_requested_=eye_audit_.active(now);
#endif
        if(now>=next_status_){next_status_=now+2000;status(now);}}
    void shutdown(){enabled_=false;head_requested_=false;live_=false;preparation_.wait();preparation_.stop();reports_.wait();{std::scoped_lock lock(mutex_);(void)writer_.wait();commands_.clear();layouts_.clear();root_constants_.clear();descriptors_.clear();buffers_.suspend();status(GetTickCount64());}reports_.wait();reports_.stop();}
};
inline Marker marker;
}
