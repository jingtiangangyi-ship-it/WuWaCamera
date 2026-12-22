#pragma once
#include "ClientProfile.hpp"
#include <array>

namespace wuwa_tick_body {
struct Profile {
    wuwa_client::Build build;
    uintptr_t face_rva,controller_return_rva,pawn_type_rva,movement_type_rva,control_getter_rva;
    std::array<std::array<uintptr_t,3>,3> descriptors;
    const char* face_hex;
};
// Each region is matched to its executable hash and independently captured native code.
inline constexpr Profile cn_profile{
    wuwa_client::Build::cn_20261018,0x53cf090,0x545ec23,0x76867b0,0x841f920,0x5058400,
    {{{0x8759128,0x87594e0,0x57d1d40},{0x861f110,0x78807d8,0x57b9710},{0x861f148,0x78807b8,0x57b9720}}},
    "4889742410574883ec40448b81b8020000488bfa488bf141f6c0070f84f700000048895c2450488b99a00100004885db74600f108be00100000f1083a00100000fc2c1040f50c00f294c242085c07432488d542430488d4c24200f118ba0010000e81a34dafdf20f1000f20f1183b00100008b40088983b8010000448b86b8020000f20f1083b00100008b83b8010000eb0ef20f1005066053048b0508605304488b5c245089442438488d442430f20f11442430f20f10008b4008f20f114424208944242841f6c001750af30f10442420f30f110741f6c002750bf30f10442424f30f11470441f6c004750bf30f10442428f30f114708f20f1007488d5424308b47084533c0488bcef20f1144243089442438e828b49cff488b7424584883c4405fc3"};
inline constexpr Profile global_profile{
    wuwa_client::Build::global_20261018,0x53be210,0x544dda3,0x76194a0,0x83ab4e0,0x5046910,
    {{{0x86e48f8,0x86e4cb0,0x57bf8b0},{0x85aa8d0,0x78134c8,0x57a7280},{0x85aa908,0x78134a8,0x57a7290}}},
    "4889742410574883ec40448b81b8020000488bfa488bf141f6c0070f84f700000048895c2450488b99a00100004885db74600f108be00100000f1083a00100000fc2c1040f50c00f294c242085c07432488d542430488d4c24200f118ba0010000e88aded9fdf20f1000f20f1183b00100008b40088983b8010000448b86b8020000f20f1083b00100008b83b8010000eb0ef20f1005068e4b048b05088e4b04488b5c245089442438488d442430f20f11442430f20f10008b4008f20f114424208944242841f6c001750af30f10442420f30f110741f6c002750bf30f10442424f30f11470441f6c004750bf30f10442428f30f114708f20f1007488d5424308b47084533c0488bcef20f1144243089442438e8b8a79cff488b7424584883c4405fc3"};
inline constexpr const char* setter_hex[]{"8389b802000002c3","8089c002000004c3","8089c002000008c3"};
inline constexpr Profile bilibili_profile=[]{auto profile=cn_profile;profile.build=wuwa_client::Build::bilibili_20261018;return profile;}();
inline constexpr char control_getter_hex[]="8b8128030000f20f108120030000f20f1102894208488bc2c3";
inline Profile make_portable_profile(const char* text){
    Profile v=cn_profile;v.build=wuwa_client::Build::portable;
    v.face_rva=wuwa_client::from_cn(v.face_rva);v.controller_return_rva=wuwa_client::from_cn(v.controller_return_rva);
    v.pawn_type_rva=wuwa_client::from_cn(v.pawn_type_rva);v.movement_type_rva=wuwa_client::from_cn(v.movement_type_rva);
    v.control_getter_rva=wuwa_client::from_cn(v.control_getter_rva);
    for(auto& row:v.descriptors)for(auto& value:row)value=wuwa_client::from_cn(value);
    v.face_hex=text;return v;
}
inline const Profile* selected_profile(){
    switch(wuwa_client::selected.load()){
    case wuwa_client::Build::cn_20261018:return &cn_profile;
    case wuwa_client::Build::bilibili_20261018:return &bilibili_profile;
    case wuwa_client::Build::global_20261018:return &global_profile;
    case wuwa_client::Build::portable:{
        static const std::string bytes=wuwa_client::portable_hex(cn_profile.face_rva,std::strlen(cn_profile.face_hex)/2);
        static const Profile p=make_portable_profile(bytes.c_str());return &p;
    }
    default:return nullptr;
    }
}
}
