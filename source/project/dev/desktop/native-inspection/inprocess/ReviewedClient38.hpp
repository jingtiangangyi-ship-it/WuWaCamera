#pragma once
#include "ClientProfile.hpp"
#include "PortableProfile.hpp"
#include "Client38Data.hpp"
#include "GlobalClient38Data.hpp"
#include <span>
#include "CNClient40Data.hpp"
#include "GlobalClient40Data.hpp"

namespace wuwa_update38 {
inline bool prepare(const wuwa_portable::Image& image,const std::string& identity){
    struct Profile {
        std::string_view id;
        uint32_t size,timestamp,root_motion,stunt_camera;
        std::span<const wuwa_client38_data::Address> addresses;
        std::span<const wuwa_client38_data::Range> code,fingerprints;
    };
    static constexpr Profile profiles[]={
        {wuwa_client::update38_hash,wuwa_client38_data::image_size,wuwa_client38_data::timestamp,0x4c49fa0,0,
            wuwa_client38_data::addresses,wuwa_client38_data::code,wuwa_client38_data::fingerprints},
        {wuwa_client::global38_hash,wuwa_global38_data::image_size,wuwa_global38_data::timestamp,wuwa_global38_data::root_motion_rva,0,
            wuwa_global38_data::addresses,wuwa_global38_data::code,wuwa_global38_data::fingerprints},
        {wuwa_client::cn40_hash,wuwa_cn40_data::image_size,wuwa_cn40_data::timestamp,wuwa_cn40_data::root_motion_rva,0x8aed8e0,
            wuwa_cn40_data::addresses,wuwa_cn40_data::code,wuwa_cn40_data::fingerprints},
        {wuwa_client::bili40_hash,0xb8fd000,wuwa_cn40_data::timestamp,wuwa_cn40_data::root_motion_rva,0x8aed8e0,
            wuwa_cn40_data::addresses,wuwa_cn40_data::code,wuwa_cn40_data::fingerprints},
        {wuwa_client::global40_hash,wuwa_global40_data::image_size,wuwa_global40_data::timestamp,wuwa_global40_data::root_motion_rva,0x8a7a3f0,
            wuwa_global40_data::addresses,wuwa_global40_data::code,wuwa_global40_data::fingerprints},
    };
    const auto profile=std::ranges::find(profiles,identity,&Profile::id);
    if(profile==std::end(profiles))return false;
    if(image.size!=profile->size||image.timestamp!=profile->timestamp)
        throw std::runtime_error("Reviewed loaded image identity changed");
    std::map<uintptr_t,uintptr_t> addresses;
    std::map<uintptr_t,std::string> fingerprints;
    std::map<uintptr_t,std::vector<unsigned char>> code;
    for(const auto& row:profile->addresses)addresses[row.key]=row.rva;
    addresses[0x4c49fa0]=profile->root_motion;
    if(profile->stunt_camera)addresses[0x8aed8e0]=profile->stunt_camera;
    // The reviewed profile checks fixed new bytes; unknown EXEs still use the old resolver.
    for(const auto& row:profile->code){
        capture::Hash hash;hash.add(image.bytes.data()+row.rva,row.size);
        if(hash.finish()!=row.sha256)throw std::runtime_error("Reviewed native code changed: "+std::to_string(row.key));
        code[row.key]={image.bytes.begin()+row.rva,image.bytes.begin()+row.rva+row.size};
    }
    for(const auto& row:profile->fingerprints)fingerprints[row.key]=row.sha256;
    wuwa_client::portable_addresses=std::move(addresses);
    wuwa_client::portable_fingerprints=std::move(fingerprints);
    wuwa_client::portable_code=std::move(code);
    wuwa_client::portable_identity=identity;wuwa_client::portable_size=image.size;
    wuwa_client::portable_timestamp=image.timestamp;wuwa_client::portable_ready=true;
    wuwa_client::selected=wuwa_client::Build::portable;
    return true;
}
}
