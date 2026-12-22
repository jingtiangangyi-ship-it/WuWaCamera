#pragma once
#include "NativeViewpoint.hpp"
#include <array>
#include <algorithm>

namespace wuwa_projection {
enum class Role { blocked,begin_main,scene,supporting,cached_query };
using Stack=std::array<uintptr_t,12>;
inline bool has(const Stack& stack,uintptr_t rva) { return std::find(stack.begin(),stack.end(),rva)!=stack.end(); }
inline Role classify(uintptr_t site,int32_t pass,int32_t index,const Stack& stack) {
    if (index!=0) return Role::blocked;
    using wuwa_client::rva;
    if (site==rva(wuwa_native::scene_return_rva) && pass==0 && has(stack,rva(0x513610b))) return Role::scene;
    if (site!=rva(wuwa_native::projection_return_rva)) return Role::blocked;
    if (pass==0 && has(stack,rva(0x5278767)) && has(stack,rva(0x513610b))) return Role::begin_main;
    if (pass==1 && has(stack,rva(0xc657e9)) && has(stack,rva(0xcff644)) && has(stack,rva(0x52784a7)) && has(stack,rva(0x513610b))) return Role::supporting;
    if (pass==0 && has(stack,rva(0x50fdf9a))) return Role::cached_query;
    return Role::blocked;
}
}
