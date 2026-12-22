#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "ClientProfile.hpp"

namespace wuwa_native {
inline constexpr uintptr_t viewpoint_rva = 0x5281140;
inline constexpr uintptr_t localplayer_vtable_rva = 0x84b7520;
inline constexpr uintptr_t projection_return_rva = 0x527fd39;
inline constexpr uintptr_t scene_return_rva = 0x5278082;
using Viewpoint = void(*)(void*, void*, int32_t, int32_t);
struct Pose { float location[3]; float rotation[3]; };
struct ViewHeader { Pose pose; float fov; };
static_assert(sizeof(Pose) == 24 && offsetof(ViewHeader, fov) == 24 && sizeof(ViewHeader) == 28);
enum class Caller { other, projection, scene };
inline Caller caller(uintptr_t return_rva) {
    if (return_rva == wuwa_client::rva(projection_return_rva)) return Caller::projection;
    if (return_rva == wuwa_client::rva(scene_return_rva)) return Caller::scene;
    return Caller::other;
}
inline bool valid(const ViewHeader& header) {
    if (!std::isfinite(header.fov) || header.fov <= 1 || header.fov >= 179) return false;
    for (const auto value : header.pose.location)
        if (!std::isfinite(value) || std::abs(value) > 1.0e8f) return false;
    for (const auto value : header.pose.rotation)
        if (!std::isfinite(value) || std::abs(value) > 3600) return false;
    return true;
}
struct ApplyContext {
    uintptr_t return_rva{};
    int32_t stereo_pass{}, view_index{}, mode{};
    bool runtime_sites_verified{}, view_thread_verified{}, gameplay_allowed{}, foreground{};
    bool actor_anchor_verified{}, eye_anchor_verified{}, camera_write_approved{};
    bool supporting_projection_verified{};
    bool experimental_eye_candidate_approved{};
    bool full_head_rotation_approved{};
    bool transition_to_original_approved{},transition_rotation_approved{};
    bool gravity_rotation_approved{};
    bool shoulder_bank_roll_approved{};
    float shoulder_bank_roll_limit{3.0f};
};
// Consume the existing Lua solver's result; camera math and input are not duplicated here.
inline bool apply_solver_pose(ViewHeader& output, const Pose& solved, const ApplyContext& context) {
    const bool allowed_pass=context.stereo_pass==0 || (context.stereo_pass==1 &&
        context.supporting_projection_verified && caller(context.return_rva)==Caller::projection);
    if (!context.camera_write_approved || !context.runtime_sites_verified || !context.view_thread_verified ||
        !context.gameplay_allowed || !context.foreground || !allowed_pass || context.view_index != 0 ||
        caller(context.return_rva) == Caller::other || !valid(output)) return false;
    if (context.mode == 3) {
        // A bounded candidate experiment does not certify a skeletal eye anchor.
        if (!context.eye_anchor_verified && !context.experimental_eye_candidate_approved) return false;
    }
    else if (context.mode == 4 || context.mode == 5) { if (!context.actor_anchor_verified) return false; }
    else if(context.mode==0&&context.transition_to_original_approved){if(!context.actor_anchor_verified)return false;}
    else return false;
    const ViewHeader candidate{solved, output.fov};
    const bool full_head=(context.mode==3&&context.full_head_rotation_approved)||context.transition_rotation_approved||
        (context.gravity_rotation_approved&&(context.mode==3||context.mode==4||context.mode==5));
    const bool bank_roll=context.shoulder_bank_roll_approved&&(context.mode==3||context.mode==4||context.mode==5);
    const float roll_limit=std::clamp(context.shoulder_bank_roll_limit,3.0f,18.5f);
    if (!valid(candidate) || std::abs(solved.rotation[0]) > (full_head?90.001f:85.0f) ||
        std::abs(solved.rotation[1]) > 180.001f ||
        (full_head?std::abs(solved.rotation[2])>180.001f:bank_roll?std::abs(solved.rotation[2])>roll_limit:solved.rotation[2]!=0))
        return false;
    std::memcpy(&output.pose, &solved, sizeof(solved));
    return true;
}
}
