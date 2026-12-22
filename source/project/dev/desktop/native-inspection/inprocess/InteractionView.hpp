#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <mutex>
namespace wuwa_interaction_view {
// Exported DLL ABI contract for WuWaCamera_InteractionViewV3(session, pawn, side, options, pose):
//   - session: non-zero caller session generation (changing session resets smoothing & confirmation)
//   - pawn:    non-zero target pawn pointer/id (must match active render witness pawn)
//   - side:    1 or 2 (valid active side slot); 0 (or invalid/nullptr pose) explicitly releases view
//   - options: bitmask flags (combine with bitwise OR):
//       kFlagHeadFollow  (1): add clamped stock look offset (yaw [-80, 80], pitch [-60, 60] deg)
//       kFlagComfort     (2): gentler smoothing (34 ms vs 10 ms) and 0.55x pitch scaling
//       kFlagRenderSpace (4): required by AddonMain export; pose[0..2] relative to mesh origin (cm)
//   - pose[5]: [dx, dy, dz (cm, world axes relative to mesh origin), pitch (deg), yaw (deg)]
//   - return:  active side slot (1 or 2) if confirmed within kConfirmWindowMs, else 0.
//
// Extended export WuWaCamera_InteractionViewV4(session, pawn, side, options, pose7):
//   - pose7[7]: [dx, dy, dz, pitch, yaw, roll (deg), hfov (deg, 0 = keep game FOV)]
//   - extra option flags:
//       kFlagCut          (8): snap immediately on this frame (clears after compose)
//       kFlagDirect      (16): bypass internal 10 ms/34 ms filter (caller already smoothed)
//       kFlagWideDistance(32): widen distance guard to kMaxWideDistanceCm (2500 cm) for telephoto shots
constexpr uint64_t kStaleTimeoutMs = 120;
constexpr uint64_t kConfirmWindowMs = 90;
constexpr float kMaxDistanceCm = 750.f;
constexpr float kMaxWideDistanceCm = 2500.f;
constexpr float kMaxInstantOffsetCm = 2.f;
constexpr float kFastTauMs = 10.f;
constexpr float kComfortTauMs = 34.f;
constexpr int kChoiceNone = 0;
constexpr int kChoiceMin = 1;
constexpr int kChoiceMax = 2;
constexpr int kFlagHeadFollow = 1;
constexpr int kFlagComfort = 2;
constexpr int kFlagRenderSpace = 4;
constexpr int kFlagCut = 8;
constexpr int kFlagDirect = 16;
constexpr int kFlagWideDistance = 32;

struct Director {
    std::mutex mutex;
    uint64_t session{},pawn{},tick{},last{},applied{};
    uint64_t composed_session{},composed_pawn{};
    int side{},options{};
    float target[5]{},pose[5]{},originPitch{},originYaw{};
    float targetRoll{},targetFov{},poseRoll{},poseFov{};
    bool pendingCut{},v4Active{};
    void clear_locked(){
        side=kChoiceNone;
        options=0;
        last=applied=0;
        composed_session=composed_pawn=0;
        targetRoll=targetFov=poseRoll=poseFov=0.f;
        pendingCut=v4Active=false;
    }
    void clear(){
        std::lock_guard lock(mutex);
        clear_locked();
    }
    int submit(uint64_t generation,uint64_t owner,int choice,int flags,const float* data,uint64_t now){
        std::lock_guard lock(mutex);
        if(!generation||!owner||choice<kChoiceMin||choice>kChoiceMax||!data||
           !std::all_of(data,data+5,[](float v){return std::isfinite(v);})){
            clear_locked();
            return 0;
        }
        if(session!=generation||pawn!=owner||side!=choice||now<tick||now-tick>kStaleTimeoutMs){
            last=applied=0;
            composed_session=composed_pawn=0;
        }
        session=generation;pawn=owner;tick=now;side=choice;options=flags;
        std::copy_n(data,5,target);
        targetRoll=targetFov=poseRoll=poseFov=0.f;
        pendingCut=v4Active=false;
        return applied&&now>=applied&&now-applied<kConfirmWindowMs?side:0;
    }
    int submit_v4(uint64_t generation,uint64_t owner,int choice,int flags,const float* data7,uint64_t now){
        std::lock_guard lock(mutex);
        if(!generation||!owner||choice<kChoiceMin||choice>kChoiceMax||!data7||
           !std::all_of(data7,data7+7,[](float v){return std::isfinite(v);})||
           (data7[6]!=0.f&&(data7[6]<5.f||data7[6]>150.f))){
            clear_locked();
            return 0;
        }
        if(session!=generation||pawn!=owner||side!=choice||now<tick||now-tick>kStaleTimeoutMs){
            last=applied=0;
            composed_session=composed_pawn=0;
            pendingCut=true;
        }
        if(flags&kFlagCut)pendingCut=true;
        session=generation;pawn=owner;tick=now;side=choice;options=flags;
        std::copy_n(data7,5,target);
        targetRoll=std::clamp(std::remainder(data7[5],360.f),-180.f,180.f);
        targetFov=data7[6];
        v4Active=true;
        return applied&&now>=applied&&now-applied<kConfirmWindowMs?side:0;
    }
    template<class Pose,class Root>
    int compose(Pose& out,const Pose& stock,const Root& root,uint64_t owner,uint64_t now,float* out_fov=nullptr){
        std::lock_guard lock(mutex);
        if(!side||pawn!=owner||now<tick||now-tick>kStaleTimeoutMs)return 0;
        float distance=0;
        for(int i=0;i<3;++i){
            const float d=target[i]-root[i];distance+=d*d;
        }
        const float maxDist=(options&kFlagWideDistance)?kMaxWideDistanceCm:kMaxDistanceCm;
        if(!(distance<maxDist*maxDist))return 0;
        const bool cut=pendingCut||!last||now<last||now-last>kStaleTimeoutMs;
        pendingCut=false;
        if(cut){
            originPitch=stock.rotation[0];originYaw=stock.rotation[1];
            std::copy_n(target,5,pose);
            poseRoll=targetRoll;
            poseFov=targetFov;
        }
        const bool direct=(options&kFlagDirect)!=0;
        const bool comfort=(options&kFlagComfort)!=0;
        const float blend=(cut||direct)?1.f:1.f-std::exp(-float(now-last)/(comfort?kComfortTauMs:kFastTauMs));
        for(int i=0;i<3;++i){
            pose[i]+=(target[i]-pose[i])*blend;
            out.location[i]=direct?pose[i]:pose[i]+std::clamp(target[i]-pose[i],-kMaxInstantOffsetCm,kMaxInstantOffsetCm);
        }
        pose[3]+=(target[3]-pose[3])*blend;
        pose[4]+=std::remainder(target[4]-pose[4],360.f)*blend;
        poseRoll+=std::remainder(targetRoll-poseRoll,360.f)*blend;
        if(targetFov>0.f)
            poseFov=(cut||direct||poseFov<=0.f)?targetFov:poseFov+(targetFov-poseFov)*blend;
        else
            poseFov=0.f;
        const float turn=(options&kFlagHeadFollow)?std::clamp(std::remainder(stock.rotation[1]-originYaw,360.f),-80.f,80.f):0.f;
        const float tilt=(options&kFlagHeadFollow)?std::clamp(stock.rotation[0]-originPitch,-60.f,60.f):0.f;
        out.rotation[0]=std::clamp((comfort?.55f:1.f)*pose[3]+tilt,v4Active?-89.f:-82.f,v4Active?89.f:82.f);
        out.rotation[1]=std::remainder(pose[4]+turn,360.f);
        out.rotation[2]=v4Active?poseRoll:0.f;
        if(out_fov)*out_fov=v4Active?poseFov:0.f;
        last=now;
        composed_session=session;
        composed_pawn=pawn;
        return (options&kFlagRenderSpace)?2:1;
    }
    void confirm(uint64_t now,uint64_t expected_pawn=0,uint64_t expected_session=0){
        std::lock_guard lock(mutex);
        if(last==now&&composed_session==session&&composed_pawn==pawn&&
           (!expected_pawn||pawn==expected_pawn)&&
           (!expected_session||session==expected_session))
            applied=now;
    }
};
inline Director director;
}
