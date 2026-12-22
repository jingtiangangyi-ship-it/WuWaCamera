#pragma once
#include "NativeViewpoint.hpp"
#include <Windows.h>
#include <array>
#include <limits>

namespace wuwa_anchor {
struct Snapshot {
    uintptr_t controller{}, pawn{}, root{};
    std::array<float,3> pivot{}, eye_candidate{};
    float base_eye_height{};
    bool actor_readable{}, base_eye_readable{};
    const char* status{"NOT_READ"};
};
using Reader = bool(*)(uintptr_t, void*, size_t);
inline bool copy_range(uintptr_t address, void* output, size_t count) noexcept {
    if (!count || count>65536 || address<0x10000 || address>(std::numeric_limits<uintptr_t>::max)()-count) return false;
    struct CachedRegion { uintptr_t begin{}, end{}; };
    struct RegionCache {
        uint64_t tick{};
        size_t next{};
        std::array<CachedRegion,16> entries{};
    };
    thread_local RegionCache cache{};
    const auto now=GetTickCount64();
    if (now!=cache.tick) {
        if (now<cache.tick || now-cache.tick>=16) {
            cache.entries.fill({});
            cache.next=0;
            cache.tick=now;
        }
    }
    const uintptr_t end=address+count;
    size_t hit=cache.entries.size();
    for (size_t i=0;i<cache.entries.size();++i) {
        if (address>=cache.entries[i].begin && end<=cache.entries[i].end) { hit=i; break; }
    }
    if (hit==cache.entries.size()) {
        MEMORY_BASIC_INFORMATION page{};
        if (!VirtualQuery(reinterpret_cast<const void*>(address),&page,sizeof(page)) ||
            page.State!=MEM_COMMIT || (page.Protect&PAGE_GUARD)) return false;
        const auto protection=page.Protect&0xff;
        if (protection!=PAGE_READONLY && protection!=PAGE_READWRITE && protection!=PAGE_WRITECOPY &&
            protection!=PAGE_EXECUTE_READ && protection!=PAGE_EXECUTE_READWRITE && protection!=PAGE_EXECUTE_WRITECOPY) return false;
        const auto base=reinterpret_cast<uintptr_t>(page.BaseAddress);
        const auto offset=address-base;
        if (offset>=page.RegionSize || count>page.RegionSize-offset) return false;
        hit=cache.next;
        cache.entries[hit]={base,base+page.RegionSize};
        cache.next=(cache.next+1)%cache.entries.size();
    }
    __try { std::memcpy(output, reinterpret_cast<const void*>(address), count); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { cache.entries[hit]={}; return false; }
}
inline bool copy(uintptr_t address, void* output, size_t count) noexcept {
    return count<=32 && copy_range(address,output,count);
}
inline bool object_pointer(uintptr_t value) {
    return value >= 0x10000 && value <= 0x00007fffffff0000ULL && value % 8 == 0;
}
template<class T> bool field(Reader read, uintptr_t object, size_t offset, T& output) {
    return object_pointer(object) && offset <= (std::numeric_limits<uintptr_t>::max)()-object &&
           read(object+offset, &output, sizeof(output));
}
inline bool vector_valid(const std::array<float,3>& value) {
    for (const auto component : value)
        if (!std::isfinite(component) || std::abs(component) > 1.0e8f) return false;
    return true;
}
// Offsets come from this client's registered native wrappers, not a generic SDK.
inline Snapshot read(uintptr_t player, bool code_verified, Reader reader = &copy) {
    Snapshot out;
    if (!code_verified) { out.status="PROFILE_NOT_VERIFIED"; return out; }
    uintptr_t back_player{}, back_controller{}, final_controller{}, final_pawn{}, final_root{};
    if (!field(reader,player,0x38,out.controller)) { out.status="PLAYER_READ_FAILED"; return out; }
    if (!out.controller) { out.status="NO_CONTROLLER"; return out; }
    if (!field(reader,out.controller,0x338,back_player) || back_player != player) {
        out.status="PLAYER_CONTROLLER_LINK_MISMATCH"; return out;
    }
    if (!field(reader,out.controller,0x2e8,out.pawn)) { out.status="PAWN_READ_FAILED"; return out; }
    if (!out.pawn) { out.status="NO_PAWN"; return out; }
    if (!field(reader,out.pawn,0x2e8,back_controller) || back_controller != out.controller) {
        out.status="PAWN_CONTROLLER_LINK_MISMATCH"; return out;
    }
    if (!field(reader,out.pawn,0x1a0,out.root) || !out.root ||
        !field(reader,out.root,0x1f0,out.pivot) || !vector_valid(out.pivot)) {
        out.status="ROOT_POSITION_INVALID"; return out;
    }
    if (!field(reader,player,0x38,final_controller) || final_controller != out.controller ||
        !field(reader,out.controller,0x2e8,final_pawn) || final_pawn != out.pawn ||
        !field(reader,out.pawn,0x1a0,final_root) || final_root != out.root ||
        !field(reader,out.controller,0x338,back_player) || back_player!=player ||
        !field(reader,out.pawn,0x2e8,back_controller) || back_controller!=out.controller) {
        out.status="ANCHOR_CHANGED_DURING_READ"; return out;
    }
    out.actor_readable=true;
    out.base_eye_readable=field(reader,out.pawn,0x2bc,out.base_eye_height) &&
        std::isfinite(out.base_eye_height) && out.base_eye_height > 0 && out.base_eye_height <= 300;
    if (out.base_eye_readable) {
        out.eye_candidate=out.pivot;
        out.eye_candidate[2]+=out.base_eye_height;
    }
    out.status=out.base_eye_readable ? "ACTOR_AND_BASE_EYE_CANDIDATE" : "ACTOR_ONLY";
    return out;
}
}
