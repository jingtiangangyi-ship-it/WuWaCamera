#pragma once
#include "NativeAnchorReader.hpp"
#include "NativeCollisionContract.hpp"

namespace wuwa_native_collision {
class Backend {
    bool faulted_{};
    static bool invoke(uintptr_t base,uintptr_t pawn,const wuwa_collision::Request& q,
                       wuwa_collision_contract::RawHit* hit,bool* returned,int32_t* channel) noexcept {
        using Convert=int32_t(*)(int32_t);
        __try {
            const auto to_trace=reinterpret_cast<Convert>(base+wuwa_client::rva(0x50dc9d0));
            const auto to_channel=reinterpret_cast<Convert>(base+wuwa_client::rva(0x50dc990));
            // Fixed-image enum table: ECC_Camera=4. Trace query indices come from the active profile.
            *channel=to_trace(4);
            if(*channel<0||*channel>=32||to_channel(*channel)!=4)return false;
            std::array<uintptr_t,4> storage{};
            const auto ignored=wuwa_collision_contract::ignored_actors(storage,q);
            const wuwa_collision_contract::Color color{};
            const auto sphere=reinterpret_cast<wuwa_collision_contract::SphereSingle>(base+wuwa_client::rva(wuwa_collision_contract::sphere_rva));
            *returned=sphere(pawn,&q.stock,&q.target,q.radius,*channel,false,&ignored,0,hit,true,&color,&color,0);
            return true;
        } __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
    }
public:
    uintptr_t base{},pawn{},frame_ignore{};
    DWORD owner_thread{};
    bool approved{},profile_verified{};
    uint64_t queries{},hits{},overlaps{},failures{};
    int32_t last_channel{-1};
    const char* reason{"NOT_ARMED"};
#ifdef WUWA_SIDE_FIXTURE
    wuwa_collision::Query fixture_query{};
    void* fixture_context{};
#endif
    static wuwa_collision::Hit query(void* context,const wuwa_collision::Request& q) {
        return static_cast<Backend*>(context)->sample(q);
    }
    wuwa_collision::Hit sample(const wuwa_collision::Request& request) {
        auto q=request;if(!q.ignore_actor)q.ignore_actor=frame_ignore;
#ifdef WUWA_SIDE_FIXTURE
        if(fixture_query)return fixture_query(fixture_context,q);
        reason="FIXTURE_HAS_NO_ENGINE_BACKEND";return {};
#else
        if(!approved||!profile_verified||faulted_||!base||!pawn||q.actor!=pawn) {reason="QUERY_NOT_ARMED_OR_VERIFIED";return {};}
        for(auto actor:{q.water_actor,q.ignore_actor,q.target_actor})if(actor){
            uintptr_t table{};
            if(actor==pawn||!wuwa_anchor::object_pointer(actor)||!wuwa_anchor::copy(actor,&table,sizeof(table))||!wuwa_anchor::object_pointer(table)){
                reason="IGNORED_ACTOR_NO_LONGER_READABLE";++failures;return {};
            }
        }
        DWORD game_thread{};
        // The registration routine copies this engine thread ID into its registered-game-thread field.
        if(!wuwa_anchor::copy(base+wuwa_client::rva(0x992e380),&game_thread,sizeof(game_thread))||!game_thread||
           game_thread!=GetCurrentThreadId()||game_thread!=owner_thread) {
            reason="ENGINE_GAME_THREAD_MISMATCH";++failures;return {};
        }
        struct alignas(16) Guarded {
            std::array<unsigned char,16> before;
            wuwa_collision_contract::RawHit hit;
            std::array<unsigned char,44> after;
        } guarded;
        guarded.before.fill(0xa5);guarded.after.fill(0x5a);guarded.hit.bytes.fill(0xcd);
        bool returned{};++queries;
        if(!invoke(base,pawn,q,&guarded.hit,&returned,&last_channel)||
           !std::all_of(guarded.before.begin(),guarded.before.end(),[](auto c){return c==0xa5;})||
           !std::all_of(guarded.after.begin(),guarded.after.end(),[](auto c){return c==0x5a;})) {
            faulted_=true;reason="ENGINE_QUERY_FAULT_NO_RETRY";++failures;return {};
        }
        const auto hit=wuwa_collision_contract::decode(guarded.hit,returned,q);
        if(!hit.valid){reason="ENGINE_QUERY_RESULT_REJECTED";++failures;return {};}
        hits+=hit.blocking;overlaps+=hit.initial_overlap;reason="ENGINE_QUERY_RESULT_VALID";return hit;
#endif
    }
};
}
