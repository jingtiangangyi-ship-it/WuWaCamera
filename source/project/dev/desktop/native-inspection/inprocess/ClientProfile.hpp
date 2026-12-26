#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include "ClientProfileData.hpp"
#include "GlobalClientProfileData.hpp"
#include <map>
#include <vector>
#include <string>
#include <cstring>

namespace wuwa_client {
enum class Build { legacy, cn_20261018, global_20261018, bilibili_20261018, portable };
inline std::atomic<Build> selected{Build::legacy};
inline std::atomic<bool> portable_ready{};
inline std::string portable_identity;
inline std::string portable_disk_identity;
inline std::atomic<bool> portable_contract_matched{};
inline std::atomic<bool> portable_unrecognized{};
inline uintptr_t portable_size{};inline uint32_t portable_timestamp{};
inline std::map<uintptr_t,uintptr_t> portable_addresses;
inline std::map<uintptr_t,std::string> portable_fingerprints;
inline std::map<uintptr_t,std::vector<unsigned char>> portable_code;
inline uintptr_t from_cn(uintptr_t address){
    if(selected.load()!=Build::portable)return address;
    if(!portable_ready)throw std::runtime_error("Portable profile not verified");
    return portable_addresses.at(address);
}
inline std::string portable_hex(uintptr_t address,size_t size){
    for(const auto& [start,bytes]:portable_code)if(start<=address&&address-start<=bytes.size()&&size<=bytes.size()-(address-start)){
        std::string value;for(size_t i=0;i<size;++i){const auto b=bytes[address-start+i];value+="0123456789abcdef"[b>>4];value+="0123456789abcdef"[b&15];}return value;
    }
    throw std::runtime_error("Portable code contract unavailable");
}
inline constexpr std::string_view legacy_hash="61746ca0ccfb39326e56d86f08f907b48cd262a3ea00299b3758b4c909177633";
inline constexpr std::string_view cn_hash="c4956c30be531f3b992eabe42fa92fa9d10186000fe12e7546a11e1179bdac18";
inline constexpr std::string_view update38_hash="38b3980f0436d8ead42a0ff8c45c183936ed02cd8b4b33944a03316b68cfd887";
inline constexpr std::string_view global38_hash="f648064a90fa818912ce037af9d5c3fd6b94973a415a64862ff52b3cd23e3761";
inline constexpr std::string_view global_hash="4d1eb012c26e476a2b7abe64889d4b641bcb4e92f20881747affc6d137cf31e9";
inline constexpr std::string_view bilibili_hash="0b93442831d565d9d3b3101f601e5cb6273552cb900e7aa27e0caaaa2e652859";
inline bool cn_layout(){const auto build=selected.load();return build==Build::cn_20261018||build==Build::bilibili_20261018||build==Build::portable;}
static_assert([]{
    if(wuwa_client_data::addresses.size()!=wuwa_global_client_data::addresses.size()||
       wuwa_client_data::fingerprints.size()!=wuwa_global_client_data::fingerprints.size())return false;
    for(size_t i=0;i<wuwa_client_data::addresses.size();++i)
        if(wuwa_client_data::addresses[i].legacy!=wuwa_global_client_data::addresses[i].legacy)return false;
    for(size_t i=0;i<wuwa_client_data::fingerprints.size();++i){
        const auto& cn=wuwa_client_data::fingerprints[i];const auto& global=wuwa_global_client_data::fingerprints[i];
        if(cn.key!=global.key||cn.size!=global.size||std::string_view{cn.legacy}!=global.legacy)return false;
    }
    return true;
}());
// Selection happens on the worker before publishing either camera hook.
inline bool select(std::string_view hash) {
    if(hash==legacy_hash){selected.store(Build::legacy);portable_ready.store(false);portable_contract_matched.store(false);portable_unrecognized.store(false);return true;}
    if(hash==cn_hash){selected.store(Build::cn_20261018);portable_ready.store(false);portable_contract_matched.store(false);portable_unrecognized.store(false);return true;}
    if(hash==global_hash){selected.store(Build::global_20261018);portable_ready.store(false);portable_contract_matched.store(false);portable_unrecognized.store(false);return true;}
    if(hash==bilibili_hash){selected.store(Build::bilibili_20261018);portable_ready.store(false);portable_contract_matched.store(false);portable_unrecognized.store(false);return true;}
    return false;
}
inline bool matches(std::string_view hash) {
    const auto build=selected.load();
    if(build==Build::portable)return hash==portable_identity;
    return hash==(build==Build::legacy?legacy_hash:build==Build::cn_20261018?cn_hash:build==Build::bilibili_20261018?bilibili_hash:global_hash);
}
inline bool matches_disk(std::string_view hash) {
    const auto build=selected.load();
    if(build==Build::portable)return hash==(portable_contract_matched.load()?portable_disk_identity:portable_identity);
    return matches(hash);
}
inline constexpr std::string_view cn40_hash="a79a2a6fa2ecb5c9ad23316b30270be6a61861ac7794c25c347fff9ee9982d10";
inline constexpr std::string_view bili40_hash="b1cad02e2aeb681e44082d0a49e86a7d1535c07b10bbf5d15e55217d64b64930";
inline constexpr std::string_view global40_hash="0abe9f76e60aee73e207294b68d5cb27e671fbb53d0e289ddb50f4e822d13a78";
inline bool update40(){return matches(cn40_hash)||matches(bili40_hash)||matches(global40_hash);}
inline bool update38(){
    return matches(update38_hash)||matches(global38_hash)||
        (selected.load()==Build::portable&&portable_ready.load()&&portable_timestamp>0x6ad00000);
}
inline const char* name() {
    const auto build=selected.load();
    if(build==Build::portable){
        const bool contract=portable_contract_matched.load();
        if(matches(bili40_hash))return "BILIBILI_40_20261222_REVIEWED";
        if(matches(global40_hash))return contract?"GLOBAL_40_CONTRACT_MATCHED":"GLOBAL_40_20261222_REVIEWED";
        if(matches(cn40_hash))return contract?"CN_40_CONTRACT_MATCHED":"CN_40_20261222_REVIEWED";
        if(portable_identity==update38_hash)return contract?"CN_38_CONTRACT_MATCHED":"CN_38_20261112_REVIEWED";
        if(portable_identity==global38_hash)return contract?"GLOBAL_38_CONTRACT_MATCHED":"GLOBAL_38_20261113_REVIEWED";
        return "PORTABLE_CN_CONTRACTS_VERIFIED";
    }
    if(build==Build::legacy&&portable_unrecognized.load())return "UNRECOGNIZED_CLIENT";
    return build==Build::legacy?"CN_61746CA0_LEGACY":build==Build::cn_20261018?"CN_C4956C30_20261018":build==Build::bilibili_20261018?"BILIBILI_0B934428_20261018":"GLOBAL_4D1EB012_20261018";
}
inline uintptr_t image_size(){return selected.load()==Build::portable?portable_size:selected.load()==Build::global_20261018?0xad1e000:selected.load()==Build::bilibili_20261018?0xadbb000:0xadbc000;}
inline uint32_t timestamp(){
    const auto build=selected.load();
    if(build==Build::portable)return portable_timestamp;
    return build==Build::legacy?0x6aa96d56:cn_layout()?0x6ace6232:0x6ace6377;
}
inline uintptr_t rva(uintptr_t key) {
    const auto build=selected.load(std::memory_order_relaxed);
    if(build==Build::portable){for(const auto& address:wuwa_client_data::addresses)if(address.legacy==key)return from_cn(address.cn);throw std::runtime_error("Portable address key absent");}
    if(build==Build::legacy)return key;
    if(cn_layout()){
        for(const auto& address:wuwa_client_data::addresses)if(address.legacy==key)return address.cn;
    }else{
        for(const auto& address:wuwa_global_client_data::addresses)if(address.legacy==key)return address.global;
    }
    throw std::runtime_error("Address is absent from the selected client profile");
}
inline const char* fingerprint(uintptr_t key,size_t size) {
    if(selected.load()==Build::portable){
        if(!portable_ready)throw std::runtime_error("Portable fingerprint not verified");
        for(const auto& entry:wuwa_client_data::fingerprints)if(entry.key==key&&entry.size==size)return portable_fingerprints.at(key).c_str();
        throw std::runtime_error("Portable code range absent");
    }
    if(selected.load()==Build::global_20261018){
        for(const auto& entry:wuwa_global_client_data::fingerprints)if(entry.key==key&&entry.size==size)return entry.global;
        throw std::runtime_error("Code range is absent from the selected global client profile");
    }
    for(const auto& entry:wuwa_client_data::fingerprints)if(entry.key==key&&entry.size==size)
        return selected.load()==Build::legacy?entry.legacy:entry.cn;
    throw std::runtime_error("Code range is absent from the selected client profile");
}
}
