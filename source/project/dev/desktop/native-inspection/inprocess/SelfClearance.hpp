#pragma once
#include "CameraCollision.hpp"
#include <cstring>
#include <optional>

namespace wuwa_self {
using Vec=wuwa_collision::Vec;
inline Vec add(Vec a,const Vec& b){for(size_t i=0;i<3;++i)a[i]+=b[i];return a;}
inline Vec sub(Vec a,const Vec& b){for(size_t i=0;i<3;++i)a[i]-=b[i];return a;}
inline Vec mul(Vec a,float s){for(auto& v:a)v*=s;return a;}
inline float dot(const Vec& a,const Vec& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
inline float length(const Vec& a){return std::sqrt(dot(a,a));}
struct Capsule {Vec a{},b{};float radius{};const char* label{"UNKNOWN"};};
struct Geometry {
    std::array<Capsule,48> parts{};
    size_t count{},hair_parts{};
    uintptr_t actor{},mesh{},asset{};
    bool valid{},hair_truncated{},head_masked{};
#ifdef WUWA_DEVELOPER
    bool separate_hair_mask{},hair_masked{};
#endif
    bool chest_rotation_valid{};
    std::array<float,4> chest_rotation{0,0,0,1};
    float head_radius_limit{40};
};
struct View {Vec position{};float pitch{},yaw{},fov{75},aspect{16.0f/9.0f};bool swim_head_guard{};float roll{};bool full_rotation{};bool compact_world{};bool physical_only{};
    std::optional<Vec> masked_live_eye;
    Vec gravity_up{0,0,1};
    float neck_margin{};
    float ground_cut_weight{};
};
struct Contact {float depth{};Vec normal{};const char* label{"NONE"};};
struct Basis {Vec forward{},right{},up{},flat_forward{};};
inline Basis basis(const View& v){
    constexpr float degrees=0.017453292519943295f;
    const float p=v.pitch*degrees,y=v.yaw*degrees;
    Basis out{{std::cos(p)*std::cos(y),std::cos(p)*std::sin(y),std::sin(p)},
        {-std::sin(y),std::cos(y),0},{-std::sin(p)*std::cos(y),-std::sin(p)*std::sin(y),std::cos(p)},
        {std::cos(y),std::sin(y),0}};
    if(v.full_rotation){
        const float r=v.roll*degrees;const auto right=out.right,up=out.up;
        out.right=add(mul(right,std::cos(r)),mul(up,-std::sin(r)));
        out.up=add(mul(right,std::sin(r)),mul(up,std::cos(r)));
    }
    if(v.gravity_up!=Vec{0,0,1}){
        const auto flat=sub(out.forward,mul(v.gravity_up,dot(out.forward,v.gravity_up)));
        const float size=length(flat);
        if(size>0.001f)out.flat_forward=mul(flat,1/size);
        else out.flat_forward=mul(out.up,dot(out.forward,v.gravity_up)>0?-1.0f:1.0f);
    }
    return out;
}
inline bool valid(const View& v,const Geometry& g){
    if(!g.valid||!g.actor||!g.mesh||!g.asset||!g.count||g.count>g.parts.size()||!wuwa_collision::finite(v.position)||
       !std::isfinite(v.pitch)||std::abs(v.pitch)>(v.full_rotation?90.01f:85.01f)||!std::isfinite(v.yaw)||
       !std::isfinite(v.roll)||std::abs(v.roll)>180.01f||(!v.full_rotation&&v.roll!=0)||
       !std::isfinite(v.fov)||v.fov<10||v.fov>140||!std::isfinite(v.aspect)||v.aspect<0.5f||v.aspect>4)return false;
    for(size_t i=0;i<g.count;++i){const auto& c=g.parts[i];
        const float limit=std::strcmp(c.label,"HEAD")==0?g.head_radius_limit:40.0f;
        if(!wuwa_collision::finite(c.a)||!wuwa_collision::finite(c.b)||!std::isfinite(c.radius)||c.radius<=0||c.radius>limit)return false;}
    return true;
}
inline Vec nearest(const Capsule& c,const Vec& p){
    const auto axis=sub(c.b,c.a);const float size=dot(axis,axis);
    return add(c.a,mul(axis,size>1e-8f?std::clamp(dot(sub(p,c.a),axis)/size,0.0f,1.0f):0));
}
inline Contact contact(const View& v,const Geometry& g){
    const auto axes=basis(v);Contact out;
    auto probe=[&](const Vec& point,float radius){
        for(size_t i=0;i<g.count;++i){const auto& c=g.parts[i];const auto offset=sub(point,nearest(c,point));
            const float size=length(offset),depth=c.radius+radius-size;
            if(depth>out.depth){out={depth,size>1e-5f?mul(offset,1/size):axes.flat_forward,c.label};}
        }
    };
    probe(v.position,2.0f);
    // This is an explicit safety envelope, not a claimed read of the client's near-clip distance.
    constexpr float degrees=0.017453292519943295f;
    for(float depth:{3.0f,6.0f}){
        const float half_width=depth*std::tan(v.fov*degrees*0.5f),half_height=half_width/v.aspect;
        const float radius=1.25f+0.5f*std::sqrt(half_width*half_width+half_height*half_height);
        const auto center=add(v.position,mul(axes.forward,depth));
        for(float x:{-1.0f,0.0f,1.0f})for(float y:{-1.0f,0.0f,1.0f})
            probe(add(add(center,mul(axes.right,x*half_width)),mul(axes.up,y*half_height)),radius);
    }
    return out;
}
enum class Status {clear,avoided,stock_invalid,stock_no_room};
struct Result {View view;Status status{Status::stock_invalid};bool custom{};float moved{};const char* part{"NONE"};};
class Solver {
    uintptr_t actor_{},mesh_{},asset_{};
    uint64_t generation_{},last_tick_{},last_obstructed_{};
    Vec local_offset_{};
    Vec last_step_{};
    bool ready_{};
    static std::optional<View> project(View candidate,const Vec& origin,const Geometry& geometry,const char*& part){
        auto offset=sub(candidate.position,origin);
        if(length(offset)>24||std::abs(offset[2])>8)return std::nullopt;
        for(unsigned iteration=0;iteration<16;++iteration){
            const auto hit=contact(candidate,geometry);
            if(hit.depth<=0.01f)return candidate;
            part=hit.label;candidate.position=add(candidate.position,mul(hit.normal,hit.depth+0.25f));
            offset=sub(candidate.position,origin);offset[2]=std::clamp(offset[2],-8.0f,8.0f);
            candidate.position=add(origin,offset);
            if(length(offset)>24)return std::nullopt;
        }
        return contact(candidate,geometry).depth<=0.01f?std::optional<View>{candidate}:std::nullopt;
    }
public:
    uint64_t held_frames{},released_frames{},correction_reversals{};
    float last_correction_step{},max_correction_step{};
    void reset(){ready_=false;local_offset_={};last_step_={};last_obstructed_=0;}
    Result solve(View nominal,const Geometry& geometry,uint64_t generation,uint64_t now){
        Result out{nominal};
        if(!valid(nominal,geometry)){reset();return out;}
        const auto axes=basis(nominal);
        const bool changed=!ready_||actor_!=geometry.actor||mesh_!=geometry.mesh||asset_!=geometry.asset||generation_!=generation||
            now<last_tick_||now-last_tick_>250;
        if(changed){local_offset_={};last_step_={};last_obstructed_=now;}
        const auto previous_local=local_offset_;
        const auto start=nominal.position;
        const auto nominal_view=nominal;
        auto shifted=[&](const Vec& local){auto view=nominal_view;
            view.position=add(start,add(add(mul(axes.flat_forward,local[0]),mul(axes.right,local[1])),Vec{0,0,local[2]}));return view;};
        if(contact(nominal_view,geometry).depth>0.01f)last_obstructed_=now;
        nominal=shifted(local_offset_);
        if(!changed && contact(nominal,geometry).depth<=0.01f){
            // Do not relax into a persistent sleeve/head constraint on every frame.
            if(now-last_obstructed_>=250){
                const auto released=mul(local_offset_,std::exp(-static_cast<float>(now-last_tick_)/180.0f));
                const auto candidate=shifted(released);
                if(contact(candidate,geometry).depth<=0.01f){nominal=candidate;++released_frames;}
                else{last_obstructed_=now;++held_frames;}
            }else ++held_frames;
        }
        auto solved=project(nominal,start,geometry,out.part);
        if(!solved){
            // Opposing head/arm constraints need a lateral escape instead of oscillating on one axis.
            const std::array<Vec,5> seeds{mul(axes.right,6),mul(axes.right,-6),mul(axes.flat_forward,6),Vec{0,0,4},Vec{0,0,-4}};
            for(const auto& seed:seeds){auto candidate=nominal;candidate.position=add(candidate.position,seed);
                const auto escaped=project(candidate,start,geometry,out.part);
                if(escaped&&(!solved||length(sub(escaped->position,nominal.position))<length(sub(solved->position,nominal.position))))solved=escaped;
            }
        }
        if(!solved){reset();out.status=Status::stock_no_room;return out;}
        nominal=*solved;
        const auto offset=sub(nominal.position,start);
        local_offset_={dot(offset,axes.flat_forward),dot(offset,axes.right),offset[2]};
        const auto step=sub(local_offset_,previous_local);
        last_correction_step=changed?0:length(step);
        max_correction_step=std::max(max_correction_step,last_correction_step);
        if(!changed && dot(step,last_step_)<-0.01f)++correction_reversals;
        last_step_=step;
        actor_=geometry.actor;mesh_=geometry.mesh;asset_=geometry.asset;generation_=generation;last_tick_=now;ready_=true;
        out.view=nominal;out.moved=length(offset);out.custom=true;out.status=out.moved>0.01f?Status::avoided:Status::clear;return out;
    }
};
}
