#pragma once
#include "NativeAnimatedHead.hpp"
#include "ShoulderActionCamera.hpp"
#include "RenderIdentityWitness.hpp"

namespace wuwa_shoulder_action {
// Measure proportions, never follow the animated height of a bobbing head.
// Reference lengths are from the standing eye fixtures, in centimetres.
inline float upper_body_scale(const wuwa_self::Geometry& body){
    if(!body.valid)return 1.0f;
    const wuwa_self::Capsule* head=nullptr;
    const wuwa_self::Capsule* torso=nullptr;
    std::array<Vec,2> shoulders{};
    size_t count{};
    for(size_t i=0;i<body.count;++i){
        const auto& part=body.parts[i];
        const std::string_view label=part.label;
        if(label=="HEAD")head=&part;
        else if(label=="NECK_CHEST")torso=&part;
        else if(label=="SHOULDER"&&count<2)shoulders[count++]=part.b;
    }
    if(!torso||!head)return 1.0f;
    const auto span=[](const Vec& a,const Vec& b){return wuwa_self::length(wuwa_self::sub(a,b));};
    float scale=(span(torso->a,torso->b)+span(torso->b,head->a))/23.6f;
    if(count==2)scale=0.75f*scale+0.25f*span(shoulders[0],shoulders[1])/19.0f;
    return std::clamp(scale,0.78f,1.25f);
}

enum class Shape { normal, fox, mech, fleurdelys };
inline Shape shape(const wuwa_form_mesh::View& form,int family){
    static const int fox=wuwa_native_eye::family("SS1Huli");
    static const int mech=wuwa_native_eye::family("R2T1AimisiGDMd10011");
    static const int tall=wuwa_native_eye::family("R2T1FuludelisiMd10011");
    if(form.kind==wuwa_form_mesh::Kind::fox||family==fox)return Shape::fox;
    if(form.kind==wuwa_form_mesh::Kind::mech||family==mech)return Shape::mech;
    return family==tall?Shape::fleurdelys:Shape::normal;
}

class Composition {
    wuwa_animated_head::Source source_;
    uintptr_t pawn_{},mesh_{},asset_{};
    uint64_t tick_{},next_sample_{},generation_{};
    Spring size_,lift_;
    float correction_{},height_lift_{},last_eye_height_{};
    bool has_standing_height_{};
    std::array<uint64_t,4> frames_{};
    uint64_t xin_frames_{};
    static bool measure_standing_framing(const wuwa_self::Geometry& body,const std::array<float,12>& m,
                                         const Vec& pivot,const Vec& up,float eye_height,
                                         float& out_scale,float& out_lift){
        const float raw_scale_z=std::abs(m[10]);
        if(!body.valid||!(raw_scale_z>0.2f&&std::isfinite(raw_scale_z)))return false;
        const wuwa_self::Capsule* head=nullptr;
        const wuwa_self::Capsule* torso=nullptr;
        for(size_t i=0;i<body.count;++i){
            const auto& part=body.parts[i];
            const std::string_view label=part.label;
            if(label=="HEAD")head=&part;
            else if(label=="NECK_CHEST")torso=&part;
        }
        if(!head||!torso)return false;
        const float scale_z=std::clamp(raw_scale_z,0.5f,2.0f);
        const Vec foot{m[4],m[5],m[6]};
        const float ha=dot(wuwa_self::sub(head->a,foot),up);
        const float hb=dot(wuwa_self::sub(head->b,foot),up);
        const float ta=dot(wuwa_self::sub(torso->a,foot),up);
        const float head_center=0.5f*(ha+hb);
        // NativeSelfGeometry places HEAD as a sphere at Bip001Head with world-scaled radius.
        const float head_radius=std::isfinite(head->radius)&&head->radius>0.f?head->radius:0.f;
        const float crown_above_foot=std::max(ha,hb)+head_radius;
        const float norm_crown=crown_above_foot/scale_z;
        // Reject crouching, airborne flips, or invalid poses before locking character proportions.
        if(!(head_center>ta+10.f*scale_z)||!(norm_crown>=95.f&&norm_crown<=215.f))return false;
        constexpr float kRefCrownCm=162.f;     // Standard adult female / Rover standing crown height (cm).
        constexpr float kEyeToCrownCm=10.f;    // Reference gap from eye_height to crown along up axis.
        const Vec& crown_pt=(ha>=hb)?head->a:head->b;
        const float crown_rel_pivot=dot(wuwa_self::sub(crown_pt,pivot),up)+head_radius;
        const float ratio=std::clamp(norm_crown/kRefCrownCm,0.72f,1.30f);
        // Blend distance gently so small characters stay comfortably readable while keeping screen framing consistent.
        out_scale=std::clamp(1.f+(ratio-1.f)*0.75f,0.76f,1.24f);
        // Compute vertical lift relative to the pawn's live eye_height to avoid double-compensating shrunk capsules.
        out_lift=std::clamp(crown_rel_pivot-(eye_height+kEyeToCrownCm),-42.f,34.f);
        return std::isfinite(out_scale)&&std::isfinite(out_lift);
    }
public:
    explicit Composition(wuwa_anchor::Reader reader):source_(reader){}
    void report(std::ostream& out)const{
        out<<"{\"normal\":"<<frames_[0]<<",\"fox\":"<<frames_[1]<<",\"mech\":"<<frames_[2]
           <<",\"fleurdelys\":"<<frames_[3]<<",\"xin_human\":"<<xin_frames_<<'}';
    }
    float apply(View& view,const wuwa_anchor::Snapshot& actor,uintptr_t base,const wuwa_render_witness::Frame& frame,
                Shape form,const Vec& up,float eye_height,float tan_y){
        const auto now=frame.tick,generation=frame.generation,mesh=frame.mesh,asset=frame.asset;
        ++frames_[static_cast<size_t>(form)];
        static const int xin=wuwa_native_eye::family("R2T1XinMd10011"),shen=wuwa_native_eye::family("R2T1ShenXinMd10011");
        xin_frames_+=frame.asset_family==xin||frame.asset_family==shen;
        const bool continuous=tick_&&now>=tick_&&now-tick_<=250&&(generation==generation_||actor.pawn!=pawn_);
        generation_=generation;
        // The pawn can change its built-in eye height on the transformation frame.
        if(continuous)lift_.value+=last_eye_height_-eye_height;
        last_eye_height_=eye_height;
        if(!continuous||pawn_!=actor.pawn||mesh_!=mesh||asset_!=asset){
            pawn_=actor.pawn;mesh_=mesh;asset_=asset;next_sample_=0;correction_=0;height_lift_=0;has_standing_height_=false;
            if(!continuous){size_.reset();lift_.reset();}
        }
        // Sample once per model. Retry a missing or non-upright pose at low frequency.
        if(form==Shape::normal&&view.on_foot&&mesh&&asset&&now>=next_sample_){
            next_sample_=now+500;
            Vec eye{};
            if(source_.sample(actor,base,now,eye)){
                const auto& body=source_.geometry();
                if(body.valid&&body.mesh==mesh&&body.asset==asset){
                    float standing_scale=1.f,standing_lift=0.f;
                    if(measure_standing_framing(body,frame.mesh_transform,actor.pivot,up,eye_height,standing_scale,standing_lift)){
                        correction_=standing_scale-1.0f;
                        height_lift_=standing_lift;
                        has_standing_height_=true;
                    }else{
                        correction_=upper_body_scale(body)-1.0f;
                        height_lift_=0.0f;
                        has_standing_height_=false;
                    }
                    next_sample_=UINT64_MAX;
                }
            }
        }
        const float dt=continuous?static_cast<float>(now-tick_)*.001f:0;
        tick_=now;
        const float previous=view.distance;
        float zoom=view.on_foot?(has_standing_height_?correction_:correction_*std::min(.58f,100.f/previous)):0.f;
        float lift=view.on_foot?(has_standing_height_?height_lift_:correction_*36.f):0.f;
        if(form!=Shape::normal){
            // Reference head heights from the mounted standing skeletons, not the
            // owner's collision bounds (the fox can share a human pawn).
            const auto& m=frame.mesh_transform;
            const float reference=form==Shape::fox?35.f:form==Shape::mech?257.9f:183.1f;
            const float head=reference*std::clamp(std::abs(m[10]),.5f,2.f);
            const Vec relative{m[4]-actor.pivot[0],m[5]-actor.pivot[1],m[6]-actor.pivot[2]};
            const float foot=std::clamp(dot(relative,up),-head-80.f,0.f);
            const float aim=head*(form==Shape::fox?.85f:form==Shape::mech?.79f:.83f);
            lift=std::clamp(foot+aim-(eye_height-19.f),-135.f,170.f);
            // Keep headroom on narrow vertical fields of view, retaining manual zoom.
            const float fit=(head-aim+.09f*head)/(.82f*tan_y);
            const float scale=std::clamp(head/140.f,.56f,1.85f);
            zoom=std::clamp(std::max(previous*scale,fit),70.f,650.f)/previous-1.f;
            if(!continuous){size_.reset(zoom);lift_.reset(lift);}
        }
        const float adjustment=lift_.step(lift,dt,.22f);
        view.distance=std::max(70.f,previous*(1+size_.step(zoom,dt,.30f)));
        view.lateral*=view.distance/previous;
        view.height+=adjustment;
        return adjustment;
    }
};
}
