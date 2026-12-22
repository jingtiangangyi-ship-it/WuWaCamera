#pragma once
#include "NativeAnchorReader.hpp"
#include <array>
#include <algorithm>
#include <cstdint>
#include <ostream>
#include <vector>

namespace wuwa_bone_capture {
constexpr size_t stride=48, limit=512;
struct RawPose {
    std::array<unsigned char, stride> bytes{};
};
inline bool read_pose(uintptr_t address, RawPose& out, wuwa_anchor::Reader reader=&wuwa_anchor::copy) {
    if (!wuwa_anchor::object_pointer(address) || address>UINTPTR_MAX-stride) return false;
    if(reader==&wuwa_anchor::copy)return wuwa_anchor::copy_range(address,out.bytes.data(),stride);
    return reader(address,out.bytes.data(),24) && reader(address+24,out.bytes.data()+24,24);
}
inline void hex(std::ostream& out, const RawPose& pose) {
    constexpr char chars[]="0123456789abcdef";
    out << '"';
    for (const auto b:pose.bytes) out << chars[b>>4] << chars[b&15];
    out << '"';
}
struct Frame {
    uintptr_t mesh{}, data{};
    int32_t count{}, captured{};
    RawPose mesh_pose{};
    std::vector<RawPose> bones;
    bool coherent{}, complete{};
};
struct Head { uintptr_t data{}; int32_t count{}, capacity{}; };
static_assert(sizeof(Head)==16);
inline bool capture(uintptr_t mesh, size_t array_offset, Frame& out,
                    wuwa_anchor::Reader reader=&wuwa_anchor::copy) {
    out=Frame{};
    if (array_offset>0x800 || !wuwa_anchor::object_pointer(mesh)) return false;
    Head before{}, after{};
    if (!wuwa_anchor::field(reader,mesh,array_offset,before) ||
        !wuwa_anchor::object_pointer(before.data) || before.count<16 || before.count>4096 ||
        before.capacity<before.count || before.capacity>4096 ||
        !read_pose(mesh+0x1e0,out.mesh_pose,reader)) return false;
    out.mesh=mesh; out.data=before.data; out.count=before.count;
    const auto count=(std::min)(static_cast<size_t>(before.count),limit);
    out.bones.resize(count);
    for(size_t i=0;i<count;++i) {
        if(before.data>UINTPTR_MAX-(i+1)*stride || !read_pose(before.data+i*stride,out.bones[i],reader)) return false;
        ++out.captured;
    }
    RawPose final_pose{};
    if(!wuwa_anchor::field(reader,mesh,array_offset,after) || !read_pose(mesh+0x1e0,final_pose,reader)) return false;
    out.coherent=before.data==after.data && before.count==after.count && before.capacity==after.capacity &&
        out.mesh_pose.bytes==final_pose.bytes;
    // Matching headers cannot prove that the animation buffer did not change in place.
    out.complete=out.coherent && static_cast<size_t>(out.captured)==static_cast<size_t>(out.count);
    return out.coherent;
}
inline void report(std::ostream& out,const Frame& frame) {
    out << "{\"storage_layout\":\"RAW48_CANDIDATE\",\"head_identity_verified\":false,"
           "\"coordinate_space_verified\":false,\"animation_frame_atomic\":false,\"header_and_mesh_stable\":"
        << (frame.coherent ? "true":"false") << ",\"complete\":" << (frame.complete?"true":"false")
        << ",\"count\":" << frame.count << ",\"captured\":" << frame.captured << ",\"mesh_raw48\":";
    hex(out,frame.mesh_pose);
    out << ",\"bone_raw48\":[";
    for(int32_t i=0;i<frame.captured;++i) { if(i)out<<','; hex(out,frame.bones[static_cast<size_t>(i)]); }
    out << "]}";
}
}
