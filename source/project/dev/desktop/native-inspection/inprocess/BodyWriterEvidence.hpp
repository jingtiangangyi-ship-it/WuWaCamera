#pragma once
#include "NativeAnchorReader.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace wuwa_body_evidence {
struct Target {
    uintptr_t base{},player{},pawn{},root{},controller{},movement{},root_type{},movement_type{},controller_type{};
    uint64_t generation{},preference_revision{};
    bool operator==(const Target&)const=default;
    explicit operator bool()const{return base&&pawn&&root&&root_type;}
};
struct Hooks {uintptr_t target{},destination{},trampoline{};std::vector<uint8_t> original;};
class Capture {
    unsigned attempts_{};bool complete_{};
    static bool read_span(uintptr_t address,void* output,size_t count){
        auto* bytes=static_cast<unsigned char*>(output);
        for(size_t at=0;at<count;){
            const auto chunk=(std::min)(count-at,size_t{0x1000}-((address+at)&0xfff));
            if(!wuwa_anchor::copy_range(address+at,bytes+at,chunk))return false;
            at+=chunk;
        }
        return true;
    }
public:
    template<class Current>
    void poll(const std::filesystem::path& output,Current current,const Hooks& hooks){
        if(complete_||attempts_>=3)return;
        const auto target=current();if(!target)return;
        ++attempts_;
        const auto folder=output/("body-writer-code-"+std::to_string(attempts_));
        std::error_code error;std::filesystem::create_directory(folder,error);
        if(error)return;
        std::ofstream manifest(folder/"manifest.json",std::ios::binary|std::ios::trunc);
        if(!manifest)return;
        LARGE_INTEGER clock{},frequency{};QueryPerformanceCounter(&clock);QueryPerformanceFrequency(&frequency);
        manifest<<"{\"read_only\":true,\"raw_windows_not_function_boundaries\":true,\"qpc\":"<<clock.QuadPart
            <<",\"qpc_frequency\":"<<frequency.QuadPart<<",\"module_base\":"<<target.base
            <<",\"player\":"<<target.player<<",\"pawn\":"<<target.pawn<<",\"root\":"<<target.root
            <<",\"controller\":"<<target.controller<<",\"movement\":"<<target.movement
            <<",\"root_vtable\":"<<target.root_type<<",\"generation\":"<<target.generation
            <<",\"known_face_hook\":{\"target\":"<<hooks.target<<",\"destination\":"<<hooks.destination
            <<",\"trampoline\":"<<hooks.trampoline<<",\"original_entry_bytes\":\"";
        constexpr char hex[]="0123456789abcdef";
        for(const auto byte:hooks.original)manifest<<hex[byte>>4]<<hex[byte&15];
        manifest<<"\"},\"regions\":[";
        struct Region {const char* name;uintptr_t table;size_t slot,size;};
        const Region regions[]{
            {"root_slot_4f0",target.root_type,0x4f0,0x5000},
            {"root_slot_550",target.root_type,0x550,0x3000},
            {"root_slot_810",target.root_type,0x810,0x3000},
            {"movement_slot_4d8",target.movement_type,0x4d8,0x1000},
            {"movement_slot_540",target.movement_type,0x540,0x1000},
            {"controller_slot_788",target.controller_type,0x788,0x1000}
        };
        bool first=true,all_read=true;
        for(const auto& region:regions){
            uintptr_t address{};
            const bool resolved=wuwa_anchor::field(&wuwa_anchor::copy,region.table,region.slot,address);
            const auto image_size=wuwa_client::image_size();
            const bool in_image=resolved&&address>=target.base&&address-target.base<image_size&&
                region.size<=image_size-(address-target.base);
            std::vector<unsigned char> bytes(region.size);
            const bool readable=in_image&&read_span(address,bytes.data(),bytes.size());
            bool saved=false;
            if(readable){
                std::ofstream file(folder/(std::string(region.name)+".bin"),std::ios::binary|std::ios::trunc);
                if(file){file.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));saved=static_cast<bool>(file);}
            }
            all_read=all_read&&saved;
            if(!first)manifest<<',';first=false;
            manifest<<"{\"name\":\""<<region.name<<"\",\"slot\":"<<region.slot<<",\"address\":"<<address
                <<",\"rva\":"<<(in_image?address-target.base:0)<<",\"size\":"<<region.size
                <<",\"read\":"<<(readable?"true":"false")<<",\"saved\":"<<(saved?"true":"false")<<'}';
        }
        const bool same=current()==target;
        manifest<<"],\"identity_stable\":"<<(same?"true":"false")
                <<",\"complete\":"<<(all_read&&same?"true":"false")<<'}';
        manifest.flush();complete_=all_read&&same&&static_cast<bool>(manifest);
    }
};
}
