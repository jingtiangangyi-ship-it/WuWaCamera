#pragma once
#include "ClientProfile.hpp"
#include "PortableProfile.hpp"
#include "Client38Data.hpp"
#include "GlobalClient38Data.hpp"
#include <span>

namespace wuwa_update38 {
inline bool prepare(const wuwa_portable::Image& image,const std::string& identity){
    const bool global=identity==wuwa_client::global38_hash;
    if(identity!=wuwa_client::update38_hash&&!global)return false;
    const auto size=global?wuwa_global38_data::image_size:wuwa_client38_data::image_size;
    const auto timestamp=global?wuwa_global38_data::timestamp:wuwa_client38_data::timestamp;
    if(image.size!=size||image.timestamp!=timestamp)
        throw std::runtime_error("3.8 loaded image identity changed");
    const std::span<const wuwa_client38_data::Address> address_rows=global?
        std::span<const wuwa_client38_data::Address>{wuwa_global38_data::addresses}:wuwa_client38_data::addresses;
    const std::span<const wuwa_client38_data::Range> code_rows=global?
        std::span<const wuwa_client38_data::Range>{wuwa_global38_data::code}:wuwa_client38_data::code;
    const std::span<const wuwa_client38_data::Range> fingerprint_rows=global?
        std::span<const wuwa_client38_data::Range>{wuwa_global38_data::fingerprints}:wuwa_client38_data::fingerprints;
    std::map<uintptr_t,uintptr_t> addresses;
    std::map<uintptr_t,std::string> fingerprints;
    std::map<uintptr_t,std::vector<unsigned char>> code;
    for(const auto& row:address_rows)addresses[row.key]=row.rva;
    addresses[0x4c49fa0]=global?wuwa_global38_data::root_motion_rva:0x4c49fa0;
    // The reviewed profile checks fixed new bytes; unknown EXEs still use the old resolver.
    for(const auto& row:code_rows){
        capture::Hash hash;hash.add(image.bytes.data()+row.rva,row.size);
        if(hash.finish()!=row.sha256)throw std::runtime_error("3.8 native code changed: "+std::to_string(row.key));
        code[row.key]={image.bytes.begin()+row.rva,image.bytes.begin()+row.rva+row.size};
    }
    for(const auto& row:fingerprint_rows)fingerprints[row.key]=row.sha256;
    wuwa_client::portable_addresses=std::move(addresses);
    wuwa_client::portable_fingerprints=std::move(fingerprints);
    wuwa_client::portable_code=std::move(code);
    wuwa_client::portable_identity=identity;wuwa_client::portable_size=image.size;
    wuwa_client::portable_timestamp=image.timestamp;wuwa_client::portable_ready=true;
    wuwa_client::selected=wuwa_client::Build::portable;
    return true;
}
}
