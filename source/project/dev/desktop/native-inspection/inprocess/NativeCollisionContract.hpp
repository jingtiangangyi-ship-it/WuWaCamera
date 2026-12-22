#pragma once
#include "CameraCollision.hpp"
#include <cstddef>
#include <cstring>

namespace wuwa_collision_contract {
// Fixed-image evidence: metadata 0x966e58 / 0x57db002; accessor 0x50f6050.
struct RawHit {std::array<unsigned char,0x94> bytes{};};
static_assert(sizeof(RawHit)==0x94 && alignof(RawHit)==1);
struct Actors {uintptr_t* data{};int32_t count{},capacity{};};
static_assert(sizeof(Actors)==16 && offsetof(Actors,count)==8);
inline Actors ignored_actors(std::array<uintptr_t,2>& storage,uintptr_t pawn,uintptr_t water){
    storage={pawn,water};const int count=water?2:1;return {storage.data(),count,count};
}
inline Actors ignored_actors(std::array<uintptr_t,4>& storage,const wuwa_collision::Request& q){
    int count{};for(uintptr_t actor:{static_cast<uintptr_t>(q.actor),q.water_actor,q.ignore_actor,q.target_actor}){
        if(actor&&std::find(storage.begin(),storage.begin()+count,actor)==storage.begin()+count)storage[static_cast<size_t>(count++)]=actor;
    }
    return {storage.data(),count,count};
}
struct Color {float r{},g{},b{},a{};};
// A declaration for ABI fixtures only. No address is resolved or called here.
using SphereSingle = bool(*)(uintptr_t,const wuwa_collision::Vec*,const wuwa_collision::Vec*,float,
    int32_t,bool,const Actors*,int32_t,RawHit*,bool,const Color*,const Color*,float);
inline constexpr uintptr_t sphere_rva=0x523b4c0;
template<class T>inline T load(const RawHit& raw,size_t offset) {
    T out{};std::memcpy(&out,raw.bytes.data()+offset,sizeof(T));return out;
}
inline wuwa_collision::Hit decode(const RawHit& raw,bool returned,const wuwa_collision::Request& q) {
    const auto flags=raw.bytes[0];
    const bool blocking=(flags&1)!=0,overlap=(flags&2)!=0;
    const float time=load<float>(raw,8);
    const auto start=load<wuwa_collision::Vec>(raw,0x40),end=load<wuwa_collision::Vec>(raw,0x4c);
    const bool valid=blocking==returned && std::isfinite(time) && time>=0 && time<=1 &&
        wuwa_collision::finite(start) && wuwa_collision::finite(end) &&
        wuwa_collision::distance(start,q.stock)<=0.01f && wuwa_collision::distance(end,q.target)<=0.01f &&
        (blocking||time==1);
    return {valid,blocking,overlap,time};
}
struct Permit {
    bool fixed_image_verified{},game_thread_verified{},world_verified{},camera_channel_verified{},approved{};
    bool allows_query() const {
        return fixed_image_verified && game_thread_verified && world_verified && camera_channel_verified && approved;
    }
};
}
