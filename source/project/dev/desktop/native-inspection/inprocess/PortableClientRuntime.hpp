#pragma once
#include "ClientProfile.hpp"
#include "PortableProfile.hpp"
#ifndef WUWA_UPDATE38_CAPTURE_ONLY
#include "ReviewedClient38.hpp"
#endif

namespace wuwa_portable_runtime {
inline bool pending{};
inline std::string disk_identity;
inline std::atomic<uint32_t> observed_timestamp{};
inline std::atomic<uint32_t> observed_image_size{};
inline void request(const std::string& hash){pending=true;disk_identity=hash;wuwa_client::portable_disk_identity=hash;wuwa_client::portable_contract_matched.store(false);wuwa_client::portable_unrecognized.store(true);}
inline void admit_disk(const std::string& hash,int region){
    if(!wuwa_client::select(hash)){
        // CN 3.8 still needs the reviewed live-image checks in prepare() before any hook.
        if(region==0||(region==1&&hash==wuwa_client::update38_hash))request(hash);
        else throw std::runtime_error("Client disk build changed; no camera hook");
    }
    if(region==1&&!wuwa_client::matches(wuwa_client::cn_hash)&&!(pending&&hash==wuwa_client::update38_hash))
        throw std::runtime_error("Package is for another client region");
    if(region==2&&!wuwa_client::matches(wuwa_client::global_hash))throw std::runtime_error("Package is for another client region");
    if(region==3&&!wuwa_client::matches(wuwa_client::bilibili_hash))throw std::runtime_error("Package is for another client region");
}
#ifdef WUWA_UPDATE38_CAPTURE_ONLY
inline void prepare(const std::filesystem::path& output){
#else
inline void prepare(){
#endif
    if(!pending)return;
    const auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if(base!=0x140000000ULL||capture::hash_file(capture::target_file())!=disk_identity)throw std::runtime_error("Portable module identity changed");
    wuwa_portable::Image image;image.bytes.resize(4096);
    if(!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(base),image.bytes.data(),image.bytes.size(),nullptr))throw std::runtime_error("Portable headers unavailable");
    const auto pe=image.get<uint32_t>(0x3c);if(pe>0x800)throw std::runtime_error("Portable PE offset rejected");
    const auto size=image.get<uint32_t>(pe+24+56);if(size<0x1000000||size>0x20000000)throw std::runtime_error("Portable module size rejected");
    image.bytes.resize(size);image.parse();
    observed_timestamp.store(image.timestamp,std::memory_order_relaxed);
    observed_image_size.store(image.size,std::memory_order_relaxed);
#ifdef WUWA_UPDATE38_CAPTURE_ONLY
    uint64_t bytes_read{};
#endif
    // Read the executable module only. Unreadable pages remain absent and cannot match a contract.
    for(const auto& s:image.sections)if(s.executable||s.readonly){
        for(uintptr_t at=s.begin;at<s.end;){MEMORY_BASIC_INFORMATION info{};
            if(VirtualQuery(reinterpret_cast<void*>(base+at),&info,sizeof(info))!=sizeof(info))throw std::runtime_error("Portable section query failed");
            const auto end=(std::min)(static_cast<uintptr_t>(s.end),reinterpret_cast<uintptr_t>(info.BaseAddress)+info.RegionSize-base);
            if(end<=at)throw std::runtime_error("Portable section progress rejected");
            if(info.State==MEM_COMMIT&&!(info.Protect&(PAGE_NOACCESS|PAGE_GUARD))&&info.AllocationBase==reinterpret_cast<void*>(base)){
                SIZE_T read{};if(!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(base+at),image.bytes.data()+at,end-at,&read)||read!=end-at)
                    throw std::runtime_error("Portable module read incomplete");
#ifdef WUWA_UPDATE38_CAPTURE_ONLY
                bytes_read+=read;
#endif
            }
            at=end;
        }
    }
#ifdef WUWA_UPDATE38_CAPTURE_ONLY
    // Reuse the module-only bytes already read for admission, before any camera hook.
    const auto path=output/L"update38-module.bin";
    std::ofstream file(path,std::ios::binary);
    file.write(reinterpret_cast<const char*>(image.bytes.data()),static_cast<std::streamsize>(image.bytes.size()));
    file.close();if(!file)throw std::runtime_error("Update38 module snapshot write failed");
    capture::Hash hash;hash.add(image.bytes.data(),image.bytes.size());
    std::ofstream manifest(output/L"update38-module.json",std::ios::binary);
    manifest<<"{\"status\":\"CAPTURED_NOT_ADAPTED\",\"pid\":"<<GetCurrentProcessId()
        <<",\"disk_sha256\":"<<capture::quoted(disk_identity)<<",\"mapped_sha256\":"<<capture::quoted(hash.finish())
        <<",\"image_base\":"<<base<<",\"image_size\":"<<image.size<<",\"bytes_read\":"<<bytes_read
        <<",\"read_only\":true,\"heap_captured\":false,\"camera_hooks_installed\":false,\"unreadable_pages_zeroed\":true}";
    manifest.close();if(!manifest)throw std::runtime_error("Update38 snapshot manifest write failed");
#else
    if(wuwa_update38::prepare(image,disk_identity)){pending=false;return;}
    std::map<uint32_t,uint32_t> addresses;
    try{
        addresses=wuwa_portable::Resolver(image).run();
    }catch(const std::exception& error){
        std::ostringstream detail;
        detail<<error.what()<<" (exe_sha256="<<disk_identity
              <<", timestamp=0x"<<std::hex<<image.timestamp
              <<", image_size=0x"<<image.size;
        if(!wuwa_update38::last_contract_miss.empty())detail<<", contracts="<<wuwa_update38::last_contract_miss;
        detail<<')';
        throw std::runtime_error(detail.str());
    }
    std::map<uintptr_t,uintptr_t> mapped;for(const auto& [key,value]:addresses)mapped[key]=value;
    std::map<uintptr_t,std::string> fingerprints;
    for(const auto& entry:wuwa_client_data::fingerprints){uintptr_t cn{};for(const auto& a:wuwa_client_data::addresses)if(a.legacy==entry.key)cn=a.cn;
        capture::Hash hash;hash.add(image.bytes.data()+addresses.at(static_cast<uint32_t>(cn)),entry.size);fingerprints[entry.key]=hash.finish();}
    std::map<uintptr_t,std::vector<unsigned char>> code;
    for(const auto& c:wuwa_portable_data::code){const auto it=addresses.find(c.key);if(it==addresses.end())continue;const auto n=std::strlen(c.data)/2;
        code[c.key]={image.bytes.begin()+it->second,image.bytes.begin()+it->second+n};}
    wuwa_client::portable_addresses=std::move(mapped);wuwa_client::portable_fingerprints=std::move(fingerprints);wuwa_client::portable_code=std::move(code);
    wuwa_client::portable_identity=disk_identity;wuwa_client::portable_disk_identity=disk_identity;
    wuwa_client::portable_contract_matched.store(false);wuwa_client::portable_unrecognized.store(false);
    wuwa_client::portable_size=image.size;wuwa_client::portable_timestamp=image.timestamp;
    wuwa_client::portable_ready=true;wuwa_client::selected=wuwa_client::Build::portable;pending=false;
#endif
}
}
