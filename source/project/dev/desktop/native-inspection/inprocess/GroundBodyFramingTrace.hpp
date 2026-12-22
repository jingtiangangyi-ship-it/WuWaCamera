#pragma once
#include "IdleMotionTrace.hpp"
#include "FirstPersonEyeClearance.hpp"

namespace wuwa_ground_trace {
using Vec=wuwa_eye::Vec;
struct Projection {double depth{},x{},y{};unsigned state{};};
inline Projection project(const Vec& point,const wuwa_self::View& view){
    if(!wuwa_eye::finite(point)||!wuwa_eye::finite(view.position)||!std::isfinite(view.fov)||view.fov<10||view.fov>140||
       !std::isfinite(view.aspect)||view.aspect<0.5f||view.aspect>4||!std::isfinite(view.pitch)||!std::isfinite(view.yaw)||!std::isfinite(view.roll))return {};
    const auto axes=wuwa_self::basis(view);const auto delta=wuwa_self::sub(point,view.position);
    Projection out;out.depth=wuwa_self::dot(delta,axes.forward);
    if(out.depth<=0.1){out.state=1;return out;}
    const double slope=std::tan(view.fov*0.008726646259971648);
    out.x=wuwa_self::dot(delta,axes.right)/(out.depth*slope);
    out.y=-wuwa_self::dot(delta,axes.up)*view.aspect/(out.depth*slope);
    out.state=std::abs(out.x)<=1&&std::abs(out.y)<=1?3u:2u;return out;
}
class Trace {
    struct Sample {
        wuwa_idle_trace::Entry entry;
        wuwa_self::Geometry geometry;
        wuwa_self::View render;
        std::array<char,80> model{};
        float speed{},forward_speed{},side_speed{};
        bool speed_valid{};
    };
    struct Bucket {std::array<Sample,24> samples;uint64_t count{},tick{};};
    std::array<Bucket,5> buckets_;
    wuwa_idle_trace::Entry previous_;
    bool previous_valid_{};
    uint64_t rejected_{},accepted_{};
public:
    void reset_tracking(){previous_valid_=false;}
    uint64_t captured()const{return accepted_;}
    bool record(const wuwa_idle_trace::Entry& value,const wuwa_self::View& render,const wuwa_self::Geometry& geometry,bool eligible){
        const auto& f=value.frame;
        if(!eligible||!value.native_eye||f.kind!=static_cast<unsigned>(wuwa_action_anchor::Kind::ground)||
           !f.custom||!f.shoulders_valid||!f.hands_valid||!f.chest_pose_valid||!f.raw_head_valid||
           f.full_head_active||!wuwa_self::valid(render,geometry)||geometry.actor!=f.actor||geometry.mesh!=f.mesh||geometry.asset!=f.asset){
            ++rejected_;reset_tracking();return false;
        }
        Sample sample;sample.entry=value;sample.geometry=geometry;sample.geometry.head_masked=value.native_eye;sample.render=render;
        const auto elapsed=wuwa_animation_clock::elapsed_ms(previous_.clock,value.clock);
        const auto& p=previous_.frame;
        if(previous_valid_&&elapsed&&*elapsed>0&&*elapsed<=100&&f.actor==p.actor&&f.mesh==p.mesh&&f.asset==p.asset&&f.generation==p.generation){
            const auto velocity=wuwa_self::mul(wuwa_self::sub(f.root,p.root),static_cast<float>(1000.0/ *elapsed));
            const auto axes=wuwa_self::basis(render);sample.speed=std::hypot(velocity[0],velocity[1]);
            sample.forward_speed=wuwa_self::dot(velocity,axes.flat_forward);sample.side_speed=wuwa_self::dot(velocity,axes.right);
            sample.speed_valid=std::isfinite(sample.speed)&&sample.speed<=2000;
        }
        previous_=value;previous_valid_=true;
        unsigned bucket=4;
        if(sample.speed_valid){
            bucket=sample.speed<5?0:std::abs(sample.forward_speed)<sample.speed*0.35f?3:sample.forward_speed>0?1:2;
        }
        auto& b=buckets_[bucket];
        if(b.count&&f.tick>=b.tick&&f.tick-b.tick<100)return false;
        b.tick=f.tick;
        if(f.model){const auto length=(std::min)(std::strlen(f.model),sample.model.size()-1);std::memcpy(sample.model.data(),f.model,length);}
        const auto slot=b.count<24?b.count:4+(b.count-4)%20;
        b.samples[slot]=sample;++b.count;++accepted_;return true;
    }
    void report(std::ostream& out)const{
        const auto precision=out.precision();out<<std::setprecision(9);
        const auto vec=[&](const auto& values){out<<'[';bool comma{};for(const auto v:values){if(comma)out<<',';comma=true;if(std::isfinite(v))out<<v;else out<<"null";}out<<']';};
        const auto contact=[&](const wuwa_self::View& v,const wuwa_self::Geometry& g){const auto hit=wuwa_eye_clearance::contact(v,g);out<<"{\"part\":\""<<hit.label<<"\",\"depth_cm\":"<<hit.depth<<'}';};
        out<<"\"ground_body_framing_trace\":{\"version\":1,\"camera_or_body_modified\":false,\"bone_projection_is_visible_mesh_proof\":false,\"capacity\":120,\"interval_ms\":100,\"captured\":"<<accepted_<<",\"rejected\":"<<rejected_
           <<",\"projection_states\":[\"invalid\",\"behind_or_within_0.1cm\",\"outside_viewport\",\"inside_viewport_no_occlusion_test\"],\"buckets\":[";
        constexpr std::array<const char*,5> names{"stationary","forward_motion","backward_motion","lateral_motion","speed_unavailable"};
        constexpr std::array<const char*,7> points{"head","neck","chest","shoulder_a","shoulder_b","hand_a","hand_b"};
        for(size_t bucket=0;bucket<buckets_.size();++bucket){if(bucket)out<<',';const auto& b=buckets_[bucket];
            out<<"{\"name\":\""<<names[bucket]<<"\",\"captured\":"<<b.count<<",\"samples\":[";
            for(size_t i=0;i<(std::min)(b.count,uint64_t{24});++i){if(i)out<<',';const auto& s=b.samples[i];const auto& f=s.entry.frame;
                out<<"{\"tick\":"<<f.tick<<",\"actor\":"<<f.actor<<",\"mesh\":"<<f.mesh<<",\"asset\":"<<f.asset<<",\"generation\":"<<f.generation<<",\"model\":\""<<s.model.data()<<"\",\"native_eye\":true,\"mask_requested\":"<<(s.entry.requested?"true":"false")
                   <<",\"speed_valid\":"<<(s.speed_valid?"true":"false")<<",\"root_speed_cm_s\":"<<s.speed<<",\"forward_speed_cm_s\":"<<s.forward_speed<<",\"side_speed_cm_s\":"<<s.side_speed
                   <<",\"fov\":"<<s.render.fov<<",\"aspect\":"<<s.render.aspect;
                out<<",\"render_angles\":";vec(s.entry.render_angles);
                const std::array<std::pair<const char*,Vec>,5> eyes{{{"raw_model_eye",s.entry.raw_eye},{"filtered_model_eye",s.entry.filtered_eye},{"reference_eye",f.candidate},{"nominal_eye",f.nominal},{"render_eye",s.render.position}}};
                out<<",\"root_relative_eyes\":{";
                for(size_t n=0;n<eyes.size();++n){if(n)out<<',';out<<'"'<<eyes[n].first<<"\":";vec(wuwa_self::sub(eyes[n].second,f.root));}out<<'}';
                out<<",\"avoidance_delta_cm\":";vec(wuwa_self::sub(s.render.position,f.nominal));
                const std::array<Vec,7> positions{f.raw_head,f.raw_neck,f.raw_chest,f.shoulders[0],f.shoulders[1],f.hands[0],f.hands[1]};
                out<<",\"bones\":[";
                for(size_t n=0;n<positions.size();++n){if(n)out<<',';out<<"{\"name\":\""<<points[n]<<"\",\"root_relative\":";vec(wuwa_self::sub(positions[n],f.root));out<<",\"projections\":[";
                    const std::array<Vec,3> stages{f.candidate,f.nominal,s.render.position};
                    for(size_t stage=0;stage<stages.size();++stage){if(stage)out<<',';auto view=s.render;view.position=stages[stage];const auto p=project(positions[n],view);
                        out<<"{\"state\":"<<p.state<<",\"depth_cm\":"<<p.depth<<",\"ndc\":["<<p.x<<','<<p.y<<"]}";}
                    out<<"]}";
                }out<<']';
                auto nominal=s.render;nominal.position=f.nominal;
                out<<",\"nominal_body_contact\":";contact(nominal,s.geometry);out<<",\"render_body_contact\":";contact(s.render,s.geometry);
#ifdef WUWA_DEVELOPER
                const bool hair_preview=s.geometry.head_masked&&s.geometry.separate_hair_mask&&!s.geometry.hair_masked;
                const auto hair=wuwa_eye_clearance::hair_contact(nominal,s.geometry);
                out<<",\"hair_preview_render_only\":"<<(hair_preview?"true":"false")<<",\"nominal_hair_capsule_contact\":{\"part\":\""<<hair.label<<"\",\"depth_cm\":"<<hair.depth<<'}';
#endif
                out<<",\"body_capsules\":[";bool comma{};
                for(size_t n=0;n<s.geometry.count;++n){const auto& part=s.geometry.parts[n];if(std::strcmp(part.label,"HAIR")==0)continue;
                    if(comma)out<<',';comma=true;out<<"{\"part\":\""<<part.label<<"\",\"radius_cm\":"<<part.radius<<",\"a\":";vec(wuwa_self::sub(part.a,f.root));out<<",\"b\":";vec(wuwa_self::sub(part.b,f.root));out<<'}';}
                out<<"]}";
            }out<<"]}";
        }out<<"]},";out.precision(precision);
    }
};
}
