#pragma once
#include "ClientProfile.hpp"
#include "PortableProfile.hpp"
#include "Client38Data.hpp"
#include "GlobalClient38Data.hpp"
#include <algorithm>
#include <span>
#include <sstream>
#include "CNClient40Data.hpp"
#include "GlobalClient40Data.hpp"

namespace wuwa_update38 {
struct Profile {
    std::string_view id;
    uint32_t size,timestamp,root_motion,stunt_camera;
    std::span<const wuwa_client38_data::Address> addresses;
    std::span<const wuwa_client38_data::Range> code,fingerprints;
    bool contract_fallback{true};
};
inline std::string last_contract_miss;

inline bool covers_readable(const wuwa_portable::Image& image,uint32_t rva,uint32_t size){
    if(!size||rva>=image.size||size>image.size-rva||image.bytes.size()<rva+size)return false;
    uint32_t cursor=rva;
    const uint32_t end=rva+size;
    while(cursor<end){
        bool advanced=false;
        for(const auto& s:image.sections){
            if((s.executable||s.readonly)&&s.begin<=cursor&&cursor<s.end){
                cursor=(std::min)(end,s.end);
                advanced=true;
                break;
            }
        }
        if(!advanced)return false;
    }
    return true;
}

inline bool in_image(const wuwa_portable::Image& image,uint32_t rva){
    return rva>0&&rva<image.size;
}

inline bool valid_addresses(const wuwa_portable::Image& image,const Profile& profile){
    for(const auto& row:profile.addresses)if(!in_image(image,row.rva))return false;
    if(!in_image(image,profile.root_motion))return false;
    if(profile.stunt_camera&&!in_image(image,profile.stunt_camera))return false;
    return true;
}

inline bool hash_matches(const wuwa_portable::Image& image,const wuwa_client38_data::Range& row){
    if(!covers_readable(image,row.rva,row.size))return false;
    capture::Hash hash;hash.add(image.bytes.data()+row.rva,row.size);
    return hash.finish()==row.sha256;
}

inline void commit_profile(const wuwa_portable::Image& image,const Profile& profile,const std::string& disk_identity,bool contract_matched){
    std::map<uintptr_t,uintptr_t> addresses;
    std::map<uintptr_t,std::string> fingerprints;
    std::map<uintptr_t,std::vector<unsigned char>> code;
    for(const auto& row:profile.addresses)addresses[row.key]=row.rva;
    addresses[0x4c49fa0]=profile.root_motion;
    if(profile.stunt_camera)addresses[0x8aed8e0]=profile.stunt_camera;
    for(const auto& row:profile.code)code[row.key]={image.bytes.begin()+row.rva,image.bytes.begin()+row.rva+row.size};
    for(const auto& row:profile.fingerprints)fingerprints[row.key]=row.sha256;
    wuwa_client::portable_addresses=std::move(addresses);
    wuwa_client::portable_fingerprints=std::move(fingerprints);
    wuwa_client::portable_code=std::move(code);
    wuwa_client::portable_identity=std::string(profile.id);
    wuwa_client::portable_disk_identity=disk_identity;
    wuwa_client::portable_contract_matched.store(contract_matched);
    wuwa_client::portable_unrecognized.store(false);
    wuwa_client::portable_size=image.size;
    wuwa_client::portable_timestamp=image.timestamp;
    wuwa_client::portable_ready=true;
    wuwa_client::selected=wuwa_client::Build::portable;
    last_contract_miss.clear();
}

inline bool prepare_with_profiles(const wuwa_portable::Image& image,const std::string& identity,std::span<const Profile> profiles){
    last_contract_miss.clear();
    const auto exact=std::ranges::find(profiles,identity,&Profile::id);
    if(exact!=profiles.end()){
        if(image.size!=exact->size||image.timestamp!=exact->timestamp)
            throw std::runtime_error("Reviewed loaded image identity changed");
        if(!valid_addresses(image,*exact))
            throw std::runtime_error("Reviewed profile range rejected");
        for(const auto& row:exact->code){
            if(!hash_matches(image,row))throw std::runtime_error("Reviewed native code changed: "+std::to_string(row.key));
        }
        commit_profile(image,*exact,identity,false);
        return true;
    }
    // Same-code channel builds (e.g. Bilibili vs CN, Steam vs Global) may change
    // whole-file SHA-256 and SizeOfImage. Require every address bound plus every
    // reviewed code and fingerprint range SHA-256 to match before admitting.
    std::ostringstream misses;
    auto check_profile=[&](const Profile& profile)->bool{
        const auto tag=profile.id.substr(0,8);
        if(!valid_addresses(image,profile)){
            if(!misses.str().empty())misses<<';';
            misses<<tag<<":address_range";
            return false;
        }
        for(const auto& row:profile.code){
            if(!hash_matches(image,row)){
                if(!misses.str().empty())misses<<';';
                misses<<tag<<":code_0x"<<std::hex<<row.key;
                return false;
            }
        }
        for(const auto& row:profile.fingerprints){
            if(!hash_matches(image,row)){
                if(!misses.str().empty())misses<<';';
                misses<<tag<<":fp_0x"<<std::hex<<row.key;
                return false;
            }
        }
        commit_profile(image,profile,identity,true);
        return true;
    };
    for(const auto& profile:profiles)if(profile.contract_fallback&&profile.timestamp==image.timestamp){
        if(check_profile(profile))return true;
    }
    for(const auto& profile:profiles)if(profile.contract_fallback&&profile.timestamp!=image.timestamp){
        if(check_profile(profile))return true;
    }
    last_contract_miss=misses.str();
    return false;
}

inline bool prepare(const wuwa_portable::Image& image,const std::string& identity){
    static constexpr Profile profiles[]={
        {wuwa_client::update38_hash,wuwa_client38_data::image_size,wuwa_client38_data::timestamp,0x4c49fa0,0,
            wuwa_client38_data::addresses,wuwa_client38_data::code,wuwa_client38_data::fingerprints,true},
        {wuwa_client::global38_hash,wuwa_global38_data::image_size,wuwa_global38_data::timestamp,wuwa_global38_data::root_motion_rva,0,
            wuwa_global38_data::addresses,wuwa_global38_data::code,wuwa_global38_data::fingerprints,true},
        {wuwa_client::cn40_hash,wuwa_cn40_data::image_size,wuwa_cn40_data::timestamp,wuwa_cn40_data::root_motion_rva,0x8aed8e0,
            wuwa_cn40_data::addresses,wuwa_cn40_data::code,wuwa_cn40_data::fingerprints,true},
        {wuwa_client::bili40_hash,0xb8fd000,wuwa_cn40_data::timestamp,wuwa_cn40_data::root_motion_rva,0x8aed8e0,
            wuwa_cn40_data::addresses,wuwa_cn40_data::code,wuwa_cn40_data::fingerprints,false},
        {wuwa_client::global40_hash,wuwa_global40_data::image_size,wuwa_global40_data::timestamp,wuwa_global40_data::root_motion_rva,0x8a7a3f0,
            wuwa_global40_data::addresses,wuwa_global40_data::code,wuwa_global40_data::fingerprints,true},
    };
    return prepare_with_profiles(image,identity,profiles);
}
}
