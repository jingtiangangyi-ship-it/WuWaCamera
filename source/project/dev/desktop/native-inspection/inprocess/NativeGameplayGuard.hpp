#pragma once
#include "NativeAnchorReader.hpp"

namespace wuwa_gameplay {
struct State {
    uintptr_t manager{},target{},pending{};
    uintptr_t pawn_vtable{},pawn_class{},target_vtable{},target_class{};
    uint32_t cursor_flags{};
    uint8_t ignore_move{},ignore_look{};
    bool readable{},allowed{},camera_input_active{},cursor_visible{};
    const char* reason{"NOT_READ"};
};
// Accept only the exact native accessor layout. Unknown overrides fail closed.
inline State read(const wuwa_anchor::Snapshot& anchor,uintptr_t base,bool profile_verified,
                  wuwa_anchor::Reader reader=&wuwa_anchor::copy,bool observed_camera_profile=false,uintptr_t preview_owner=0,bool stunt_view=false) {
    State out;
    if (!profile_verified || !anchor.actor_readable) { out.reason="PROFILE_OR_ACTOR_UNVERIFIED"; return out; }
    uintptr_t vtable{},target_fn{},move_fn{},look_fn{};
    using wuwa_anchor::field;
    using wuwa_client::rva;
    if (!field(reader,anchor.controller,0,vtable) || !field(reader,vtable,0x7b8,target_fn) ||
        !field(reader,vtable,0x840,move_fn) || !field(reader,vtable,0x858,look_fn)) {
        out.reason="GUARD_ACCESSOR_READ_FAILED"; return out;
    }
    if (target_fn!=base+rva(0x544e190) || move_fn!=base+rva(0x5060590) || look_fn!=base+rva(0x5060530)) {
        out.reason="CONTROLLER_GUARD_OVERRIDE_UNSUPPORTED"; return out;
    }
    if (!field(reader,anchor.controller,0x500,out.cursor_flags) ||
        !field(reader,anchor.controller,0x32d,out.ignore_move) ||
        !field(reader,anchor.controller,0x32e,out.ignore_look) ||
        !field(reader,anchor.controller,0x360,out.manager)) { out.reason="CONTROLLER_GUARD_READ_FAILED"; return out; }
    out.cursor_visible=(out.cursor_flags&1)!=0;
    if (!out.manager) { out.reason="NO_CAMERA_MANAGER"; return out; }
    const bool update38=wuwa_client::update38();
    if (!field(reader,out.manager,wuwa_client::update40()?0x1900:update38?0x18e0:0x1880,out.target) ||
        !field(reader,out.manager,wuwa_client::update40()?0x23f0:update38?0x23c0:0x2330,out.pending)) {
        out.reason="VIEW_TARGET_READ_FAILED"; return out;
    }
    out.readable=true;
    const bool preview=preview_owner&&preview_owner==anchor.controller&&out.ignore_look==1;
    if (!stunt_view&&(out.ignore_move || (out.ignore_look&&!preview))) out.reason="INPUT_IGNORED";
    else if (out.pending) out.reason="CAMERA_TRANSITION";
    else if (observed_camera_profile) {
        if (!out.target) { out.reason="NO_VIEW_TARGET"; return out; }
        if (!field(reader,anchor.pawn,0,out.pawn_vtable) || !field(reader,anchor.pawn,0x10,out.pawn_class) ||
            !field(reader,out.target,0,out.target_vtable) || !field(reader,out.target,0x10,out.target_class)) {
            out.reason="TARGET_IDENTITY_READ_FAILED"; return out;
        }
        if (!wuwa_anchor::object_pointer(out.pawn_class) || !wuwa_anchor::object_pointer(out.target_class))
            out.reason="OBJECT_CLASS_IDENTITY_INVALID";
        else if (out.pawn_vtable!=base+rva(0x76856e0)) out.reason="UNSUPPORTED_NATIVE_PAWN_TYPE";
        else if (out.target!=anchor.pawn && out.target_vtable!=base+rva(0x840af60)) out.reason="UNSUPPORTED_NATIVE_CAMERA_TARGET";
        else { out.allowed=true; out.reason="OBSERVED_CHARACTER_CAMERA_INPUT_ACTIVE"; }
    }
    else if (out.target!=anchor.pawn) out.reason="NON_PAWN_VIEW_TARGET";
    else { out.allowed=true; out.reason="PAWN_VIEW_INPUT_ACTIVE"; }
    out.camera_input_active=out.allowed&&!preview&&!stunt_view;
    if(out.allowed&&preview)out.reason="PANEL_CAMERA_PREVIEW";
    // Cursor visibility also occurs in the verified character-camera path; it is
    // diagnostic state, not an independent menu or dialogue ownership signal.
    if(out.allowed&&out.cursor_visible)out.reason=observed_camera_profile?
        "OBSERVED_CHARACTER_CAMERA_CURSOR_VISIBLE":"PAWN_VIEW_CURSOR_VISIBLE";
    return out;
}
// Preserve the original gameplay owner only for the verified 4.0 two-camera blend.
// The caller must verify the live stunt, pawn, form and first-person generation.
inline bool mecha_blend(const State& current,const State& gameplay,uintptr_t base,wuwa_anchor::Reader reader){
    if(!current.readable||!gameplay.allowed||current.manager!=gameplay.manager||!gameplay.target||
       current.cursor_visible||gameplay.pending||gameplay.target_vtable!=base+wuwa_client::rva(0x840af60))return false;
    const bool entering=current.target==gameplay.target&&current.pending&&current.pending!=gameplay.target;
    const bool other=current.target&&current.target!=gameplay.target&&(!current.pending||current.pending==gameplay.target);
    if(!entering&&!other)return false;
    const auto alternative=entering?current.pending:current.target;
    uintptr_t table{},type{},regular{},regular_class{};
    return wuwa_anchor::field(reader,alternative,0,table)&&table==base+wuwa_client::from_cn(0x8aed8e0)&&
        wuwa_anchor::field(reader,alternative,0x10,type)&&wuwa_anchor::object_pointer(type)&&
        wuwa_anchor::field(reader,gameplay.target,0,regular)&&regular==gameplay.target_vtable&&
        wuwa_anchor::field(reader,gameplay.target,0x10,regular_class)&&regular_class==gameplay.target_class;
}
inline bool same_identity(const State& a,const State& b) {
    return a.manager==b.manager && a.target==b.target && a.pawn_vtable==b.pawn_vtable &&
        a.pawn_class==b.pawn_class && a.target_vtable==b.target_vtable && a.target_class==b.target_class;
}
}
