#pragma once
#include "PartMarkerRuntime.hpp"
#include "NativeHeadMaskState.hpp"
#include "HeadTopologySliceHints.hpp"
#include "PooledIndexSlices.hpp"
#include "NeckCapPlan.hpp"
#include "TopologyPayload.hpp"
#include "DeveloperTopology.hpp"
#include "AutoSkin.hpp"
#include "FirstPersonSettings.hpp"
#include <span>
#include <limits>
#include <set>
#include <array>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <unordered_map>
#include <bcrypt.h>
#include <d3d12.h>
#include <wrl/client.h>

namespace wuwa_topology {
using namespace reshade::api;
using Key=std::pair<uintptr_t,uint64_t>;
struct KeyHash {
    size_t operator()(const Key& k)const noexcept{
        return std::hash<uintptr_t>{}(k.first)^(std::hash<uint64_t>{}(k.second)*0x9e3779b97f4a7c15ULL);
    }
};
struct RangeKeyHash {
    size_t operator()(const std::pair<uint64_t,size_t>& k)const noexcept{
        return std::hash<uint64_t>{}(k.first)^(std::hash<size_t>{}(k.second)*0x9e3779b97f4a7c15ULL);
    }
};
struct Rewrite {uint32_t tri{},v0{},v1{},v2{};};
struct Profile {
    uint32_t family{},kind{},width{},byte_size{};std::string label;
    std::span<const unsigned char> original,masked;
    std::array<unsigned char,32> original_sha256{};
    std::span<const unsigned char> hidden_bitset;
    std::vector<Rewrite> rewrites;
    bool has_cap{};
    uint32_t required_triangles{};
    bool mask_complete(const std::vector<uint32_t>& prefix,const std::vector<std::pair<uint32_t,uint32_t>>& ranges)const{
        uint32_t covered{};
        for(const auto& [first,end]:ranges){
            if(first>=required_triangles)break;
            covered+=prefix[(std::min)(end,required_triangles)]-prefix[first];
        }
        return prefix[required_triangles]!=0&&covered==prefix[required_triangles];
    }
    size_t original_size()const{return byte_size?byte_size:original.size();}
    bool is_compact()const{return original.empty()&&byte_size!=0;}
    std::vector<unsigned char> build_masked(std::span<const unsigned char> live_original)const{
        if(!is_compact())return std::vector<unsigned char>(masked.begin(),masked.end());
        std::vector<unsigned char> out(live_original.begin(),live_original.end());
        const size_t tri_count=byte_size/(3*width);
        for(size_t t=0;t<tri_count;++t){
            if(hidden_bitset[t>>3]&(1U<<(t&7))){
                const size_t off=t*3*width;
                for(size_t v=1;v<3;++v)std::memcpy(out.data()+off+v*width,live_original.data()+off,width);
            }
        }
        for(const auto& r:rewrites){
            const size_t off=static_cast<size_t>(r.tri)*3*width;
            std::memcpy(out.data()+off,&r.v0,width);
            std::memcpy(out.data()+off+width,&r.v1,width);
            std::memcpy(out.data()+off+2*width,&r.v2,width);
        }
        return out;
    }
    std::vector<unsigned char> head_plan()const{
        std::vector<unsigned char> out(masked.begin(),masked.end());if(!has_cap)return out;
        for(size_t offset=0;offset<out.size();offset+=3*width)
            if(std::memcmp(masked.data()+offset,masked.data()+offset+width,width)||std::memcmp(masked.data()+offset,masked.data()+offset+2*width,width)){
                if(std::memcmp(original.data()+offset,masked.data()+offset,3*width))for(size_t v=0;v<3;++v)std::memcpy(out.data()+offset+v*width,original.data()+offset,width);
            }
        return out;
    }
    std::vector<uint32_t> hidden_prefix;
    bool preserved_hair()const{return kind==2&&!hidden_prefix.empty()&&!hidden_prefix.back();}
    bool valid_range(uint64_t first,uint64_t count)const{
        return count&&first%3==0&&count%3==0&&first<=original_size()/width&&count<=original_size()/width-first;
    }
    uint32_t hidden(uint64_t first,uint64_t count)const{
        if(first%3||count%3||first/3>=hidden_prefix.size()||count/3>hidden_prefix.size()-1-first/3)return 0;
        return hidden_prefix[static_cast<size_t>((first+count)/3)]-hidden_prefix[static_cast<size_t>(first/3)];
    }
};
class Catalog {
    std::vector<Profile> profiles_;
    std::map<std::tuple<uint32_t,uint32_t,uint32_t,uint32_t>,std::set<uint64_t>> spans_;
    static std::array<unsigned char,32> hash_bytes(const unsigned char* data,size_t size){
        BCRYPT_ALG_HANDLE alg{};
        if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("Topology hash provider failed");
        std::array<unsigned char,32> digest{};
        const auto status=BCryptHash(alg,nullptr,0,const_cast<unsigned char*>(data),static_cast<ULONG>(size),digest.data(),static_cast<ULONG>(digest.size()));
        BCryptCloseAlgorithmProvider(alg,0);
        if(status<0)throw std::runtime_error("Topology hash compute failed");
        return digest;
    }
public:
    const std::vector<Profile>& profiles()const{return profiles_;}
    void load(std::span<const unsigned char> bytes){
        if(!profiles_.empty())return;
        size_t cursor{};
        const auto take=[&](size_t size){if(size>bytes.size()-cursor)throw std::runtime_error("Topology catalog truncated");const auto out=bytes.subspan(cursor,size);cursor+=size;return out;};
        const auto integer=[&]{uint32_t out{};const auto value=take(4);std::memcpy(&out,value.data(),4);return out;};
        const auto magic=take(8);
        const bool v1=std::memcmp(magic.data(),"WWTOP001",8)==0;
        const bool v2=std::memcmp(magic.data(),"WWTOP002",8)==0;
        if(!v1&&!v2)throw std::runtime_error("Topology catalog version");
        const auto count=integer();if(!count||count>2048||bytes.size()>512*1024*1024)throw std::runtime_error("Topology catalog count");
        BCRYPT_ALG_HANDLE alg{};
        if(v1&&BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("Topology hash provider failed");
        struct CloseAlg{BCRYPT_ALG_HANDLE h;~CloseAlg(){if(h)BCryptCloseAlgorithmProvider(h,0);}} close_alg{alg};
        std::vector<Profile> profiles;profiles.reserve(count);
        for(uint32_t i=0;i<count;++i){
            Profile p;p.family=integer();p.kind=integer();p.width=integer();const auto size=integer(),name=integer();
            if(!p.family||p.family>128||!p.kind||p.kind>4||(p.width!=2&&p.width!=4)||!size||size>4*1024*1024||size%(3*p.width)||!name||name>2048)throw std::runtime_error("Topology record dimensions");
            p.byte_size=size;
            const auto label=take(name);p.label.assign(reinterpret_cast<const char*>(label.data()),name);
            const size_t tri_count=size/(3*p.width);
            p.required_triangles=static_cast<uint32_t>(tri_count);
            // Mone's trailing MI_Alpha is not always submitted in the main pass.
            // Keep its replacement intact, but require only the preceding sections for camera readiness.
            if(p.family==39&&p.kind==3){
                constexpr struct {const char* label;uint32_t first,triangles;} alpha[]{
                    {"R2T1MoneMd10011-lod0",252693,7028},{"R2T1MoneMd10011-lod1",96660,2702},
                    {"R2T1MoneMd10011-lod2",32337,1204},{"R2T1MoneMd10011-lod3",20583,637},
                    {"R2T1MoneMd10011-lod4",5595,132}};
                for(const auto& section:alpha)
                    if(p.label==section.label&&tri_count==section.first/3+section.triangles)p.required_triangles=section.first/3;
            }
            p.hidden_prefix.reserve(tri_count+1);p.hidden_prefix.push_back(0);
            if(v1){
                const auto a=take(size),b=take(size);p.original=a;p.masked=b;
                if(BCryptHash(alg,nullptr,0,const_cast<unsigned char*>(a.data()),static_cast<ULONG>(size),p.original_sha256.data(),32)<0)throw std::runtime_error("Topology hash compute failed");
                for(size_t offset=0;offset<size;offset+=3*p.width){
                    const bool changed=std::memcmp(a.data()+offset,b.data()+offset,3*p.width)!=0;
                    const bool degenerate=!std::memcmp(b.data()+offset,a.data()+offset,p.width)&&!std::memcmp(b.data()+offset,b.data()+offset+p.width,p.width)&&!std::memcmp(b.data()+offset,b.data()+offset+2*p.width,p.width);
                    if(changed&&!degenerate){if(!wuwa_neck_cap::verified(p.label,p.width,static_cast<uint32_t>(offset/(3*p.width)),a.data()+offset,b.data()+offset))throw std::runtime_error("Topology changed visible vertices");p.has_cap=true;}
                    p.hidden_prefix.push_back(p.hidden_prefix.back()+static_cast<uint32_t>(changed));
                }
            }else{
                const auto digest=take(32);std::memcpy(p.original_sha256.data(),digest.data(),32);
                p.has_cap=take(1)[0]!=0;
                p.hidden_bitset=take((tri_count+7)/8);
                for(size_t t=0;t<tri_count;++t){
                    const bool changed=(p.hidden_bitset[t>>3]&(1U<<(t&7)))!=0;
                    p.hidden_prefix.push_back(p.hidden_prefix.back()+static_cast<uint32_t>(changed));
                }
                const auto rw_count=integer();
                if(rw_count>tri_count)throw std::runtime_error("Topology rewrite count invalid");
                p.rewrites.resize(rw_count);
                for(uint32_t r=0;r<rw_count;++r){
                    p.rewrites[r]={integer(),integer(),integer(),integer()};
                    if(p.rewrites[r].tri>=tri_count)throw std::runtime_error("Topology rewrite slot invalid");
                }
            }
            if(!p.hidden_prefix.back()&&p.kind!=2)throw std::runtime_error("Empty topology plan");profiles.push_back(std::move(p));
        }
        if(cursor!=bytes.size())throw std::runtime_error("Topology catalog trailing bytes");profiles_=std::move(profiles);
        for(const auto& p:profiles_)for(const auto& h:draw_slice_hints)if(p.label==h.label&&p.valid_range(h.first,h.count)&&(p.preserved_hair()||p.hidden(h.first,h.count)||
            wuwa_neck_cap::fallback(p.label,h.first,h.count))){
            spans_[{p.family,p.width,h.first,h.count}].insert(p.original_size());
        }
    }
    bool possible(uint64_t size)const{return std::any_of(profiles_.begin(),profiles_.end(),[&](const auto& p){return p.original_size()==size;});}
    void include_reclassified_spans(const wuwa_developer::Topology& topology){
        for(size_t i=0;i<profiles_.size();++i){
            const auto* classification=topology.find(i);
            if(!classification)continue;
            const auto& p=profiles_[i];
            const auto& base=classification->prefix(p.hidden_prefix,false);
            const auto& high=classification->prefix(p.hidden_prefix,true);
            for(const auto& hint:draw_slice_hints)if(p.label==hint.label&&p.valid_range(hint.first,hint.count)&&
                (base[(hint.first+hint.count)/3]!=base[hint.first/3]||high[(hint.first+hint.count)/3]!=high[hint.first/3]||
                 wuwa_developer::Topology::hides_hair_range(p,classification,hint.first/3,hint.count/3)))
                spans_[{p.family,p.width,hint.first,hint.count}].insert(p.original_size());
        }
    }
    size_t find(std::span<const unsigned char> bytes)const{
        if(!possible(bytes.size()))return SIZE_MAX;
        std::optional<std::array<unsigned char,32>> digest;
        size_t result=SIZE_MAX;
        for(size_t i=0;i<profiles_.size();++i){
            const auto& p=profiles_[i];
            if(p.original_size()!=bytes.size())continue;
            bool match=false;
            if(p.is_compact()){
                if(!digest)digest=hash_bytes(bytes.data(),bytes.size());
                match=(*digest==p.original_sha256);
            }else match=std::ranges::equal(p.original,bytes);
            if(match){if(result!=SIZE_MAX)return SIZE_MAX;result=i;}
        }
        return result;
    }
    uint64_t draw_span(uint32_t family,uint32_t width,uint32_t first,uint32_t count,uint64_t available)const{
        const auto found=spans_.find({family,width,first,count});if(found==spans_.end())return 0;
        const auto end=found->second.upper_bound(available);return end==found->second.begin()?0:*std::prev(end);
    }
    size_t find_slice(const SliceKey& key,std::span<const unsigned char> bytes)const{
        size_t result=SIZE_MAX,size{};bool ambiguous{};
        std::vector<std::pair<size_t,std::array<unsigned char,32>>> cached_hashes;
        const auto prefix_hash=[&](size_t len)->const std::array<unsigned char,32>&{
            for(const auto& item:cached_hashes)if(item.first==len)return item.second;
            cached_hashes.push_back({len,hash_bytes(bytes.data(),len)});
            return cached_hashes.back().second;
        };
        // Read all candidate lengths for shared sections; each match still proves the entire original mesh.
        for(size_t i=0;i<profiles_.size();++i){const auto& p=profiles_[i];
            const size_t psz=p.original_size();
            if(p.family!=key.family||p.width!=key.width||psz>bytes.size()||psz<size)continue;
            const bool match=p.is_compact()?(prefix_hash(psz)==p.original_sha256):std::ranges::equal(p.original,std::span(bytes).first(psz));
            if(!match)continue;
            if(psz==size)ambiguous=true;else{size=psz;result=i;ambiguous=false;}
        }
        return ambiguous?SIZE_MAX:result;
    }
};
class Runtime {
    friend struct TopologyRuntimeFixture;
    struct Buffer {uint64_t size{},generation{},write_seq{};memory_heap heap{};bool candidate{},index{};size_t profile{SIZE_MAX};std::vector<unsigned char> bytes,covered;size_t covered_count{};const void* mapped{};uint64_t mapped_offset{},mapped_size{};uint64_t auto_plan{},auto_offset{};bool auto_checked{},auto_matched{};};
    struct Owned {device* owner{};uint64_t session{};size_t profile{},size{};bool high_eye{},standalone_cap{};resource buffer;unsigned mask_mode{};
#ifdef WUWA_DEVELOPER
        std::optional<wuwa_developer::Cut> custom;bool mask_complete{true};
#endif
        Microsoft::WRL::ComPtr<ID3D12Resource> storage;
    };
    wuwa_developer::Topology developer_topology_;
    unsigned mask_mode_{1};
#ifdef WUWA_DEVELOPER
    std::optional<wuwa_developer::Cut> developer_cut_;
    bool developer_mask_complete_{true};
#endif
    std::vector<unsigned char> catalog_bytes_;
    Catalog catalog_;PooledSlices slices_;std::mutex mutex_;std::unordered_map<Key,Buffer,KeyHash> buffers_;std::vector<Owned> owned_;
    std::unordered_map<size_t,std::vector<unsigned char>> live_originals_;
    uint64_t bindings_{},adoptions_{},span_matches_{};
    struct Observed{uint64_t resource{},size{},offset{};uint32_t width{},family{},first{},count{};};std::vector<Observed> observed_;
    uint64_t generation_{},session_{},shadow_bytes_{},owned_bytes_{};bool live_{},faulted_{};
    struct Coverage {wuwa_render_witness::Frame scope;uint64_t revision{},body{},hair{};uintptr_t owner{};} coverage_;
    struct AutoOwned {uintptr_t owner{};uint64_t plan{},size{};unsigned mode{};resource buffer;Microsoft::WRL::ComPtr<ID3D12Resource> storage;std::vector<uint32_t> required;std::wstring ready_text;};
    std::vector<AutoOwned> auto_owned_;
    uint64_t auto_owned_bytes_{};
    uint64_t auto_revision_{},auto_replayed_{},auto_matches_{},auto_identity_rejected_{},auto_cpu_compares_{},auto_early_uploads_{};
    struct AutoCoverage {wuwa_render_witness::Frame scope;uint64_t plan{},revision{};unsigned mode{};uintptr_t owner{};std::vector<std::pair<uint32_t,uint32_t>> ranges;} auto_coverage_;
    std::unordered_map<std::pair<uint64_t,size_t>,std::vector<std::pair<uint32_t,uint32_t>>,RangeKeyHash> visible_ranges_;
    static void cover_range(std::vector<std::pair<uint32_t,uint32_t>>& ranges,uint32_t first,uint32_t end){
        auto begin=std::lower_bound(ranges.begin(),ranges.end(),first,[](const auto& range,uint32_t value){return range.second<value;});
        if(begin==ranges.end()||begin->first>end){ranges.insert(begin,{first,end});return;}
        if(begin->first<=first&&begin->second>=end)return;
        first=(std::min)(first,begin->first);end=(std::max)(end,begin->second);
        auto next=begin+1;
        while(next!=ranges.end()&&next->first<=end){end=(std::max)(end,next->second);++next;}
        *begin={first,end};ranges.erase(begin+1,next);
    }
    uint64_t candidates_{},exact_{},unknown_{},updates_{},copy_reads_{},copy_failures_{},mutations_{},allocations_{},allocation_failures_{};
    struct LabelStat {size_t profile{};uint64_t draws{},hidden{},both_color{},both_depth{};};
    std::array<LabelStat,16> label_stats_{};size_t label_stat_count_{};
    void note_label(size_t profile,uint64_t hidden,unsigned targets){
        size_t i=0;
        while(i<label_stat_count_&&label_stats_[i].profile!=profile)++i;
        if(i==label_stats_.size())return;
        if(i==label_stat_count_)label_stats_[label_stat_count_++].profile=profile;
        auto& stat=label_stats_[i];
        ++stat.draws;stat.hidden+=hidden;
        if(mask_mode_==3){stat.both_color+=targets==7;stat.both_depth+=targets==0;}
    }
    uint64_t considered_{},identity_rejected_{},replayed_{},hidden_triangles_{},replay_failures_{},max_replays_per_call_{};
    uint64_t cap_draws_{},cap_in_original_draws_{};
    std::set<std::tuple<uintptr_t,uint64_t,uint64_t,uint64_t,uint64_t,uint32_t>> cap_emitted_;
    uint64_t body_draws_{},hair_draws_{},auxiliary_draws_{},main_depth_draws_{},last_replay_{},total_ticks_{},max_ticks_{},frequency_{};
    std::array<uint64_t,8> rejects_{};
    struct DrawSample {
        uint64_t tick{},offset{},hidden{};
        size_t profile{};
        uint32_t family{},first{},count{};
        const char* outcome{};
        uint32_t identity_reason{UINT32_MAX};uint64_t vertex_shader{};
        int32_t vertex_offset{};uint32_t first_instance{},mask_mode{};
    };
    std::array<std::array<DrawSample,64>,5> draw_samples_{};
    std::array<std::array<uint64_t,7>,5> draw_sample_ticks_{};
    std::array<uint64_t,5> draw_sample_counts_{};
    std::array<uint32_t,5> sample_families_{};
    size_t next_sample_group_{};
    uint64_t draw_sample_count_{};
    static bool copy_checked(void* destination,const void* source,size_t bytes)noexcept{
        __try{std::memcpy(destination,source,bytes);return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
    static resource create_buffer(device* owner,const std::vector<unsigned char>& bytes){
        wuwa_part_marker::Internal guard;resource result;
        // D3D12 upload resources must begin in GENERIC_READ (cpu_access in ReShade).
        if(!owner->create_resource(resource_desc(bytes.size(),memory_heap::upload,resource_usage::index_buffer),nullptr,resource_usage::cpu_access,&result))return {};
        void* pointer{};
        if(!owner->map_buffer_region(result,0,bytes.size(),map_access::write_only,&pointer)||!pointer){owner->destroy_resource(result);return {};}
        const bool copied=copy_checked(pointer,bytes.data(),bytes.size());owner->unmap_buffer_region(result);
        if(!copied){owner->destroy_resource(result);return {};}return result;
    }
    using Create=resource(*)(device*,const std::vector<unsigned char>&);
    Create create_=&create_buffer;
    static void replay(command_list* list,resource replacement,resource original,uint64_t offset,uint64_t replacement_offset,uint32_t width,uint32_t count,uint32_t first){
        wuwa_part_marker::Internal guard;
        struct Restore {command_list* list;resource original;uint64_t offset;uint32_t width;~Restore(){list->bind_index_buffer(original,offset,width);}} restore{list,original,offset,width};
        list->bind_index_buffer(replacement,replacement_offset,width);list->draw_indexed(count,1,first,0,0);
    }
    decltype(&replay) replay_=&replay;
    bool auto_draw(const wuwa_auto_skin::Snapshot& snapshot,wuwa_part_marker::Marker& identity,command_list* list,const wuwa_part_marker::Marker::TopologyBinding& binding,Buffer& buffer,uint32_t count,uint32_t first,int32_t vertex,uint32_t first_instance,bool* matched_skin=nullptr){
        if(matched_skin)*matched_skin=false;
        const auto hint=wuwa_render_witness::bus.read();
        if(auto_revision_!=snapshot.revision){auto_revision_=snapshot.revision;auto_coverage_={};wuwa_native_mask::state.clear_applied();}
        if(!snapshot.error.empty())return false;
        const auto plan=std::find_if(snapshot.plans.begin(),snapshot.plans.end(),[&](const auto& p){return p.family==static_cast<uint32_t>(hint.asset_family);});
        if(plan==snapshot.plans.end()){
            const auto failure=std::find_if(snapshot.failures.begin(),snapshot.failures.end(),[&](const auto& f){return std::find(f.families.begin(),f.families.end(),static_cast<uint32_t>(hint.asset_family))!=f.families.end();});
            if(failure!=snapshot.failures.end())wuwa_auto_skin::publish_status(L"自动皮肤：未支持 · "+wuwa_auto_skin::label_for_ui(failure->label)+L" · "+wuwa_auto_skin::label_for_ui(failure->error));
            return false;
        }
        if(binding.targets!=0&&binding.targets!=7)return false;
        // The active player family is not proof that an arbitrary world draw is
        // that skin. Unrelated draws must not publish skin errors or churn UI state.
        if(binding.width!=4||first%3||count%3||first>plan->indices.size()/4||count>plan->indices.size()/4-first)return false;
        if(plan->indices.size()>buffer.size-binding.offset)return false;
        const SliceKey key{binding.owner,binding.index,buffer.generation,binding.offset,4,plan->family};
        const auto identity_id=static_cast<size_t>(plan->id)|(size_t{1}<<63);
        const bool proven=slices_.profile(key)==identity_id;
        const bool complete_cpu=buffer.covered_count==buffer.size&&buffer.bytes.size()==buffer.size;
        const auto early_cpu=complete_cpu?std::span<const unsigned char>{}:slices_.upload(key,plan->indices.size());
        // Overtone buffers have no proven cross-queue COMMON/exclusive contract.
        // Only a complete CPU upload or its mutation-invalidated proof is eligible.
        if(!proven&&!complete_cpu&&early_cpu.size()!=plan->indices.size())return false;
        bool exact=proven;
        if(!proven){
            if(!buffer.auto_checked||buffer.auto_plan!=plan->id||buffer.auto_offset!=binding.offset){
                const auto original=complete_cpu?std::span<const unsigned char>(buffer.bytes).subspan(static_cast<size_t>(binding.offset),plan->indices.size()):early_cpu;
                buffer.auto_plan=plan->id;buffer.auto_offset=binding.offset;buffer.auto_checked=true;
                buffer.auto_matched=std::memcmp(original.data(),plan->indices.data(),plan->indices.size())==0;++auto_cpu_compares_;
            }
            exact=buffer.auto_matched;
            if(exact)slices_.identify_upload(key,identity_id,plan->indices.size(),reinterpret_cast<uintptr_t>(list));
        }
        if(!exact)return false;
        if(matched_skin)*matched_skin=true;
        if(vertex||first_instance){wuwa_auto_skin::publish_status(L"自动皮肤：已匹配索引，但绘制偏移暂不支持");return false;}
        wuwa_render_witness::Frame witness;
        if(!identity.topology_identity(list,binding,witness,nullptr,nullptr,exact)){
            ++auto_identity_rejected_;if(!wuwa_native_mask::state.active(hint.pawn,hint.mesh,hint.asset,GetTickCount64()))wuwa_auto_skin::publish_status(L"自动皮肤：等待角色与主视图身份确认");return false;}
        ++auto_matches_;
        if(witness.asset_family!=static_cast<int>(plan->family)||!wuwa_render_witness::Bus::same_scope(witness,hint))return false;
        const auto settings=wuwa_settings::store.get();const unsigned mode=(settings.hide_head?1U:0U)|(settings.hide_hair?2U:0U);
        if(!mode)return false;
        if(mask_mode_!=mode){mask_mode_=mode;auto_coverage_={};wuwa_native_mask::state.clear_applied();}
        const auto revision=wuwa_native_mask::state.revision();
        if(!wuwa_native_mask::state.requested())return false;
        auto owned=std::find_if(auto_owned_.begin(),auto_owned_.end(),[&](const auto& p){return p.owner==binding.owner&&p.plan==plan->id&&p.mode==mode;});
        if(owned==auto_owned_.end()){
            if(auto_owned_.size()>=256||owned_bytes_+auto_owned_bytes_+plan->indices.size()>512*1024*1024){wuwa_auto_skin::publish_status(L"自动皮肤：裁切缓存已满，请重启游戏");return false;}
            auto masked=plan->indices;
            for(size_t t=0;t<plan->tags.size();++t)if(plan->tags[t]&mode)for(size_t v=1;v<3;++v)std::memcpy(masked.data()+t*12+v*4,masked.data()+t*12,4);
            const auto replacement=create_(reinterpret_cast<device*>(binding.owner),masked);
            if(!replacement.handle){wuwa_auto_skin::publish_status(L"自动皮肤：裁切资源创建失败");return false;}
            AutoOwned value;value.owner=binding.owner;value.plan=plan->id;value.mode=mode;value.buffer=replacement;value.size=masked.size();auto_owned_bytes_+=value.size;
            value.ready_text=L"自动皮肤：已确认 · "+wuwa_auto_skin::label_for_ui(plan->label);
            const auto unsupported=std::count_if(snapshot.failures.begin(),snapshot.failures.end(),[&](const auto& f){return std::find(f.families.begin(),f.families.end(),plan->family)!=f.families.end();});
            if(unsupported)value.ready_text=L"自动皮肤：主网格已确认 · "+wuwa_auto_skin::label_for_ui(plan->label)+L"；另有 "+std::to_wstring(unsupported)+L" 项未支持，非完整适配";
            if(create_==&create_buffer)value.storage.Attach(reinterpret_cast<ID3D12Resource*>(replacement.handle));
            value.required.resize(plan->tags.size()+1);
            for(const auto& run:plan->runs)if(run.selected)for(size_t t=run.first/3;t<(run.first+run.count)/3;++t)value.required[t+1]=static_cast<uint32_t>((plan->tags[t]&mode)!=0);
            for(size_t t=0;t<plan->tags.size();++t)value.required[t+1]+=value.required[t];
            auto_owned_.push_back(std::move(value));owned=std::prev(auto_owned_.end());
        }
        const auto current=wuwa_render_witness::bus.read();
        if(!wuwa_render_witness::Bus::same_scope(current,witness)||!current.mask_output())return false;
        replay_(list,owned->buffer,{binding.index},binding.offset,0,4,count,first);++auto_replayed_;
        if(binding.targets==7){
            auto& proof=auto_coverage_;
            if(proof.plan!=plan->id||proof.owner!=binding.owner||proof.revision!=revision||proof.mode!=mode||proof.scope.tick!=witness.tick||!wuwa_render_witness::Bus::same_scope(proof.scope,witness))proof={witness,plan->id,revision,mode,binding.owner,{}};
            cover_range(proof.ranges,first/3,(first+count)/3);
            uint32_t covered{};for(const auto& range:proof.ranges)covered+=owned->required[range.second]-owned->required[range.first];
            if(owned->required.back()&&covered==owned->required.back()){
                const unsigned parts=settings.hide_head?wuwa_native_mask::State::all:wuwa_native_mask::State::hair;
                wuwa_native_mask::state.feedback(1);wuwa_native_mask::state.acknowledge(revision,witness.pawn,witness.mesh,witness.asset,GetTickCount64(),parts);
                wuwa_auto_skin::publish_status(owned->ready_text);
            }else if(!wuwa_native_mask::state.active(witness.pawn,witness.mesh,witness.asset,GetTickCount64()))wuwa_auto_skin::publish_status(L"自动皮肤：已裁切，等待当前部件完整覆盖");
        }
        return true;
    }
    static void invalidate(Buffer& buffer,uint64_t offset,uint64_t size){
        ++buffer.write_seq;
        buffer.profile=SIZE_MAX;
        buffer.auto_checked=false;
        if(buffer.covered.empty())return;
        if(offset>buffer.size||size>buffer.size-offset){offset=0;size=buffer.size;}
        for(uint64_t i=offset;i<offset+size;++i)if(buffer.covered[static_cast<size_t>(i)]){buffer.covered[static_cast<size_t>(i)]=0;--buffer.covered_count;}
    }
    resource replacement(device* owner,size_t profile,bool high_eye=false,bool standalone_cap=false,resource={}){
        const auto* classification=developer_topology_.find(profile);
        high_eye=high_eye&&!standalone_cap&&(mask_mode_&1)&&classification&&!classification->high_eye_head_prefix.empty();
        for(const auto& item:owned_)if(item.owner==owner&&item.session==session_&&item.profile==profile&&item.high_eye==high_eye&&item.standalone_cap==standalone_cap&&item.mask_mode==mask_mode_
#ifdef WUWA_DEVELOPER
            &&item.custom==developer_cut_
#endif
        ){
#ifdef WUWA_DEVELOPER
            if(!standalone_cap)developer_mask_complete_=item.mask_complete;
#endif
            return item.buffer;
        }
        const auto& p=catalog_.profiles()[profile];std::vector<unsigned char> bytes;
        std::span<const unsigned char> orig_span=p.original;
        if(!standalone_cap&&p.is_compact()){
            const auto found_orig=live_originals_.find(profile);
            if(found_orig==live_originals_.end()||found_orig->second.size()!=p.original_size())return {};
            orig_span=found_orig->second;
        }
        if(standalone_cap){const auto* found=wuwa_neck_cap::find_fallback(p.label);
            if(!found)return {};bytes.resize(found->size*p.width);
            for(size_t i=0;i<found->size;++i){const auto index=wuwa_neck_cap::fallback_index(*found,i);std::memcpy(bytes.data()+i*p.width,&index,p.width);}}
        else if(!(mask_mode_&1))bytes.assign(orig_span.begin(),orig_span.end());
        else bytes=p.build_masked(orig_span);
#ifdef WUWA_DEVELOPER
        bool complete=true;
        if(developer_cut_){
            if(standalone_cap){for(size_t t=0;t<bytes.size()/(3*p.width);++t)if(!(developer_cut_->sides&(t%2?2:1)))
                for(size_t v=1;v<3;++v)std::memcpy(bytes.data()+(t*3+v)*p.width,bytes.data()+t*3*p.width,p.width);}
            else{
                auto result=wuwa_developer::Topology::plan(p,orig_span,*classification,*developer_cut_,true,high_eye);bytes=std::move(result.first);complete=result.second;
                developer_mask_complete_=complete;}
        }
#endif
        if(!standalone_cap&&(mask_mode_&1)
#ifdef WUWA_DEVELOPER
           &&!developer_cut_
#endif
        )wuwa_developer::Topology::apply_head(p,orig_span,classification,bytes,high_eye);
        if(!standalone_cap&&(mask_mode_&2))wuwa_developer::Topology::hide_hair(p,orig_span,classification,bytes);
        if(owned_.size()>=2048||owned_bytes_+bytes.size()>512*1024*1024){++allocation_failures_;
#ifdef WUWA_DEVELOPER
            if(developer_cut_)wuwa_developer::render_failure("DEVELOPER_CACHE_LIMIT");
#endif
            return {};}
        const auto value=create_(owner,bytes);if(!value.handle){++allocation_failures_;
#ifdef WUWA_DEVELOPER
            if(developer_cut_)wuwa_developer::render_failure("DEVELOPER_RESOURCE_CREATION_FAILED");
#endif
            return {};}
        Microsoft::WRL::ComPtr<ID3D12Resource> storage;
        if(create_==&create_buffer)storage.Attach(reinterpret_cast<ID3D12Resource*>(value.handle));
        Owned entry;entry.owner=owner;entry.session=session_;entry.profile=profile;entry.size=bytes.size();
        entry.high_eye=high_eye;entry.standalone_cap=standalone_cap;entry.buffer=value;entry.mask_mode=mask_mode_;
        entry.storage=std::move(storage);owned_.push_back(std::move(entry));
#ifdef WUWA_DEVELOPER
        owned_.back().custom=developer_cut_;owned_.back().mask_complete=complete;
#endif
        owned_bytes_+=bytes.size();++allocations_;return value;
    }
    static bool early_upload_eligible(const Buffer& buffer,uint64_t offset,uint64_t size){
        return buffer.index&&buffer.heap!=memory_heap::upload&&!offset&&size==buffer.size&&size>=12&&size<=4*1024*1024&&size%12==0;
    }
    static bool read_cpu_bytes(const void* data,size_t size,bool double_check,std::vector<unsigned char>& out){
        if(!data)return false;
        out.resize(size);
        if(!copy_checked(out.data(),data,size))return false;
        if(double_check){
            std::vector<unsigned char> second(size);
            if(!copy_checked(second.data(),data,size)||out!=second)return false;
        }
        return true;
    }
    void commit_bytes(Key key,uint64_t generation,uint64_t write_seq,uint64_t offset,std::vector<unsigned char>&& bytes){
        if(!live_||faulted_)return;
        const auto found=buffers_.find(key);
        if(found==buffers_.end()||found->second.generation!=generation||found->second.write_seq!=write_seq)return;
        auto& buffer=found->second;
        const size_t size=bytes.size();
        if(!buffer.candidate){
            if(!early_upload_eligible(buffer,offset,size))return;
            slices_.observe_upload({key.first,key.second,buffer.generation,0,4,0},std::move(bytes));
            ++auto_early_uploads_;
            return;
        }
        if(offset>buffer.size||size>buffer.size-offset)return;
        if(buffer.bytes.empty()){
            if(shadow_bytes_+2*buffer.size>64*1024*1024)return;
            buffer.bytes.resize(static_cast<size_t>(buffer.size));buffer.covered.resize(static_cast<size_t>(buffer.size));shadow_bytes_+=2*buffer.size;
        }
        std::copy(bytes.begin(),bytes.end(),buffer.bytes.begin()+static_cast<ptrdiff_t>(offset));
        for(size_t i=0;i<size;++i)if(!buffer.covered[static_cast<size_t>(offset)+i]){buffer.covered[static_cast<size_t>(offset)+i]=1;++buffer.covered_count;}
        if(buffer.covered_count!=buffer.size)return;
        buffer.profile=catalog_.find(buffer.bytes);
        if(buffer.profile==SIZE_MAX){++unknown_;return;}
        if(catalog_.profiles()[buffer.profile].is_compact()&&!live_originals_.contains(buffer.profile))
            live_originals_.emplace(buffer.profile,buffer.bytes);
        ++exact_;
    }
    void feed(Key key,uint64_t offset,const void* data,size_t size,bool host_upload=false){
        const auto found=buffers_.find(key);if(found==buffers_.end())return;
        auto& buffer=found->second;
        if(!buffer.candidate){
            // A skin upload can precede the background plan after a hot switch.
            // Retain complete R32 triangle-aligned non-upload-heap index uploads in the
            // existing bounded history (64 entries / 32 MiB); never read back GPU buffers
            // or capture generic D3D12 upload-heap Map/Unmap pools.
            if(!data||!early_upload_eligible(buffer,offset,size))return;
            invalidate(buffer,offset,size);
            std::vector<unsigned char> bytes;
            if(!read_cpu_bytes(data,size,!host_upload,bytes)){++copy_failures_;return;}
            commit_bytes(key,buffer.generation,buffer.write_seq,offset,std::move(bytes));
            return;
        }
        invalidate(buffer,offset,size);++mutations_;
        if(!data||offset>buffer.size||size>buffer.size-offset)return;
        std::vector<unsigned char> bytes;
        if(!read_cpu_bytes(data,size,!host_upload,bytes)){++copy_failures_;return;}
        commit_bytes(key,buffer.generation,buffer.write_seq,offset,std::move(bytes));
    }
public:
    void initialize(HMODULE module){
        std::scoped_lock lock(mutex_);
        if(catalog_.profiles().empty()){
            const auto entry=FindResourceW(module,MAKEINTRESOURCEW(110),MAKEINTRESOURCEW(10));const auto loaded=entry?LoadResource(module,entry):nullptr;
            const auto* bytes=loaded?static_cast<const unsigned char*>(LockResource(loaded)):nullptr;
            if(!bytes)throw std::runtime_error("Embedded topology catalog missing");
            catalog_bytes_=unpack_payload({bytes,SizeofResource(module,entry)});catalog_.load(catalog_bytes_);
        }
        if(!developer_topology_.ready()){
            developer_topology_.initialize(module,catalog_.profiles());
            catalog_.include_reclassified_spans(developer_topology_);
        }
        LARGE_INTEGER frequency{};QueryPerformanceFrequency(&frequency);frequency_=static_cast<uint64_t>(frequency.QuadPart);
        ++session_;live_=true;faulted_=false;coverage_={};visible_ranges_.clear();cap_emitted_.clear();
    }
    void resource_created(device* owner,const resource_desc& desc,const subresource_data* initial,resource value){
        if(wuwa_part_marker::internal||desc.type!=resource_type::buffer||!value.handle)return;
        std::scoped_lock lock(mutex_);if(!live_||faulted_)return;
        const Key key{reinterpret_cast<uintptr_t>(owner),value.handle};
        slices_.invalidate(key.first,key.second,0,0,true);
        if(auto old=buffers_.find(key);old!=buffers_.end()){shadow_bytes_-=old->second.bytes.size()+old->second.covered.size();buffers_.erase(old);}
        if(buffers_.size()>=16384)return;
        const bool index=(desc.usage&resource_usage::index_buffer)!=resource_usage{}&&(desc.usage&resource_usage::unordered_access)==resource_usage{};
        const auto skins=wuwa_auto_skin::service.snapshot();
        const bool candidate=index&&(catalog_.possible(desc.buffer.size)||std::any_of(skins->plans.begin(),skins->plans.end(),[&](const auto& p){return p.indices.size()==desc.buffer.size;}));
        Buffer buffer;buffer.size=desc.buffer.size;buffer.generation=++generation_;buffer.heap=desc.heap;buffer.candidate=candidate;buffer.index=index;buffers_[key]=std::move(buffer);
        if(candidate)++candidates_;
        if(index&&initial&&initial->data&&desc.buffer.size<=4*1024*1024)feed(key,0,initial->data,static_cast<size_t>(desc.buffer.size),true);
    }
    void resource_destroyed(device* owner,resource value){
        if(wuwa_part_marker::internal)return;std::scoped_lock lock(mutex_);const auto found=buffers_.find({reinterpret_cast<uintptr_t>(owner),value.handle});
        slices_.invalidate(reinterpret_cast<uintptr_t>(owner),value.handle,0,0,true);
        if(found!=buffers_.end()){shadow_bytes_-=found->second.bytes.size()+found->second.covered.size();buffers_.erase(found);}
    }
    void update(device* owner,const void* data,resource dest,uint64_t offset,uint64_t size,bool host_upload=true){
        if(wuwa_part_marker::internal)return;std::scoped_lock lock(mutex_);if(!live_||faulted_)return;
        slices_.invalidate(reinterpret_cast<uintptr_t>(owner),dest.handle,offset,size);
        if(size>4*1024*1024){const auto found=buffers_.find({reinterpret_cast<uintptr_t>(owner),dest.handle});if(found!=buffers_.end())invalidate(found->second,0,found->second.size);return;}
        ++updates_;feed({reinterpret_cast<uintptr_t>(owner),dest.handle},offset,data,static_cast<size_t>(size),host_upload);
    }
    void copied_resource(command_list* list,resource dest){
        if(wuwa_part_marker::internal||!list)return;update(list->get_device(),nullptr,dest,0,UINT64_MAX);
    }
    void copied(command_list* list,resource source,uint64_t source_offset,resource dest,uint64_t dest_offset,uint64_t size){
        if(wuwa_part_marker::internal||!list)return;auto* owner=list->get_device();const auto id=reinterpret_cast<uintptr_t>(owner);
        const Key dest_key{id,dest.handle};
        uint64_t dest_gen{},dest_seq{};size_t copy_size{};bool candidate{};
        {
            std::scoped_lock lock(mutex_);if(!live_||faulted_)return;
            const auto target=buffers_.find(dest_key);
            if(target==buffers_.end())return;
            if(dest_offset>target->second.size){slices_.invalidate(id,dest.handle,0,UINT64_MAX);return;}
            slices_.invalidate(id,dest.handle,dest_offset,size==UINT64_MAX?target->second.size-dest_offset:size);
            auto& buffer=target->second;
            candidate=buffer.candidate;
            if(!candidate&&(!buffer.index||buffer.heap==memory_heap::upload||dest_offset||buffer.size<12||buffer.size>4*1024*1024||buffer.size%12))return;
            invalidate(buffer,dest_offset,size);
            const auto found=buffers_.find({id,source.handle});
            if(found==buffers_.end()||source_offset>found->second.size){if(candidate)++copy_failures_;return;}
            if(dest_offset>buffer.size){if(candidate)++copy_failures_;return;}
            if(size==UINT64_MAX)size=(std::min)(found->second.size-source_offset,buffer.size-dest_offset);
            if(!candidate&&size!=buffer.size)return;
            if(dest_offset>buffer.size||size>buffer.size-dest_offset||size>found->second.size-source_offset||size>4*1024*1024){if(candidate)++copy_failures_;return;}
            if(found->second.heap!=memory_heap::upload&&found->second.heap!=memory_heap::gpu_upload){if(candidate)++copy_failures_;return;}
            dest_gen=buffer.generation;dest_seq=buffer.write_seq;copy_size=static_cast<size_t>(size);
        }
        // Perform read-only mapping and WC-memory copy outside Runtime::mutex_ so
        // RHIThread and UE ThreadPool workers never stall behind one upload read.
        wuwa_part_marker::Internal guard;void* pointer{};
        if(!owner->map_buffer_region(source,source_offset,copy_size,map_access::read_only,&pointer)||!pointer){
            if(candidate){std::scoped_lock lock(mutex_);++copy_failures_;}
            return;
        }
        std::vector<unsigned char> bytes;
        bool ok{};
        {
            struct Unmap {device* owner;resource source;~Unmap(){owner->unmap_buffer_region(source);}} unmap{owner,source};
            ok=read_cpu_bytes(pointer,copy_size,false,bytes);
        }
        std::scoped_lock lock(mutex_);
        ++copy_reads_;
        if(!ok){++copy_failures_;return;}
        const auto target=buffers_.find(dest_key);
        if(target==buffers_.end()||target->second.generation!=dest_gen||target->second.write_seq!=dest_seq)return;
        if(target->second.candidate)++mutations_;
        commit_bytes(dest_key,dest_gen,dest_seq,dest_offset,std::move(bytes));
    }
    void mapped(device* owner,resource value,uint64_t offset,uint64_t size,map_access access,void** data){
        if(wuwa_part_marker::internal||access==map_access::read_only)return;std::scoped_lock lock(mutex_);
        const auto found=buffers_.find({reinterpret_cast<uintptr_t>(owner),value.handle});
        if(found==buffers_.end())return;
        if(offset<=found->second.size)slices_.invalidate(reinterpret_cast<uintptr_t>(owner),value.handle,offset,(std::min)(size,found->second.size-offset));
        if(found->second.candidate&&data&&*data&&offset<=found->second.size){
            auto& buffer=found->second;invalidate(buffer,offset,size);buffer.mapped=*data;buffer.mapped_offset=offset;buffer.mapped_size=(std::min)(size,buffer.size-offset);
        }
    }
    void unmapped(device* owner,resource value){
        if(wuwa_part_marker::internal)return;
        const Key key{reinterpret_cast<uintptr_t>(owner),value.handle};
        const void* pointer{};uint64_t offset{},size{},gen{},seq{};
        {
            std::scoped_lock lock(mutex_);
            const auto found=buffers_.find(key);
            if(found==buffers_.end()||!found->second.mapped)return;
            auto& buffer=found->second;
            pointer=buffer.mapped;offset=buffer.mapped_offset;size=buffer.mapped_size;
            buffer.mapped=nullptr;
            invalidate(buffer,offset,size);
            gen=buffer.generation;seq=buffer.write_seq;
        }
        if(!pointer||size>4*1024*1024)return;
        std::vector<unsigned char> bytes;
        const bool ok=read_cpu_bytes(pointer,static_cast<size_t>(size),true,bytes);
        std::scoped_lock lock(mutex_);
        if(!ok){++copy_failures_;return;}
        const auto found=buffers_.find(key);
        if(found==buffers_.end()||found->second.generation!=gen||found->second.write_seq!=seq)return;
        if(found->second.candidate)++mutations_;
        commit_bytes(key,gen,seq,offset,std::move(bytes));
    }
    bool draw(wuwa_part_marker::Marker& identity,command_list* list,uint32_t count,uint32_t instances,uint32_t first,int32_t vertex,uint32_t first_instance){
        if(wuwa_part_marker::internal||!list||!wuwa_native_mask::state.requested()||!count||instances!=1)return false;
        const auto binding=identity.topology_binding(list);if(!binding.index)return false;
        std::scoped_lock lock(mutex_);if(!live_||faulted_)return false;
        const auto found=buffers_.find({binding.owner,binding.index});if(found==buffers_.end())return false;auto& buffer=found->second;
        if((binding.width!=2&&binding.width!=4)||binding.offset%binding.width||binding.offset>=buffer.size)return false;
        const auto current_hint=wuwa_render_witness::bus.read();
        const auto skins=wuwa_auto_skin::service.snapshot();
        if(!skins->error.empty())
            return auto_draw(*skins,identity,list,binding,buffer,count,first,vertex,first_instance);
        if(std::find(skins->families.begin(),skins->families.end(),static_cast<uint32_t>(current_hint.asset_family))!=skins->families.end()){
            bool matched_skin{};
            if(auto_draw(*skins,identity,list,binding,buffer,count,first,vertex,first_instance,&matched_skin))return true;
            if(matched_skin)return false;
        }
        const SliceKey slice{binding.owner,binding.index,buffer.generation,binding.offset,binding.width,static_cast<uint32_t>(current_hint.asset_family)};
        const bool full=buffer.profile!=SIZE_MAX;
        auto profile_index=full?buffer.profile:slices_.profile(slice);
        if(profile_index!=SIZE_MAX&&(profile_index&(size_t{1}<<63)))profile_index=SIZE_MAX;
        const auto note_draw=[&](size_t result,const char* outcome,uint64_t hidden=0,uint32_t reason=UINT32_MAX,uint64_t shader=0){
            if(!current_hint.mask_output()||binding.targets!=7)return;
            if(current_hint.asset_family<=0)return;
            const auto found=std::find(sample_families_.begin(),sample_families_.end(),slice.family);
            auto group=static_cast<size_t>(found-sample_families_.begin());
            if(found==sample_families_.end()){
                group=next_sample_group_++%sample_families_.size();
                sample_families_[group]=slice.family;
                draw_sample_counts_[group]=0;draw_sample_ticks_[group]={};
            }
            const auto now=GetTickCount64();
            auto& tick=draw_sample_ticks_[group][result];
            if(tick&&now-tick<150&&!(result==0&&profile_index!=SIZE_MAX))return;
            tick=now;
            ++draw_sample_count_;
            auto& samples=draw_samples_[group];
            // Early rejections never selected a mask. Report only the mode used for this draw.
            const unsigned mode=result>=2&&result<=5?mask_mode_:0;
            samples[draw_sample_counts_[group]++%samples.size()]={now,binding.offset,hidden,profile_index,slice.family,first,count,outcome,reason,shader,vertex,first_instance,mode};
        };
        const auto span=profile_index==SIZE_MAX?catalog_.draw_span(slice.family,binding.width,first,count,buffer.size-binding.offset):0;
        if(vertex||first_instance){
            if(profile_index!=SIZE_MAX||span)note_draw(6,"draw_arguments_unsupported");
            return false;
        }
        if(profile_index==SIZE_MAX&&!span)return false;
        ++considered_;
        const auto upload=span?slices_.upload(slice,span):std::span<const unsigned char>{};
        if(profile_index==SIZE_MAX&&upload.empty()&&slices_.known(slice))return false;
        wuwa_render_witness::Frame witness;
        LARGE_INTEGER before{},after{};QueryPerformanceCounter(&before);
        uint32_t identity_reason{};uint64_t vertex_shader{};
        if(!identity.topology_identity(list,binding,witness,&identity_reason,&vertex_shader,profile_index!=SIZE_MAX)){note_draw(0,"identity_rejected",0,identity_reason,vertex_shader);++identity_rejected_;++rejects_[3];return false;}
        if(profile_index==SIZE_MAX){
            if(witness.asset_family!=static_cast<int>(slice.family))return false;
            ++span_matches_;if(observed_.size()<16)observed_.push_back({binding.index,buffer.size,binding.offset,binding.width,slice.family,first,count});
            if(!upload.empty())profile_index=catalog_.find_slice(slice,upload);
            if(profile_index==SIZE_MAX){
                note_draw(1,"slice_pending");slices_.request(slice,span,reinterpret_cast<uintptr_t>(list));++rejects_[0];return false;
            }
            const auto& matched=catalog_.profiles()[profile_index];
            if(matched.is_compact()&&!live_originals_.contains(profile_index))
                live_originals_.emplace(profile_index,std::vector<unsigned char>(upload.begin(),upload.begin()+matched.original_size()));
            slices_.identify_upload(slice,profile_index,matched.original_size(),reinterpret_cast<uintptr_t>(list));
        }
        const auto& profile=catalog_.profiles()[profile_index];
        if(binding.width!=profile.width||binding.offset%profile.width||binding.offset>buffer.size){++rejects_[1];return false;}
        const auto start=(full?binding.offset/profile.width:0)+first;
        if(!profile.valid_range(start,count)){++rejects_[1];return false;}
        const auto settings=wuwa_settings::store.get();const unsigned mask_mode=(settings.hide_head?1U:0U)|(settings.hide_hair?2U:0U);
        if(mask_mode_!=mask_mode){mask_mode_=mask_mode;coverage_={};visible_ranges_.clear();wuwa_native_mask::state.clear_applied();}
        const auto* classification=developer_topology_.find(profile_index);
        const auto& head_prefix=classification?classification->prefix(profile.hidden_prefix,witness.high_eye):profile.hidden_prefix;
        const auto hidden=settings.hide_head?head_prefix[(start+count)/3]-head_prefix[start/3]:0;
        const auto baseline_hidden=settings.hide_head?profile.hidden_prefix[(start+count)/3]-profile.hidden_prefix[start/3]:0;
        const bool preserved_hair=profile.kind==2&&!head_prefix.back();
        const bool first_person=witness.mask_output();
        const bool classified_head=first_person&&settings.hide_head&&profile.kind>=1&&profile.kind<=3&&classification&&classification->matched;
        // The same proven camera depth prepass needs the cap for EQUAL-tested G-buffer draws.
        const bool close_main=(binding.targets==7||binding.targets==0)&&first_person;
        const bool full_hair=first_person&&settings.hide_hair&&wuwa_developer::Topology::has_hair(profile,classification);
        const auto* fallback=close_main&&settings.hide_head?wuwa_neck_cap::fallback(profile.label,start,count):nullptr;
#ifdef WUWA_DEVELOPER
        developer_cut_.reset();developer_mask_complete_=true;
        const auto developer_values=wuwa_developer::store.active();
        const auto active_cut=developer_values[wuwa_developer::enabled]?std::optional{wuwa_developer::cut(developer_values)}:std::nullopt;
        if(active_cut&&first_person&&settings.hide_head&&classification&&classification->matched){
            if(*active_cut!=wuwa_developer::Cut{})developer_cut_=*active_cut;
            if(!active_cut->sides||(active_cut->isolation&&active_cut->isolation!=8))fallback=nullptr;
        }
#endif
        const bool needs_replacement=hidden||baseline_hidden||classified_head||full_hair||(settings.hide_head&&preserved_hair)
#ifdef WUWA_DEVELOPER
            ||developer_cut_.has_value()
#endif
            ;
        if(!needs_replacement&&!fallback){note_draw(2,"catalog_preserves_range");++rejects_[2];return false;}
        if(witness.asset_family!=static_cast<int>(profile.family)){++rejects_[4];return false;}
        const auto revision=wuwa_native_mask::state.revision();const auto current=wuwa_render_witness::bus.read();
        if(!wuwa_native_mask::state.requested()||!current.mask_output()||!wuwa_render_witness::Bus::same_scope(current,witness)){note_draw(3,"scope_changed",hidden);++rejects_[5];return false;}
        auto* owner=reinterpret_cast<device*>(binding.owner);
        if(fallback){
            const auto key=std::tuple{binding.owner,witness.pawn,witness.generation,binding.index,binding.offset,binding.targets};
            if(!cap_emitted_.contains(key)&&cap_emitted_.size()<64){
                const auto cap=replacement(owner,profile_index,false,true,{binding.index});if(!cap.handle){++rejects_[6];wuwa_native_mask::state.clear_applied();return false;}
                try{replay_(list,cap,{binding.index},binding.offset,0,binding.width,fallback->size,0);}
                catch(...){++replay_failures_;faulted_=true;wuwa_native_mask::state.clear_applied();return false;}
                cap_emitted_.insert(key);++cap_draws_;
            }
        }
        if(!needs_replacement)return false;
        const auto replacement_buffer=replacement(owner,profile_index,witness.high_eye,false,{binding.index});
        if(!replacement_buffer.handle){note_draw(4,"replacement_unavailable",hidden);++rejects_[6];return false;}
        try{replay_(list,replacement_buffer,{binding.index},binding.offset,full?binding.offset:0,binding.width,count,first);}
        catch(...){++replay_failures_;faulted_=true;wuwa_native_mask::state.clear_applied();return true;}
        ++replayed_;hidden_triangles_+=hidden;max_replays_per_call_=1;last_replay_=GetTickCount64();note_label(profile_index,hidden,binding.targets);
        note_draw(5,"replayed",hidden,UINT32_MAX,vertex_shader);
        if(close_main&&profile.has_cap)++cap_in_original_draws_;
        if(profile.kind&1)++body_draws_;if(profile.kind&2)++hair_draws_;if(binding.targets!=7)++auxiliary_draws_;if(!binding.targets)++main_depth_draws_;
#ifdef WUWA_DEVELOPER
        const unsigned developer_parts=active_cut?wuwa_developer::hidden_parts(*active_cut):wuwa_native_mask::State::all;
        developer_mask_complete_=developer_mask_complete_&&developer_parts==wuwa_native_mask::State::all;
#endif
        if(coverage_.owner!=binding.owner||coverage_.revision!=revision||coverage_.scope.high_eye!=witness.high_eye||!wuwa_render_witness::Bus::same_scope(coverage_.scope,witness)){coverage_={witness,revision,0,0,binding.owner};visible_ranges_.clear();}
        // A depth-only or partial material draw never authorizes the close eye camera.
        if(binding.targets){
            std::erase_if(visible_ranges_,[&](const auto& item){return last_replay_<item.first.first||last_replay_-item.first.first>100;});
            if(visible_ranges_.size()>=256)visible_ranges_.erase(visible_ranges_.begin());
            auto& ranges=visible_ranges_[{witness.tick,profile_index}];
            cover_range(ranges,static_cast<uint32_t>(start/3),static_cast<uint32_t>((start+count)/3));
            // Unchanged hair needs complete visible coverage, not a zero-count proof.
            const bool complete=preserved_hair?ranges.size()==1&&ranges[0].first==0&&ranges[0].second==profile.original_size()/(3*profile.width):profile.mask_complete(head_prefix,ranges);
            if(complete){
                if(profile.kind&1)coverage_.body=last_replay_;if(profile.kind&2)coverage_.hair=last_replay_;
            }
        }
        if(coverage_.body&&coverage_.hair&&last_replay_-coverage_.body<=100&&last_replay_-coverage_.hair<=100){
            unsigned parts=settings.hide_head?wuwa_native_mask::State::all:wuwa_native_mask::State::hair;
#ifdef WUWA_DEVELOPER
            parts&=developer_parts;
#endif
            wuwa_native_mask::state.feedback(1);wuwa_native_mask::state.acknowledge(revision,witness.pawn,witness.mesh,witness.asset,last_replay_,parts);
        }
#ifdef WUWA_DEVELOPER
        if(close_main&&binding.targets==7)wuwa_developer::render_status(profile.label,classification?classification->counts:std::array<uint32_t,9>{},classification&&classification->matched,developer_mask_complete_,replayed_,cap_draws_,
            wuwa_native_mask::state.active(witness.pawn,witness.mesh,witness.asset,last_replay_,wuwa_native_mask::State::head),
            wuwa_native_mask::state.active(witness.pawn,witness.mesh,witness.asset,last_replay_,wuwa_native_mask::State::hair));
#endif
        QueryPerformanceCounter(&after);const auto ticks=static_cast<uint64_t>(after.QuadPart-before.QuadPart);total_ticks_+=ticks;max_ticks_=(std::max)(max_ticks_,ticks);
        return true;
    }
    void destroy_device(device* owner){
        if(wuwa_part_marker::internal||!owner||owner->get_api()!=device_api::d3d12)return;std::scoped_lock lock(mutex_);wuwa_part_marker::Internal guard;
        for(auto it=owned_.begin();it!=owned_.end();)if(it->owner==owner){owned_bytes_-=it->size;it=owned_.erase(it);}else ++it;
        const auto id=reinterpret_cast<uintptr_t>(owner);slices_.clear_device(id);std::erase_if(buffers_,[&](const auto& item){if(item.first.first!=id)return false;shadow_bytes_-=item.second.bytes.size()+item.second.covered.size();return true;});
        std::erase_if(auto_owned_,[&](const auto& item){if(item.owner!=id)return false;auto_owned_bytes_-=item.size;return true;});if(auto_coverage_.owner==id)auto_coverage_={};
        if(coverage_.owner==id||buffers_.empty()){coverage_={};visible_ranges_.clear();wuwa_native_mask::state.clear_applied();}
    }
    void bound(command_list* list,resource value,uint64_t,uint32_t){
        if(wuwa_part_marker::internal||!list||!value.handle)return;auto* owner=list->get_device();const Key key{reinterpret_cast<uintptr_t>(owner),value.handle};
        {std::scoped_lock lock(mutex_);if(!live_||faulted_)return;++bindings_;if(buffers_.contains(key))return;}
        const auto desc=owner->get_resource_desc(value);resource_created(owner,desc,nullptr,value);std::scoped_lock lock(mutex_);++adoptions_;
    }
    void executed(command_queue* queue,command_list* list){
        if(wuwa_part_marker::internal||!queue||!list||queue->get_device()->get_api()!=device_api::d3d12)return;
        std::scoped_lock lock(mutex_);slices_.executed(reinterpret_cast<uintptr_t>(queue),reinterpret_cast<uintptr_t>(list),
            reinterpret_cast<ID3D12CommandQueue*>(queue->get_native()));
    }
    void secondary(command_list* primary,command_list* secondary){
        if(wuwa_part_marker::internal||!primary||!secondary)return;
        std::scoped_lock lock(mutex_);slices_.secondary(reinterpret_cast<uintptr_t>(primary),reinterpret_cast<uintptr_t>(secondary));
    }
    void reset_list(command_list* list){if(wuwa_part_marker::internal)return;std::scoped_lock lock(mutex_);slices_.reset(reinterpret_cast<uintptr_t>(list));}
    void present(command_queue* queue){
        std::scoped_lock lock(mutex_);if(!live_||faulted_)return;
        const auto auto_state=wuwa_auto_skin::service.snapshot();
        if(auto_revision_!=auto_state->revision){auto_revision_=auto_state->revision;auto_coverage_={};wuwa_native_mask::state.clear_applied();}
        cap_emitted_.clear();
        slices_.present(queue,[&](const SliceKey& key,const std::vector<unsigned char>& bytes)->std::pair<size_t,uint64_t>{
            const auto found=buffers_.find({key.owner,key.resource});if(found==buffers_.end()||found->second.generation!=key.generation)return {SIZE_MAX,0};
            const auto matched=catalog_.find_slice(key,bytes);
            if(matched!=SIZE_MAX){
                const auto& p=catalog_.profiles()[matched];
                if(p.is_compact()&&!live_originals_.contains(matched)&&bytes.size()>=p.original_size())
                    live_originals_.emplace(matched,std::vector<unsigned char>(bytes.begin(),bytes.begin()+static_cast<ptrdiff_t>(p.original_size())));
                return {matched,p.original_size()};
            }
            return {SIZE_MAX,0};
        });
        if(wuwa_native_mask::state.requested())wuwa_native_mask::state.feedback(slices_.status(static_cast<uint32_t>(wuwa_render_witness::bus.read().asset_family)));
    }
    void stop(){std::scoped_lock lock(mutex_);wuwa_part_marker::Internal guard;live_=false;owned_.clear();auto_owned_.clear();auto_coverage_={};owned_bytes_=auto_owned_bytes_=0;slices_.stop();buffers_.clear();live_originals_.clear();shadow_bytes_=0;coverage_={};visible_ranges_.clear();cap_emitted_.clear();wuwa_native_mask::state.clear_applied();}
    void fault(){std::scoped_lock lock(mutex_);faulted_=true;wuwa_native_mask::state.feedback(-3);wuwa_native_mask::state.clear_applied();}
    void report(std::ostream& out){std::scoped_lock lock(mutex_);
        out<<"{\"auto_skin_revision\":"<<auto_revision_<<",\"auto_skin_exact_matches\":"<<auto_matches_<<",\"auto_skin_replayed\":"<<auto_replayed_<<",\"auto_skin_identity_rejected\":"<<auto_identity_rejected_<<",\"auto_skin_cpu_compares\":"<<auto_cpu_compares_<<",\"auto_skin_early_uploads\":"<<auto_early_uploads_<<",\"live\":"<<(live_?"true":"false")<<",\"faulted\":"<<(faulted_?"true":"false")<<",\"profiles\":"<<catalog_.profiles().size()
           <<",\"candidate_resources\":"<<candidates_<<",\"exact_buffer_matches\":"<<exact_<<",\"unknown_complete_buffers\":"<<unknown_
           <<",\"upload_copy_reads\":"<<copy_reads_<<",\"copy_failures\":"<<copy_failures_<<",\"mutations\":"<<mutations_<<",\"updates\":"<<updates_
           <<",\"replacement_allocations\":"<<allocations_<<",\"allocation_failures\":"<<allocation_failures_<<",\"considered_draws\":"<<considered_
           <<",\"identity_rejections\":"<<identity_rejected_<<",\"replayed_draws\":"<<replayed_<<",\"hidden_triangles\":"<<hidden_triangles_
           <<",\"body_draws\":"<<body_draws_<<",\"hair_draws\":"<<hair_draws_<<",\"auxiliary_draws\":"<<auxiliary_draws_
           <<",\"main_view_depth_draws\":"<<main_depth_draws_
           <<",\"max_replays_per_original\":"<<max_replays_per_call_<<",\"replay_failures\":"<<replay_failures_<<",\"last_replay_tick\":"<<last_replay_
           <<",\"neck_cap_additional_draws\":"<<cap_draws_<<",\"neck_cap_in_original_draws\":"<<cap_in_original_draws_
           <<",\"cpu_total_ms\":"<<(frequency_?1000.0*static_cast<double>(total_ticks_)/static_cast<double>(frequency_):0)
           <<",\"cpu_peak_ms\":"<<(frequency_?1000.0*static_cast<double>(max_ticks_)/static_cast<double>(frequency_):0)<<",\"rejects\":[";
        for(size_t i=0;i<rejects_.size();++i){if(i)out<<',';out<<rejects_[i];}
        out<<"],\"index_bindings\":"<<bindings_<<",\"adopted_resources\":"<<adoptions_<<",\"section_span_matches\":"<<span_matches_<<",\"pooled_slices\":";slices_.report(out);
        out<<",\"observed_slices\":[";for(size_t i=0;i<observed_.size();++i){if(i)out<<',';const auto& s=observed_[i];out<<"{\"resource\":"<<s.resource<<",\"bytes\":"<<s.size<<",\"offset\":"<<s.offset<<",\"width\":"<<s.width<<",\"family\":"<<s.family<<",\"first\":"<<s.first<<",\"count\":"<<s.count<<'}';}
        out<<"],\"labels\":[";
        for(size_t i=0;i<label_stat_count_;++i){if(i)out<<',';const auto& s=label_stats_[i];out<<"{\"name\":\""<<catalog_.profiles()[s.profile].label<<"\",\"draws\":"<<s.draws<<",\"hidden\":"<<s.hidden
            <<",\"both_color\":"<<s.both_color<<",\"both_depth\":"<<s.both_depth<<'}';}
        out<<"],\"draw_sample_count\":"<<draw_sample_count_<<",\"draw_samples\":[";
        bool sample_comma{};
        for(size_t group=0;group<draw_samples_.size();++group){
        const auto& samples=draw_samples_[group];const auto total=draw_sample_counts_[group];
        const auto sample_count=(std::min)(total,static_cast<uint64_t>(samples.size()));
        for(uint64_t i=0;i<sample_count;++i){
            if(sample_comma)out<<',';sample_comma=true;
            const auto& s=samples[(total-sample_count+i)%samples.size()];
            out<<"{\"tick\":"<<s.tick<<",\"family\":"<<s.family<<",\"profile\":\""
               <<(s.profile==SIZE_MAX?"":catalog_.profiles()[s.profile].label.c_str())
               <<"\",\"offset\":"<<s.offset<<",\"first\":"<<s.first<<",\"count\":"<<s.count<<",\"mask_mode\":"<<s.mask_mode
               <<",\"hidden\":"<<s.hidden<<",\"outcome\":\""<<s.outcome<<"\",\"identity_reason\":"<<s.identity_reason<<",\"vertex_shader\":"<<s.vertex_shader<<",\"vertex_offset\":"<<s.vertex_offset<<",\"first_instance\":"<<s.first_instance<<'}';
        }
        }
        out<<"],\"native_material_effects\":false,\"per_frame_geometry_capture\":false,\"game_visual_verified\":false}";
    }
};
inline Runtime runtime;
}
