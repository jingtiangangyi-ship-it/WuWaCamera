#pragma once
#include "TopologyPayload.hpp"
#ifdef WUWA_DEVELOPER
#include "DeveloperSettings.hpp"
#endif
#include <bcrypt.h>
#include <algorithm>
#include <array>
#include <string>

namespace wuwa_developer {
inline constexpr uint8_t HIGH_EYE_TRIM=0x80;
struct Region {
    uint8_t value{},level{};
    int kind()const{return value&15;}
    bool keeps_strand()const{return value&0x10;}
    bool hides_with_head()const{return kind()==5&&(value&0x20);}
    bool trims_hair()const{return kind()>=1&&kind()<=4&&(value&0x40);}
    bool trims_high_eye()const{return (value&HIGH_EYE_TRIM)!=0;}
    bool hides_with_head(bool baseline,bool high_eye)const{
        return (high_eye&&trims_high_eye())||(!keeps_strand()&&(baseline||hides_with_head()||trims_hair()));
    }
    bool hides_with_hair()const{return kind()>=1&&kind()<=5;}
};
static_assert(sizeof(Region)==2);
struct Classification {
    bool matched{},has_hair{};
    std::vector<Region> triangles;
    std::vector<uint32_t> head_prefix,high_eye_head_prefix;
    std::array<uint32_t,9> counts{};
    const std::vector<uint32_t>& prefix(const std::vector<uint32_t>& baseline,bool high_eye)const{
        if(high_eye&&!high_eye_head_prefix.empty())return high_eye_head_prefix;
        return head_prefix.empty()?baseline:head_prefix;
    }
};
class Topology {
    std::vector<Classification> records_;
    static void degenerate(unsigned char* target,const unsigned char* original,size_t width){
        for(size_t v=0;v<3;++v)std::memcpy(target+v*width,original,width);
    }
public:
    bool ready()const{return !records_.empty();}
    template<class Profiles> void initialize(HMODULE module,const Profiles& profiles){
        const auto entry=FindResourceW(module,MAKEINTRESOURCEW(127),MAKEINTRESOURCEW(10));const auto loaded=entry?LoadResource(module,entry):nullptr;
        const auto* data=loaded?static_cast<const unsigned char*>(LockResource(loaded)):nullptr;if(!data)throw std::runtime_error("Developer classification resource missing");
        const auto bytes=wuwa_topology::unpack_payload({data,SizeofResource(module,entry)});size_t cursor{};
        const auto take=[&](size_t size){if(size>bytes.size()-cursor)throw std::runtime_error("Developer classification truncated");const auto* out=bytes.data()+cursor;cursor+=size;return out;};
        const auto integer=[&]{uint32_t n{};std::memcpy(&n,take(4),4);return n;};
        if(std::memcmp(take(8),"WWDEV005",8)||integer()!=profiles.size())throw std::runtime_error("Developer classification catalog mismatch");
        BCRYPT_ALG_HANDLE algorithm{};if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("Developer classification hash initialization failed");
        struct Close{BCRYPT_ALG_HANDLE value;~Close(){BCryptCloseAlgorithmProvider(value,0);}} close{algorithm};std::vector<Classification> records;
        for(const auto& profile:profiles){
            const auto name_size=integer(),width=integer(),triangles=integer(),matched=integer();
            if(name_size!=profile.label.size()||width!=profile.width||triangles!=profile.original_size()/(3*width)||matched>1)throw std::runtime_error("Developer classification dimensions differ");
            if(std::memcmp(take(name_size),profile.label.data(),name_size))throw std::runtime_error("Developer classification label differs");
            if(std::memcmp(profile.original_sha256.data(),take(32),32))throw std::runtime_error("Developer classification original indices differ");
            Classification record;record.matched=matched!=0;record.triangles.resize(triangles);std::memcpy(record.triangles.data(),take(triangles*2),triangles*2);
            bool overrides=false,high_eye_overrides=false;
            for(const auto r:record.triangles){
                const auto kind=r.kind();
                if(kind>8||r.level>200||(r.trims_high_eye()&&(kind<1||kind>4))||(r.keeps_strand()&&(kind<1||kind>4||r.trims_hair()))||
                    ((r.value&0x20)&&kind!=5)||((r.value&0x40)&&!r.trims_hair()))throw std::runtime_error("Developer classification tag invalid");
                ++record.counts[kind];overrides|=r.keeps_strand()||r.hides_with_head()||r.trims_hair();record.has_hair|=r.hides_with_hair();
                high_eye_overrides|=r.trims_high_eye();
            }
            const auto compute_prefix=[&](std::vector<uint32_t>& prefix,bool high_eye){
                prefix.resize(triangles+1);
                for(size_t t=0;t<triangles;++t){
                    const auto tag=record.triangles[t];
                    const bool baseline=profile.hidden_prefix[t+1]!=profile.hidden_prefix[t];
                    prefix[t+1]=prefix[t]+static_cast<uint32_t>(tag.hides_with_head(baseline,high_eye));
                }
            };
            if(overrides){
                compute_prefix(record.head_prefix,false);
                if(record.head_prefix==profile.hidden_prefix)record.head_prefix.clear();
            }
            if(high_eye_overrides)compute_prefix(record.high_eye_head_prefix,true);
            records.push_back(std::move(record));
        }
        if(cursor!=bytes.size())throw std::runtime_error("Developer classification trailing bytes");records_=std::move(records);
    }
    const Classification* find(size_t profile)const{return profile<records_.size()?&records_[profile]:nullptr;}
    template<class Profile> static void apply_head(const Profile& p,std::span<const unsigned char> orig,const Classification* c,std::vector<unsigned char>& bytes,bool high_eye=false){
        if(!c||(c->head_prefix.empty()&&(!high_eye||c->high_eye_head_prefix.empty())))return;
        const size_t triangle_bytes=3*p.width;
        for(size_t t=0;t<c->triangles.size();++t){
            const auto tag=c->triangles[t];
            const size_t offset=t*triangle_bytes;
            if(high_eye&&tag.trims_high_eye())degenerate(bytes.data()+offset,orig.data()+offset,p.width);
            else if(tag.keeps_strand())std::memcpy(bytes.data()+offset,orig.data()+offset,triangle_bytes);
            else if(tag.hides_with_head()||tag.trims_hair())degenerate(bytes.data()+offset,orig.data()+offset,p.width);
        }
    }
    template<class Profile> static void apply_head(const Profile& p,const Classification* c,std::vector<unsigned char>& bytes,bool high_eye=false){
        apply_head(p,p.original,c,bytes,high_eye);
    }
    template<class Profile> static bool has_hair(const Profile& p,const Classification* c){
        // Mesh kind describes the old mask plan; mixed and body-only meshes share it.
        return c&&c->matched?c->has_hair:p.kind==2||p.kind==4;
    }
    template<class Profile> static bool hides_hair_range(const Profile& p,const Classification* c,size_t first,size_t count){
        if(!has_hair(p,c))return false;
        if(!c||!c->matched)return count!=0;
        return std::any_of(c->triangles.begin()+first,c->triangles.begin()+first+count,
            [](Region region){return region.hides_with_hair();});
    }
    template<class Profile> static void hide_hair(const Profile& p,std::span<const unsigned char> orig,const Classification* c,std::vector<unsigned char>& bytes){
        if(!has_hair(p,c))return;
        const bool classified=c&&c->matched;
        const size_t triangle_bytes=3*p.width;
        const size_t triangle_count=orig.size()/triangle_bytes;
        for(size_t t=0;t<triangle_count;++t){
            if(classified&&!c->triangles[t].hides_with_hair())continue;
            const size_t offset=t*triangle_bytes;
            const auto* first_index=orig.data()+offset;
            auto* triangle=bytes.data()+offset;
            degenerate(triangle,first_index,p.width);
        }
    }
    template<class Profile> static void hide_hair(const Profile& p,const Classification* c,std::vector<unsigned char>& bytes){
        hide_hair(p,p.original,c,bytes);
    }
#ifdef WUWA_DEVELOPER
    template<class Profile> static std::pair<std::vector<unsigned char>,bool> plan(const Profile& p,std::span<const unsigned char> orig,const Classification& classification,const Cut& cut,bool allow_cap,bool high_eye=false){
        std::vector<unsigned char> bytes=p.build_masked(orig);bool complete=true;
        for(size_t t=0;t<classification.triangles.size();++t){const auto tag=classification.triangles[t];const size_t offset=t*3*p.width;
            const auto kind=tag.kind();
            const auto* original=orig.data()+offset;const auto* baseline=bytes.data()+offset;
            const bool baseline_hidden=std::memcmp(original,baseline,3*p.width)&&!std::memcmp(baseline,baseline+p.width,p.width)&&!std::memcmp(baseline,baseline+2*p.width,p.width);
            bool hide=baseline_hidden;
            if(kind<7)hide=!tag.keeps_strand()&&cut.extents[kind]>=tag.level&&cut.extents[kind]>0;
            if(kind>=1&&kind<=4&&cut.extents[kind]==100)hide=baseline_hidden&&!tag.keeps_strand();
            if(tag.hides_with_head()||tag.trims_hair())hide=true;
            if(kind==8)hide=!allow_cap||!(cut.sides&tag.level);
            if(cut.isolation)hide=kind!=cut.isolation;
            if(high_eye&&tag.trims_high_eye())hide=true;
            if(hide)degenerate(bytes.data()+offset,original,p.width);
            else if(kind!=8)std::memcpy(bytes.data()+offset,original,3*p.width);
            if(tag.hides_with_head(baseline_hidden,high_eye)&&!hide)complete=false;
        }
        return {std::move(bytes),complete&&!cut.isolation};
    }
    template<class Profile> static std::pair<std::vector<unsigned char>,bool> plan(const Profile& p,const Classification& classification,const Cut& cut,bool allow_cap,bool high_eye=false){
        return plan(p,p.original,classification,cut,allow_cap,high_eye);
    }
#endif
};
}
