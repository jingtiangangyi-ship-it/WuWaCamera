#pragma once
#include "FirstPersonEyeClearance.hpp"
#include "BodyLookPolicy.hpp"
#include "ClimbViewStability.hpp"

namespace wuwa_fp_framing {
using namespace wuwa_self;

inline float blend_range(float x,float low,float high){
    const float t=std::clamp((x-low)/(high-low),0.0f,1.0f);
    return t*t*(3.0f-2.0f*t);
}

// Use the last part of a deliberate downward look for the body. Keep horizontal
// look and the game control rotation untouched. Roll is handled in local space.
inline float body_pitch(float pitch){
    if(pitch<-75.0f)return std::max(-85.0f,-83.0f+0.2f*(pitch+75.0f));
    return pitch-8.0f*blend_range(-pitch,42.0f,75.0f);
}

// Turn about the eye instead of swinging the full clearance boom with the
// mouse. With the head visible its sphere must remain behind the view cone.
inline Vec body_pivot(const View& view,const Geometry& geometry,const Vec& actor_forward,
                      float down,std::optional<float> custom_forward,float eye_advance=0){
    const auto axes=basis(view);
    const auto& head=geometry.parts[0];
    const auto& neck=geometry.parts[1];
    const float facing=std::clamp(dot(axes.flat_forward,actor_forward),-1.0f,1.0f);
    const float bias=0.78f*blend_range(facing,-0.25f,0.8f);
    const auto direction=add(mul(axes.flat_forward,1-bias),mul(actor_forward,bias));
    const auto radial=mul(direction,1.0f/length(direction));
    const auto center=geometry.head_masked?neck.b:head.a;
    const auto delta=sub(view.position,center);
    const float height=dot(delta,view.gravity_up)-(geometry.head_masked?0.0f:down);
    const auto pivot=add(center,mul(view.gravity_up,height));
    const float ahead=dot(delta,axes.flat_forward);
    const float side=dot(delta,axes.right);
    const float radius=geometry.head_masked?std::max(5.0f,custom_forward.value_or(0.0f)):
        head.radius+6.0f;
    const float distance=std::lerp(ahead,std::min(ahead,radius),down);
    auto point=add(add(pivot,mul(radial,distance)),mul(axes.right,side*(1-down)));
    if(view.masked_live_eye&&!custom_forward&&down<1){
        // Let a horizontal look turn at the eye. The standing hair allowance
        // and running retreat belong to the body, not the player's gaze.
        const auto anchored=add(*view.masked_live_eye,mul(actor_forward,eye_advance));
        const auto shift=sub(anchored,point);
        const auto horizontal=sub(shift,mul(view.gravity_up,dot(shift,view.gravity_up)));
        point=add(point,mul(horizontal,0.85f*(1-down)));
    }
    if(geometry.head_masked&&down>0){
        // The neck disc is the limiting surface. Solve its lower screen edge
        // once, without stacking the idle advance on top of an eye-to-neck arc.
        const float width=std::tan(view.fov*0.00872664626f);
        auto close=view;close.position=point;
        const auto rim=wuwa_eye_clearance::neck_rim(close,axes,neck,head.a,width,true);
        if(rim.depth>0)point=add(point,mul(rim.normal,rim.depth+0.3f));
    }
    // Only add a small hair margin at the bottom of the normal look arc.
    if(down>0&&!custom_forward)point=add(point,mul(radial,0.3f*down));
    return point;
}

// Keep the filtered height. Leaning shifts the horizontal pivot from the
// neck to the live eye, so a prone character never pulls us back to the collar.
inline Vec traversal_pivot(const View& view,const Geometry& geometry,float down){
    const auto& neck=geometry.parts[1];
    const auto spine=sub(geometry.parts[0].a,neck.a);
    const float upright=dot(spine,view.gravity_up)/std::max(length(spine),0.1f);
    const float lean=1.0f-blend_range(upright,0.45f,0.98f);
    const auto pivot=add(neck.b,mul(sub(*view.masked_live_eye,neck.b),lean));
    const auto delta=sub(pivot,view.position);
    const auto horizontal=sub(delta,mul(view.gravity_up,dot(delta,view.gravity_up)));
    auto close=view;
    close.position=add(view.position,horizontal);
    const auto axes=basis(close);
    const auto rim=wuwa_eye_clearance::neck_rim(close,axes,neck,geometry.parts[0].a,
        std::tan(view.fov*0.00872664626f),true,2.0f);
    if(rim.depth>0)close.position=add(close.position,mul(rim.normal,rim.depth));
    // Blend the complete correction so neck clearance cannot snap on at 20 degrees.
    for(size_t i=0;i<3;++i)close.position[i]=std::lerp(view.position[i],close.position[i],down);
    return close.position;
}

// Both side stops must clear the neck without making the eye orbit the collar.
// At 60 degrees half of a body-forward advance remains along the view. Reserve
// 2 cm for relative animation, but keep a prone head's natural forward reach.
inline Vec action_eye(const Vec& eye,const Vec& neck,const Vec& forward,bool climb){
    const float ahead=dot(sub(eye,neck),forward);
    const float radius=wuwa_body_look::neck_safe_forward_cm;
    // A prone airborne pose already reaches past the collar. Do not add the
    // climbing boom a second time when the eye clears both side stops.
    const float advance=std::max(climb?radius:0.0f,2.0f*(radius+2.0f)-ahead);
    return add(eye,mul(forward,advance));
}

// Hair links include invisible scalp roots. Only consider the part of a link
// crossing the near field, never treat the whole hairstyle as a solid obstacle.
inline float hair_depth(const Capsule& hair,const View& view,const Basis& axes,float width){
    const auto a=sub(hair.a,view.position),b=sub(hair.b,view.position);
    const float da=dot(a,axes.forward),db=dot(b,axes.forward);
    if(std::max(da,db)+hair.radius<=2.0f||std::min(da,db)>12.0f)return 0;
    float low=0,high=1;
    const auto clip=[&](float start,float end){
        if(start<0&&end<0)return false;
        if(start<0)low=std::max(low,start/(start-end));
        else if(end<0)high=std::min(high,start/(start-end));
        return low<=high;
    };
    const auto side=[&](const Vec& axis,float slope){
        const float x=dot(a,axis),y=dot(b,axis);
        const float u=da*slope+hair.radius,v=db*slope+hair.radius;
        return clip(u-x,v-y)&&clip(u+x,v+y);
    };
    if(!clip(12-da,12-db)||!side(axes.right,width)||!side(axes.up,width/view.aspect))return 0;
    return std::max(0.0f,std::lerp(da,db,db>da?high:low)+hair.radius-2.0f);
}

// Project elbow, forearm and wrist. Only lower the eye for a lower-edge miss,
// never for a lateral miss or for the backswing behind the camera.
struct ArmGap {float retreat{},lower{};};
inline ArmGap arm_gap(const Capsule& arm,const View& view,const Basis& axes,float width,float max_retreat){
    const float height=width/view.aspect;
    std::optional<ArmGap> best;
    for(const auto& point:{arm.a,mul(add(arm.a,arm.b),0.5f),arm.b}){
        const auto delta=sub(point,view.position);
        const float depth=dot(delta,axes.forward);
        if(depth<2.0f-max_retreat)continue;
        const float side=std::abs(dot(delta,axes.right))/width;
        const float vertical=dot(delta,axes.up);
        const float need=std::max({2.0f,side,std::abs(vertical)/height})-depth;
        if(!best||need<best->retreat)best=ArmGap{need,std::max(0.0f,-vertical-(depth+max_retreat)*height)};
    }
    return best.value_or(ArmGap{});
}

class Policy {
    float hair_push_{},arm_pull_{},arm_lower_{};
    float ground_weight_{},fixed_weight_{};
    uint64_t tick_{};
    wuwa_climb_view::Stability fixed_eye_;
    bool climbing_eye_{};
    float blend_weight(uint64_t now,bool enabled,bool adaptive,float previous,float duration_ms)const{
        const float target=enabled?1.0f:0.0f;
        if(!adaptive||!tick_||now<tick_||now-tick_>250)return target;
        const float step=static_cast<float>(now-tick_)/duration_ms;
        return previous+std::clamp(target-previous,-step,step);
    }
public:
    uint64_t swim_samples{},swim_both{},dive_samples{},dive_both{};
    uint64_t hair_frames{},arm_frames{},arm_samples{},both_arms_in_frame{},fixed_climb_frames{},fixed_glide_frames{};
    float peak_push{},peak_pull{},peak_lower{};
    void reset(){hair_push_=arm_pull_=arm_lower_=ground_weight_=fixed_weight_=0;tick_=0;fixed_eye_.reset();}
    // Fade only the ground composition, never the player's look angles.
    float ground_weight(uint64_t now,bool ground,bool adaptive){
        return ground_weight_=blend_weight(now,ground,adaptive,ground_weight_,150.0f);
    }
    float fixed_weight(uint64_t now,bool climb,bool air,bool glide,bool adaptive){
        if(climb||air)climbing_eye_=climb;
        fixed_weight_=adaptive?blend_weight(now,climb||air,true,fixed_weight_,220.0f):0;
        if(fixed_weight_==0)fixed_eye_.reset();
        fixed_climb_frames+=adaptive&&climb;
        fixed_glide_frames+=adaptive&&glide&&!climb;
        return blend_range(fixed_weight_,0,1);
    }
    Vec stabilize_action(const View& view,const Geometry& geometry,const Vec& root,const Vec& forward,
                         const wuwa_head_rotation::Quat& mesh,const std::array<uint64_t,5>& identity,uint64_t now,float height){
        const auto& neck=geometry.parts[1];
        auto target=view;
        auto eye=action_eye(*view.masked_live_eye,neck.b,forward,climbing_eye_);
        eye=add(eye,mul(view.gravity_up,height));
        target.position=fixed_eye_.apply(eye,root,mesh,identity,now,true,!climbing_eye_);
        const auto rim=wuwa_eye_clearance::neck_rim(target,basis(target),neck,geometry.parts[0].a,
            std::tan(target.fov*0.00872664626f),true,2.0f);
        if(rim.depth>0)target.position=add(target.position,mul(rim.normal,rim.depth));
        return target.position;
    }
    // Sample the submitted view after world clearance, excluding transitions.
    // This measures projected bones, not sleeve pixels or occlusion.
    void observe(const View& view,const Geometry& geometry,bool water=false,bool diving=false){
        const auto axes=basis(view);
        const float width=std::tan(view.fov*0.00872664626f);
        unsigned arms=0,inside=0;
        for(size_t i=0;i<geometry.count;++i){
            const auto& part=geometry.parts[i];
            if(std::strcmp(part.label,"FOREARM")!=0)continue;
            ++arms;
            inside+=arm_gap(part,view,axes,width,0).retreat<0;
        }
        if(arms!=2)return;
        if(diving){++dive_samples;dive_both+=inside==2;}
        else if(water){++swim_samples;swim_both+=inside==2;}
        else{++arm_samples;both_arms_in_frame+=inside==2;}
    }
    Vec apply(const View& view,const Geometry& geometry,uint64_t now,float idle_forward,
              bool visible_hair,float motion,const Vec& forward,float down_look=0){
        const auto axes=basis(view);
        const float width=std::tan(view.fov*0.00872664626f);
        float hair=0,missing=0,lower=0;
        auto retracted=view;
        const float max_retreat=4.5f*motion;
        const float rear_limit=std::max(max_retreat,arm_pull_);
        retracted.position=sub(view.position,mul(forward,rear_limit));
        float hair_at_rear=0;
        for(size_t i=0;i<geometry.count;++i){
            const auto& part=geometry.parts[i];
            if(visible_hair&&std::strcmp(part.label,"HAIR")==0){
                hair=std::max(hair,hair_depth(part,view,axes,width*(1.0f-0.55f*down_look)));
                if(rear_limit>0.01f)hair_at_rear=std::max(hair_at_rear,hair_depth(part,retracted,axes,width));
            }
            if(motion>0&&std::strcmp(part.label,"FOREARM")==0){
                const auto gap=arm_gap(part,view,axes,width,max_retreat);
                missing=std::max(missing,gap.retreat);
                lower=std::max(lower,gap.lower);
            }
        }
        const float dt=tick_&&now>=tick_?static_cast<float>(now-tick_):0;
        const float pull=std::min(motion*missing,std::max(0.0f,max_retreat-hair_at_rear));
        const float dip=motion*std::min(lower,1.5f);
        const float push=std::min(hair,6.0f);
        if(!tick_||now<tick_||dt>250){
            hair_push_=push;arm_pull_=pull;arm_lower_=dip;
        }else{
            hair_push_+=(push-hair_push_)*(-std::expm1(-dt/(push>hair_push_?35.0f:180.0f)));
            arm_pull_+=(pull-arm_pull_)*(-std::expm1(-dt/160.0f));
            arm_lower_+=(dip-arm_lower_)*(-std::expm1(-dt/180.0f));
        }
        tick_=now;
        // Restore only the idle margin lost to later framing. Running has no idle floor.
        const float lost=visible_hair&&idle_forward>0?
            std::clamp(idle_forward-dot(sub(view.position,*view.masked_live_eye),forward),0.0f,2.0f)*idle_forward/10.0f:0;
        const float retreat=std::min(arm_pull_,std::max(0.0f,rear_limit-hair_at_rear));
        const float margin=std::max(lost,hair_push_)*(1.0f-down_look);
        const float down=arm_lower_;
        auto candidate=view;
        float fraction=0;
        if((retreat>0.01f||down>0.01f)&&margin<2.0f&&hair==0){
            const auto shift=add(mul(forward,retreat),mul(view.gravity_up,down));
            // Keep the current eye if pulling back would expose the neck, enter
            // the shoulder/chest or put a lock of hair across the near plane.
            const float available=1.0f-margin*0.5f;
            for(float scale:{available,available*0.5f,available*0.25f}){
                candidate.position=sub(add(view.position,mul(forward,margin)),mul(shift,scale));
                if(wuwa_eye_clearance::contact(candidate,geometry).depth>0.01f)continue;
                bool blocked=false;
                if(visible_hair)for(size_t i=0;i<geometry.count;++i){
                    const auto& part=geometry.parts[i];
                    if(std::strcmp(part.label,"HAIR")==0&&hair_depth(part,candidate,axes,width)>0.01f){blocked=true;break;}
                }
                if(!blocked){fraction=scale;break;}
            }
        }
        const float adjustment=margin-retreat*fraction;
        hair_frames+=adjustment>0.05f;
        arm_frames+=adjustment< -0.05f||down*fraction>0.05f;
        peak_push=std::max(peak_push,adjustment);
        peak_pull=std::max(peak_pull,-adjustment);
        peak_lower=std::max(peak_lower,down*fraction);
        return sub(add(view.position,mul(forward,adjustment)),mul(view.gravity_up,down*fraction));
    }
};
}
