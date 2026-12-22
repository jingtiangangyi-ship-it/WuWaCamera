#pragma once
#include "NativeAnchorReader.hpp"
#include "BonePoseCapture.hpp"
#include "HeadRotation.hpp"

namespace wuwa_actor_heading {
struct Sample {
    wuwa_eye::Vec rotation{};
    wuwa_eye::Transform world;
    bool valid{};
    const char* reason{"ROOT_TRANSFORM_UNAVAILABLE"};
};
// Captured current CN and Global K2_GetActorRotation read the root quaternion at +0x1e0.
// Read its transform directly to avoid mutating the getter's rotator cache.
inline Sample read(const wuwa_anchor::Snapshot& anchor,wuwa_anchor::Reader reader=&wuwa_anchor::copy){
    Sample out;wuwa_bone_capture::RawPose before{},after{};uintptr_t root{};
    if(!anchor.actor_readable||!wuwa_anchor::object_pointer(anchor.pawn)||!wuwa_anchor::object_pointer(anchor.root)||
       !wuwa_bone_capture::read_pose(anchor.root+0x1e0,before,reader))return out;
    float values[12]{};std::memcpy(values,before.bytes.data(),sizeof(values));
    std::copy_n(values,4,out.world.rotation.begin());std::copy_n(values+4,3,out.world.translation.begin());
    std::copy_n(values+8,3,out.world.scale.begin());
    if(!wuwa_eye::valid(out.world)){out.reason="ROOT_TRANSFORM_INVALID";return out;}
    for(size_t i=0;i<3;++i)if(std::abs(out.world.translation[i]-anchor.pivot[i])>0.01f){out.reason="ROOT_TRANSLATION_CHANGED";return out;}
    if(!wuwa_anchor::field(reader,anchor.pawn,0x1a0,root)||root!=anchor.root||
       !wuwa_bone_capture::read_pose(anchor.root+0x1e0,after,reader)||before.bytes!=after.bytes){
        out.reason="ROOT_TRANSFORM_CHANGED_DURING_READ";return out;
    }
    out.rotation=wuwa_head_rotation::angles(out.world.rotation);
    out.valid=wuwa_eye::finite(out.rotation);out.reason=out.valid?"ROOT_COMPONENT_WORLD_QUATERNION":"ROOT_ANGLE_INVALID";
    return out;
}
}
