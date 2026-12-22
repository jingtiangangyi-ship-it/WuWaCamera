#pragma once
#include "NativeAnchorReader.hpp"
#include <algorithm>
#include <array>

namespace wuwa_near_clip {
inline constexpr uintptr_t builder_rva=0x4ecbd90,main_return_rva=0x52805fd;
using Builder=void(*)(void*,uint8_t,void*,void*);
using Matrix=std::array<float,16>;
struct Ticket {const void* owner{};const void* view{};uintptr_t actor{};uint64_t generation{},tick{};int tenths{};};
inline thread_local Ticket pending;
inline void clear(){pending={};}
inline Ticket take(const void* view,uintptr_t site,uint64_t now){
    const auto ticket=pending;clear();
    if(ticket.view!=view||site!=wuwa_client::rva(main_return_rva)||now<ticket.tick||now-ticket.tick>250||ticket.tenths<1||ticket.tenths>1000)return {};
    return ticket;
}
inline bool patch(Matrix& matrix,int tenths){
    if(tenths<1||tenths>1000)return false;
    for(float value:matrix)if(!std::isfinite(value)||std::abs(value)>1e6f)return false;
    if(matrix[0]<=0||matrix[5]<=0||matrix[10]!=0||matrix[11]!=1||matrix[15]!=0||matrix[14]<=0||matrix[14]>10000)return false;
    // The verified caller produces infinite-far reversed-Z matrices. Preserve FOV and off-center terms.
    for(size_t i:{1,2,3,4,6,7,12,13})if(matrix[i]!=0)return false;
    matrix[14]=static_cast<float>(tenths)/10;return true;
}
inline bool read(uintptr_t address,void* output,size_t size){
    auto* bytes=static_cast<unsigned char*>(output);
    for(size_t at=0;at<size;at+=32)if(!wuwa_anchor::copy(address+at,bytes+at,std::min(size-at,size_t{32})))return false;
    return true;
}
inline bool writable(uintptr_t address,size_t size){
    MEMORY_BASIC_INFORMATION page{};
    if(!VirtualQuery(reinterpret_cast<void*>(address),&page,sizeof(page))||page.State!=MEM_COMMIT||page.Type!=MEM_PRIVATE||
       (page.Protect&PAGE_GUARD)||(page.Protect&0xff)!=PAGE_READWRITE)return false;
    const auto offset=address-reinterpret_cast<uintptr_t>(page.BaseAddress);
    return offset<page.RegionSize&&size<=page.RegionSize-offset;
}
inline bool write(void* output,int tenths,float& previous)noexcept{
    const auto data=reinterpret_cast<uintptr_t>(output);
    if(data<0x10000||data>0x00007fffffff0000ULL-0xf1||!writable(data+0x50,0xa1))return false;
    Matrix primary{},secondary{};uint8_t alternate{};
    if(!read(data+0x50,&primary,sizeof(primary))||!read(data+0xf0,&alternate,sizeof(alternate))||alternate>1)return false;
    previous=primary[14];auto changed=primary;if(!patch(changed,tenths))return false;
    if(alternate){
        if(!read(data+0xb0,&secondary,sizeof(secondary))||secondary[14]!=primary[14])return false;
        auto validated=secondary;if(!patch(validated,tenths))return false;
    }
    __try{
        if(std::memcmp(reinterpret_cast<const void*>(data+0x50),primary.data(),sizeof(primary))!=0||
           *reinterpret_cast<const uint8_t*>(data+0xf0)!=alternate||
           (alternate&&std::memcmp(reinterpret_cast<const void*>(data+0xb0),secondary.data(),sizeof(secondary))!=0))return false;
        std::memcpy(reinterpret_cast<void*>(data+0x88),&changed[14],sizeof(float));
        if(alternate)std::memcpy(reinterpret_cast<void*>(data+0xe8),&changed[14],sizeof(float));
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
}
