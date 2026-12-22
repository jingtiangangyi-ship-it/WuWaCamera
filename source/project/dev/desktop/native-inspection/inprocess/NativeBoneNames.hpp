#pragma once
#include "NativeAnchorReader.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Fixed-capture layout, not a generic Unreal layout. No native methods are called.
namespace wuwa_bone_names {
inline constexpr uintptr_t pool_rva=0x99663c0, pool_ready_rva=0x9942534;
inline constexpr uintptr_t observed_mesh_vtable_rva=0x843db08;
inline constexpr size_t asset_offset=0x5d0, info_offset=0x3b8, max_bones=512, max_name=128;
inline size_t current_asset_offset(){return wuwa_client::update40()?0x618:asset_offset;}
inline size_t reference_info_offset(){return wuwa_client::update40()?0x3d0:wuwa_client::update38()?0x3c8:info_offset;}
struct Name { uint32_t comparison{}, display{}, number{}; };
struct Info { Name name{}; int32_t parent{}; };
struct Array { uintptr_t data{}; int32_t count{}, capacity{}; };
static_assert(sizeof(Name)==12 && sizeof(Info)==16 && sizeof(Array)==16);
inline bool bytes(wuwa_anchor::Reader reader,uintptr_t address,void* output,size_t count) {
    if(address<0x10000 || address>0x00007fffffff0000ULL || count>0x00007fffffff0000ULL-address) return false;
    auto* destination=static_cast<unsigned char*>(output);
    for(size_t offset=0;offset<count;) {
        const auto chunk=(std::min)(size_t{32},count-offset);
        if(!reader(address+offset,destination+offset,chunk))return false;
        offset+=chunk;
    }
    return true;
}
inline std::string canonical(std::string value) {
    std::string out;
    for(unsigned char ch:value) {
        if(ch==' ' || ch=='_' || ch=='-')continue;
        out+=static_cast<char>(ch>='A' && ch<='Z' ? ch+('a'-'A'):ch);
    }
    return out;
}
inline bool is_head(const std::string& name) {
    const auto key=canonical(name);
    return key=="head" || key=="bip001head" || key=="bip01head" || key=="headm";
}
inline bool is_neck(const std::string& name) {
    const auto key=canonical(name);
    return key=="neck" || key=="neck01" || key=="bip001neck" || key=="bip001neck1" || key=="bip01neck" || key=="neckm";
}
inline bool resolve(uintptr_t base,Name name,std::string& result,wuwa_anchor::Reader reader) {
    const uint32_t block=name.comparison>>16;
    const uint32_t offset=(name.comparison&0xffff)*4;
    // This is a conservative read bound, not evidence about the allocator's maximum.
    const auto pool=wuwa_client::rva(pool_rva);
    if(block>=8192 || name.number>1000000 || base>UINTPTR_MAX-pool-0x10010)return false;
    uintptr_t block_pointer{}, final_block{};
    if(!wuwa_anchor::field(reader,base+pool,0x10+static_cast<size_t>(block)*8,block_pointer) ||
       !wuwa_anchor::object_pointer(block_pointer) || block_pointer>UINTPTR_MAX-offset-6)return false;
    const uintptr_t entry=block_pointer+offset;
    uint16_t header{}, final_header{};
    if(!bytes(reader,entry+4,&header,sizeof(header)))return false;
    const size_t count=header>>1;
    if(!count || count>max_name)return false;
    result.clear();
    if(header&1) {
        std::array<wchar_t,max_name> text{};
        if(!bytes(reader,entry+6,text.data(),count*2))return false;
        for(size_t i=0;i<count;++i)if(text[i]<32 || text[i]==127)return false;
        const int length=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),static_cast<int>(count),nullptr,0,nullptr,nullptr);
        if(length<=0)return false;
        result.resize(static_cast<size_t>(length));
        if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),static_cast<int>(count),result.data(),length,nullptr,nullptr)!=length)return false;
    } else {
        result.resize(count);
        if(!bytes(reader,entry+6,result.data(),count))return false;
        for(unsigned char ch:result)if(ch<32 || ch>=127)return false;
    }
    if(!wuwa_anchor::field(reader,base+pool,0x10+static_cast<size_t>(block)*8,final_block) || final_block!=block_pointer ||
       !bytes(reader,entry+4,&final_header,sizeof(final_header)) || final_header!=header)return false;
    if(name.number)result+='_'+std::to_string(name.number-1);
    return true;
}
struct Bone { Info info{}; std::string text; };
struct Snapshot {
    uintptr_t mesh{}, asset{};
    Array array{};
    std::vector<Bone> bones;
    int32_t head{-1}, neck{-1};
    bool names_verified{}, head_name_unique{}, head_descends_from_neck{};
    const char* reason{"NOT_READ"};
};
inline Snapshot read(uintptr_t mesh,uintptr_t base,int32_t pose_count,bool profile_verified,
                     wuwa_anchor::Reader reader=&wuwa_anchor::copy) {
    Snapshot out;out.mesh=mesh;
    if(!profile_verified){out.reason="PROFILE_NOT_VERIFIED";return out;}
    const auto ready_rva=wuwa_client::rva(pool_ready_rva);
    if(base>UINTPTR_MAX-ready_rva){out.reason="BASE_OVERFLOW";return out;}
    uint8_t ready{};
    uintptr_t component_vtable{};
    if(!wuwa_anchor::field(reader,mesh,0,component_vtable) || component_vtable!=base+wuwa_client::rva(observed_mesh_vtable_rva)) {
        out.reason="UNSUPPORTED_COMPONENT_TYPE";return out;
    }
    if(!bytes(reader,base+ready_rva,&ready,sizeof(ready)) || ready!=1) {
        out.reason="NAME_POOL_NOT_READY_NO_INITIALIZATION";return out;
    }
    if(!wuwa_anchor::field(reader,mesh,current_asset_offset(),out.asset) || !wuwa_anchor::object_pointer(out.asset)) {
        out.reason="SKELETAL_ASSET_NOT_READABLE";return out;
    }
    if(!wuwa_anchor::field(reader,out.asset,reference_info_offset(),out.array) || !wuwa_anchor::object_pointer(out.array.data) ||
       out.array.count<1 || out.array.count>static_cast<int32_t>(max_bones) ||
       out.array.capacity<out.array.count || out.array.capacity>4096 || out.array.count!=pose_count) {
        out.reason="REFERENCE_POSE_COUNT_MISMATCH_OR_INVALID";return out;
    }
    int head_count=0;
    out.bones.resize(static_cast<size_t>(out.array.count));
    for(int32_t i=0;i<out.array.count;++i) {
        auto& bone=out.bones[static_cast<size_t>(i)];
        const size_t offset=static_cast<size_t>(i)*sizeof(Info);
        if(out.array.data>UINTPTR_MAX-offset || !bytes(reader,out.array.data+offset,&bone.info,sizeof(Info))) {
            out.reason="BONE_INFO_READ_FAILED";return out;
        }
        if((i==0 && bone.info.parent!=-1) || (i>0 && (bone.info.parent<0 || bone.info.parent>=i))) {
            out.reason="REFERENCE_PARENT_TREE_INVALID";return out;
        }
        if(!resolve(base,bone.info.name,bone.text,reader)) {out.reason="BONE_NAME_DECODE_FAILED";return out;}
        if(is_head(bone.text)){out.head=i;++head_count;}
    }
    // Recheck the immutable-table assumption as well as the mesh/asset links.
    for(int32_t i=0;i<out.array.count;++i) {
        Info final_info{};
        if(!bytes(reader,out.array.data+static_cast<size_t>(i)*sizeof(Info),&final_info,sizeof(final_info)) ||
           std::memcmp(&final_info,&out.bones[static_cast<size_t>(i)].info,sizeof(Info))!=0) {
            out.reason="REFERENCE_INFO_CHANGED";return out;
        }
    }
    uintptr_t final_asset{};Array final_array{};
    if(!wuwa_anchor::field(reader,mesh,current_asset_offset(),final_asset) || final_asset!=out.asset ||
       !wuwa_anchor::field(reader,out.asset,reference_info_offset(),final_array) ||
       std::memcmp(&out.array,&final_array,sizeof(Array))!=0) {
        out.reason="REFERENCE_IDENTITY_CHANGED";return out;
    }
    out.names_verified=true;
    if(head_count!=1){out.head=-1;out.reason=head_count ? "HEAD_NAME_AMBIGUOUS":"HEAD_NAME_NOT_FOUND";return out;}
    out.head_name_unique=true;
    for(int32_t parent=out.bones[static_cast<size_t>(out.head)].info.parent;parent>=0;
        parent=out.bones[static_cast<size_t>(parent)].info.parent) {
        if(is_neck(out.bones[static_cast<size_t>(parent)].text)){out.neck=parent;out.head_descends_from_neck=true;break;}
    }
    out.reason=out.head_descends_from_neck ? "NAMED_HEAD_NECK_CHAIN_OBSERVED_EYE_UNCALIBRATED":"NAMED_HEAD_WITHOUT_NECK_MATCH";
    return out;
}
}
