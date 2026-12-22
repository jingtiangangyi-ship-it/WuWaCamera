#pragma once
#include "SelfClearance.hpp"
#include <cstring>

namespace wuwa_eye_clearance {
inline float effective_radius(const wuwa_self::Capsule& part,const wuwa_self::Vec& point,bool head_masked){
    if(!head_masked||!part.label)return part.radius;
    if(std::strcmp(part.label,"NECK_CHEST")==0){
        // NECK_CHEST spans Spine2 (chest, full radius) to Neck (narrower). Taper only the neck end
        // when the head is masked so retracted eye presets are not pushed back out of the head.
        const auto axis=wuwa_self::sub(part.b,part.a);
        const float size=wuwa_self::dot(axis,axis);
        const float t=size>1e-8f?std::clamp(wuwa_self::dot(wuwa_self::sub(point,part.a),axis)/size,0.0f,1.0f):0.0f;
        return part.radius*(1.0f-0.5f*t);
    }
    // Unmasked first-person uses oversized 9/8/7/5 cm limb capsules. When the head is masked and
    // the camera sits near the real head/eye center, scale clavicle/arm capsules to realistic body
    // proportions so swap-in poses and shrugs do not trigger a 250 ms joint hold + backward release.
    if(std::strcmp(part.label,"SHOULDER")==0)return part.radius*0.55f;
    if(std::strcmp(part.label,"UPPER_ARM")==0||std::strcmp(part.label,"FOREARM")==0||std::strcmp(part.label,"HAND")==0)
        return part.radius*0.60f;
    return part.radius;
}
inline wuwa_self::Contact capsule_contact(const wuwa_self::View& view,const wuwa_self::Capsule& part,bool head_masked=false){
    const auto offset=wuwa_self::sub(view.position,wuwa_self::nearest(part,view.position));
    const float radius=effective_radius(part,view.position,head_masked);
    const float distance=wuwa_self::length(offset),depth=radius+2.0f-distance;
    return {depth,distance>1e-5f?wuwa_self::mul(offset,1/distance):wuwa_self::Vec{0,0,1},part.label};
}
#ifdef WUWA_DEVELOPER
inline wuwa_self::Contact hair_contact(const wuwa_self::View& view,const wuwa_self::Geometry& geometry){
    wuwa_self::Contact result;
    for(size_t i=0;i<geometry.count;++i)if(std::strcmp(geometry.parts[i].label,"HAIR")==0){
        const auto hit=capsule_contact(view,geometry.parts[i]);if(hit.depth>result.depth)result=hit;
    }
    return result;
}
#endif
// Test physical camera containment, independent of the direction being viewed.
// The old frustum envelope also reacted to body surfaces deliberately visible when looking down.
inline wuwa_self::Contact physical_contact(const wuwa_self::View& view,const wuwa_self::Geometry& geometry,bool at_wall=false){
    wuwa_self::Contact result;
    for(size_t i=0;i<geometry.count;++i){
        const auto& part=geometry.parts[i];
        if(geometry.head_masked&&std::strcmp(part.label,"HEAD")==0)continue;
        bool hair_masked=geometry.head_masked;
#ifdef WUWA_DEVELOPER
        // Deliberately showing hair keeps the masked-head camera policy; coarse hair
        // capsules describe occlusion, not a solid surface that should push this preview.
        if(geometry.separate_hair_mask)hair_masked=geometry.head_masked||geometry.hair_masked;
#endif
        const bool hair=std::strcmp(part.label,"HAIR")==0;
        if(hair_masked&&hair)continue;
        auto hit=capsule_contact(view,part,geometry.head_masked);
        // A hair bone is a strand guide, not a solid tube between the head and
        // a wall. Keep the 2 cm eye clearance from the guide in a tight space.
        if(at_wall&&hair)hit.depth-=part.radius;
        if(hit.depth>result.depth)result=hit;
    }
    return result;
}
// The collar is tied to Neck, but the cut above it is skinned to Head and
// Neck. Project both ends along the current pose, including roll and lean.
inline wuwa_self::Contact neck_rim(const wuwa_self::View& view,const wuwa_self::Basis& axes,
                                   const wuwa_self::Capsule& neck,const wuwa_self::Vec& head,float width,bool prefer_level=false,
                                   float approach_cm=0){
    using namespace wuwa_self;
    const auto axis=sub(head,neck.b);
    const float size=length(axis);
    if(size<0.1f)return {};
    const auto normal=mul(axis,1.0f/size);
    const auto center=sub(neck.b,view.position);
    const float radius=neck.radius*0.60f;
    // The cut reaches 5.51 cm from Head on a 9.2 cm neck, versus 3.37 cm
    // on a 6.35 cm neck. Bound the rotating cap, not the entire hidden head.
    const float cap_radius=std::min(0.625f*size,0.75f*neck.radius);
    // Keep the established collar framing for smaller rigs and the fixed
    // climb/air eye. Blend in with ground framing, never with horizontal turn.
    const float reach=std::clamp((cap_radius-radius)/(neck.radius*0.1f),0.f,1.f);
    const float cap_weight=reach*(view.swim_head_guard?1.f:
        view.ground_cut_weight*std::clamp(-dot(axes.forward,view.gravity_up)/0.55f,0.f,1.f));
    const auto cap=sub(head,view.position);
    const auto extent=[&](const Vec& plane){
        const float along=dot(normal,plane);
        const float squared=dot(plane,plane),scale=std::sqrt(squared);
        const float collar=dot(center,plane)+radius*std::sqrt(std::max(0.0f,squared-along*along));
        return collar+cap_weight*std::max(0.f,dot(cap,plane)+cap_radius*scale-collar)+view.neck_margin*scale;
    };
    const float near_depth=extent(axes.forward)-2.0f;
    if(near_depth<=-approach_cm)return {};
    const auto horizontal=mul(axes.forward,width),vertical=mul(axes.forward,width/view.aspect);
    const auto lower=add(vertical,axes.up);
    const float bottom=extent(lower);
    if(bottom<=0)return {};
    const float overlap=std::min({near_depth,extent(sub(vertical,axes.up)),
        extent(add(horizontal,axes.right)),extent(sub(horizontal,axes.right))});
    if(overlap<=-approach_cm)return {};
    // Only the traversal target anticipates a rim entering the frustum.
    // Contact tests still use the exact planes and the full separation.
    const float weight=overlap<0?1.0f+overlap/approach_cm:1.0f;
    // Prefer moving past the rim in the local horizontal plane over dipping into the torso.
    const float gain=dot(lower,axes.flat_forward);
    if(gain>0.1f&&(prefer_level||bottom/gain<=near_depth+1.0f))
        return {weight*bottom/gain,axes.flat_forward,"MASKED_NECK_VIEW"};
    return {near_depth,axes.forward,"MASKED_NECK_VIEW"};
}
inline wuwa_self::Contact contact(const wuwa_self::View& view,const wuwa_self::Geometry& geometry,bool at_wall=false){
    auto result=physical_contact(view,geometry,at_wall);
    if(view.physical_only)return result;
    const auto axes=wuwa_self::basis(view);
    constexpr float degrees=0.017453292519943295f;
    if(geometry.head_masked){
        if(!view.masked_live_eye)return result;
        const float half_width=std::tan(view.fov*degrees*0.5f);
        for(size_t i=0;i<geometry.count;++i){
            const auto& part=geometry.parts[i];
            if(std::strcmp(part.label,"NECK_CHEST")!=0)continue;
            if(std::strcmp(geometry.parts[0].label,"HEAD")==0){
                const auto rim=neck_rim(view,axes,part,geometry.parts[0].a,half_width);
                if(rim.depth>result.depth)result=rim;
                break;
            }
            // Partial geometry has no axis for the disc. Compare against the live eye.
            const auto neck=wuwa_self::sub(part.b,view.position);
            const float ahead=wuwa_self::dot(neck,axes.forward);
            const float live_ahead=wuwa_self::dot(wuwa_self::sub(part.b,*view.masked_live_eye),axes.forward);
            const float radius=part.radius*0.5f;
            if(live_ahead<=1.0f&&ahead>2.0f&&
               std::abs(wuwa_self::dot(neck,axes.right))<=ahead*half_width+radius&&
               std::abs(wuwa_self::dot(neck,axes.up))<=ahead*half_width/view.aspect+radius&&ahead-2.0f>result.depth)
                result={ahead-2.0f,axes.forward,"MASKED_NECK_VIEW"};
            break;
        }
        return result;
    }
    // Guard the continuous head-only view volume. Landing poses can pass beyond near-plane slices.
    for(size_t i=0;i<geometry.count;++i){
        const auto& part=geometry.parts[i];if(std::strcmp(part.label,"HEAD")!=0)continue;
        const auto relative=wuwa_self::sub(part.a,view.position);
        const float forward=wuwa_self::dot(relative,axes.forward);
        {
            // Physical contact already keeps the eye 2 cm outside the head.
            // Do not also expand the silhouette by that distance at a wall.
            const float radius=part.radius+(at_wall?0.0f:2.0f);
            if(forward+radius<=0)continue;
            const float side=std::abs(wuwa_self::dot(relative,axes.right));
            const float up=std::abs(wuwa_self::dot(relative,axes.up));
            const float slope=std::tan(view.fov*degrees*0.5f);
            auto distance_squared=[&](float depth){
                const float x=std::max(0.0f,side-depth*slope);
                const float y=std::max(0.0f,up-depth*slope/view.aspect);
                const float z=depth-forward;return x*x+y*y+z*z;
            };
            float low=0,high=std::max(0.0f,forward)+radius;
            for(unsigned step=0;step<24;++step){
                const float left=(2*low+high)/3,right=(low+2*high)/3;
                if(distance_squared(left)<distance_squared(right))high=right;else low=left;
            }
            const float closest_depth=(low+high)*0.5f;
            const float distance=std::sqrt(distance_squared(closest_depth));
            if(distance<radius){
                const auto closest=wuwa_self::add(wuwa_self::mul(axes.forward,closest_depth),wuwa_self::add(
                    wuwa_self::mul(axes.right,std::clamp(wuwa_self::dot(relative,axes.right),-closest_depth*slope,closest_depth*slope)),
                    wuwa_self::mul(axes.up,std::clamp(wuwa_self::dot(relative,axes.up),-closest_depth*slope/view.aspect,closest_depth*slope/view.aspect))));
                auto normal=distance>0.01f?wuwa_self::mul(wuwa_self::sub(closest,relative),1/distance):axes.forward;
                float depth=distance>0.01f?radius-distance:forward+radius;
                if(distance<=0.01f){
                    // Inside the volume, choose the nearest separating face instead of
                    // always pushing forward past the entire head.
                    for(const auto& face:std::array<wuwa_self::Vec,4>{
                        wuwa_self::sub(axes.right,wuwa_self::mul(axes.forward,slope)),
                        wuwa_self::sub(wuwa_self::mul(axes.right,-1),wuwa_self::mul(axes.forward,slope)),
                        wuwa_self::sub(axes.up,wuwa_self::mul(axes.forward,slope/view.aspect)),
                        wuwa_self::sub(wuwa_self::mul(axes.up,-1),wuwa_self::mul(axes.forward,slope/view.aspect))}){
                        const auto outward=wuwa_self::mul(face,1/wuwa_self::length(face));
                        const float penetration=radius-wuwa_self::dot(relative,outward);
                        if(penetration<depth){depth=penetration;normal=wuwa_self::mul(outward,-1);}
                    }
                }
                if(depth>result.depth)result={depth,normal,view.swim_head_guard?"SWIM_HEAD_VIEW":"HEAD_VIEW"};
            }
            continue;
        }
    }
    return result;
}
inline std::optional<wuwa_self::Vec> project(wuwa_self::View view,const wuwa_self::Geometry& geometry){
    if(!wuwa_self::valid(view,geometry))return std::nullopt;
    const auto origin=view.position;
    for(unsigned iteration=0;iteration<16;++iteration){
        const auto hit=wuwa_eye_clearance::contact(view,geometry);
        if(hit.depth<=0.01f)return view.position;
        view.position=wuwa_self::add(view.position,wuwa_self::mul(hit.normal,hit.depth+0.25f));
        auto offset=wuwa_self::sub(view.position,origin);
        const float vertical=view.swim_head_guard?24.0f:8.0f;
        const float height=wuwa_self::dot(offset,view.gravity_up);
        offset=wuwa_self::add(offset,wuwa_self::mul(view.gravity_up,std::clamp(height,-vertical,vertical)-height));
        view.position=wuwa_self::add(origin,offset);
        if(wuwa_self::length(offset)>24)return std::nullopt;
    }
    return wuwa_eye_clearance::contact(view,geometry).depth<=0.01f?std::optional<wuwa_self::Vec>{view.position}:std::nullopt;
}
}
