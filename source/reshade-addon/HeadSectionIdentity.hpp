#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace wuwa_head_sections {
enum class Part:uint8_t {unknown,head,hair,body};
struct Section {uint32_t first{},count{};Part part{};};
struct Profile {std::string_view name;uint32_t lod{},start{},length{};};
struct Pair {uint32_t profile{},first{},count{};uint64_t vertex{},pixel{};};
#include "GeneratedHeadSections.inc"
inline bool main_pixel_contract(const std::string& ir){
    if(ir.empty()||ir.size()>2*1024*1024)return false;
    if(ir.find("!\"SV_Depth")!=std::string::npos)return false;
    // Unknown intrinsics stay visible; only the observed read/math/output contract is eligible.
    static const std::set<std::string> allowed_ops{"binary.f32","binary.i32","cbufferLoadLegacy.f32","cbufferLoadLegacy.i32","createHandle","discard",
        "dot2.f32","dot3.f32","dot4.f32","loadInput.f32","loadInput.i32","sample.f32","sampleBias.f32","sampleGrad.f32","sampleLevel.f32",
        "storeOutput.f32","tertiary.f32","unary.f32"};
    static const std::regex operation(R"(@dx\.op\.([A-Za-z0-9_.]+)\()");
    for(auto i=std::sregex_iterator(ir.begin(),ir.end(),operation);i!=std::sregex_iterator();++i)if(!allowed_ops.contains((*i)[1].str()))return false;
    static const std::regex store(R"(@dx\.op\.storeOutput\.f32\(i32 5, i32 (\d+), i32 0, i8 ([0-3]), float )");
    std::array<bool,28> channels{};size_t count{};
    for(auto i=std::sregex_iterator(ir.begin(),ir.end(),store);i!=std::sregex_iterator();++i){
        const auto target=std::stoul((*i)[1]),channel=std::stoul((*i)[2]);if(target>=7)return false;
        const auto slot=target*4+channel;if(channels[slot])return false;channels[slot]=true;++count;
    }
    return count==28;
}
inline const Section* section(uint32_t profile,uint32_t first,uint32_t count){
    if(profile>=std::size(profiles))return nullptr;const auto& p=profiles[profile];
    for(uint32_t i=0;i<p.length;++i){const auto& s=sections[p.start+i];if(s.first==first&&s.count==count)return &s;}
    return nullptr;
}
inline const std::vector<uint32_t>& candidates(uint32_t first,uint32_t count){
    static const auto index=[]{
        std::map<std::pair<uint32_t,uint32_t>,std::vector<uint32_t>> out;
        for(uint32_t i=0;i<std::size(profiles);++i){const auto& p=profiles[i];
            for(uint32_t j=0;j<p.length;++j){const auto& s=sections[p.start+j];out[{s.first,s.count}].push_back(i);}}
        return out;
    }();
    static const std::vector<uint32_t> empty;
    const auto it=index.find({first,count});return it==index.end()?empty:it->second;
}
inline bool allowed(uint32_t profile,uint32_t first,uint32_t count,uint64_t vertex,uint64_t pixel){
    for(const auto& pair:pairs)if(pair.profile==profile&&pair.first==first&&pair.count==count&&pair.vertex==vertex&&pair.pixel==pixel)return true;
    return false;
}
struct Key {uintptr_t owner{};uint64_t buffer{},generation{},offset{};uint32_t width{};auto operator<=>(const Key&)const=default;};
struct Result {uint32_t profile{std::numeric_limits<uint32_t>::max()};Part part{};uint32_t observed{};bool confirmed{};};
struct Candidate {uint32_t profile{},origin{};};
inline const std::vector<std::pair<uint32_t,uint32_t>>& by_count(uint32_t count){
    static const auto index=[]{
        std::map<uint32_t,std::vector<std::pair<uint32_t,uint32_t>>> out;
        for(uint32_t i=0;i<std::size(profiles);++i){const auto& p=profiles[i];
            for(uint32_t j=0;j<p.length;++j){const auto& s=sections[p.start+j];out[s.count].emplace_back(i,s.first);}}
        return out;
    }();
    static const std::vector<std::pair<uint32_t,uint32_t>> empty;
    const auto it=index.find(count);return it==index.end()?empty:it->second;
}
inline bool possible(uint32_t first,uint32_t count){
    const auto& values=by_count(count);
    return std::any_of(values.begin(),values.end(),[&](const auto& v){return v.second>=first;});
}
class Tracker {
    struct Evidence {std::vector<Candidate> candidates;std::set<std::pair<uint32_t,uint32_t>> slices;bool poisoned{};};
    std::map<Key,Evidence> groups_;
    static const Section* translated(const Candidate& c,uint32_t first,uint32_t count){
        if(first>UINT32_MAX-c.origin)return nullptr;
        return section(c.profile,first+c.origin,count);
    }
    static Result resolve(const Evidence& e,uint32_t first,uint32_t count){
        Result out;out.observed=static_cast<uint32_t>(e.slices.size());
        if(e.poisoned||e.candidates.empty()||out.observed<2)return out;
        const auto* s=translated(e.candidates.front(),first,count);if(!s)return out;
        // A split buffer must prove consecutive sections from its own zero origin.
        // Skin variants may agree on the part without agreeing on the profile name.
        if(out.observed==2){
            auto it=e.slices.begin();const auto a=*it++,b=*it;
            if(a.first!=0||uint64_t(a.first)+a.second!=b.first)return out;
            for(const auto& c:e.candidates){
                const auto* sa=translated(c,a.first,a.second);const auto* sb=translated(c,b.first,b.second);
                if(!sa||!sb||sa->part!=sb->part||sa->part!=s->part||
                   (sa->part!=Part::head&&sa->part!=Part::hair))return out;
            }
        }
        for(const auto& c:e.candidates){const auto* other=translated(c,first,count);if(!other||other->part!=s->part)return out;}
        out.profile=e.candidates.front().profile;out.part=s->part;out.confirmed=true;return out;
    }
public:
    void clear(){groups_.clear();}
    void clear_resource(uintptr_t owner,uint64_t buffer){std::erase_if(groups_,[&](const auto& item){return item.first.owner==owner&&item.first.buffer==buffer;});}
    bool contains(const Key& key)const{return groups_.contains(key);}
    Result known(const Key& key,uint32_t first,uint32_t count)const{
        Result out;const auto it=groups_.find(key);
        if(it==groups_.end())return out;
        return resolve(it->second,first,count);
    }
    Result observe(const Key& key,uint32_t first,uint32_t count){
        Result out;
        if(!key.owner||!key.buffer||!key.generation||(key.width!=2&&key.width!=4)||!count)return out;
        auto it=groups_.find(key);
        if(it==groups_.end()){
            if(groups_.size()>=64)return out;
            Evidence e;for(const auto& [profile,start]:by_count(count))if(start>=first)e.candidates.push_back({profile,start-first});
            if(e.candidates.empty())return out;
            it=groups_.emplace(key,std::move(e)).first;
        }
        auto& e=it->second;if(e.poisoned)return out;
        std::erase_if(e.candidates,[&](const Candidate& c){return !translated(c,first,count);});
        if(e.candidates.empty()||(e.slices.size()>=64&&!e.slices.contains({first,count}))){e.poisoned=true;return out;}
        e.slices.emplace(first,count);out.observed=static_cast<uint32_t>(e.slices.size());
        return resolve(e,first,count);
    }
};
}
