#pragma once
#include "FirstPersonEyeClearance.hpp"
#include "HeadRotation.hpp"
#include <ostream>
#include <cstring>

namespace wuwa_joint {
using Vec=wuwa_self::Vec;
struct Result {
    Vec position{};
    bool valid{},held{};
    unsigned queries{};
    const char* reason{"JOINT_SPACE_UNRESOLVED"};
};
class Solver {
    struct Probe {Vec from{},target{};wuwa_collision::Hit hit{};};
    struct Failure {
        uint64_t tick{},generation{};const char* reason{};
        unsigned action_kind{};
        uintptr_t water_actor{};
        wuwa_self::View nominal{};wuwa_self::Geometry geometry{};Vec origin{};
        std::array<Probe,24> probes{};unsigned count{},bounds_rejected{},body_rejected{};
    };
    std::array<Failure,16> failures_{};
    uint64_t failure_count_{},last_failure_tick_{};
    uintptr_t actor_{},mesh_{},asset_{};
    uint64_t generation_{},tick_{},last_swim_tick_{};
    Vec local_correction_{},last_position_{};
    bool ready_{},last_swim_{};
public:
    uint64_t solved_frames{},held_frames{},unresolved_frames{},invalid_queries{};
    uint64_t origin_probes{},origin_rejected{};
    uint64_t continuity_attempts{},continuity_recovered{};
    uint64_t level_retractions{},no_bounded_point{},bad_input{};
    uint64_t head_origin_attempts{},head_origin_frames{},head_origin_rejected{};
    uint64_t eye_origin_attempts{},eye_origin_frames{},eye_origin_rejected{};
    float max_correction{},max_correction_step{};
    uint64_t validated_temporal_steps{},necessary_fast_steps{};
    unsigned peak_queries{};
    float last_radius{},last_skin{},last_vertical_limit{};
    uint64_t water_origin_frames{};
    void reset(){ready_=false;tick_=0;}
    Result solve(const wuwa_self::View& nominal,const wuwa_self::Geometry& geometry,const Vec& origin,
                 const std::optional<Vec>& proposal,uint64_t generation,uint64_t now,
                 wuwa_collision::Query query,void* context,unsigned action_kind=0,std::optional<float> surface_floor=std::nullopt,uintptr_t water_actor=0,std::optional<Vec> water_origin=std::nullopt,std::optional<Vec> eye_origin=std::nullopt,
                 const wuwa_head_rotation::Quat& gravity={0,0,0,1}){
        Result out;
        Failure failure;failure.tick=now;failure.generation=generation;failure.nominal=nominal;
        failure.action_kind=action_kind;
        failure.water_actor=surface_floor&&nominal.swim_head_guard?water_actor:0;
        failure.geometry=geometry;failure.origin=origin;
        auto failed=[&](const char* reason){
            out.reason=reason;failure.reason=reason;
            if(!failure_count_||now<last_failure_tick_||now-last_failure_tick_>=500||
               std::strcmp(failures_[(failure_count_-1)%failures_.size()].reason,reason)!=0){
                failures_[failure_count_++%failures_.size()]=failure;last_failure_tick_=now;
            }
            peak_queries=std::max(peak_queries,out.queries);reset();++unresolved_frames;return out;
        };
        if(!wuwa_self::valid(nominal,geometry)||!wuwa_collision::finite(origin)||!query){
            ++bad_input;
            return failed("JOINT_INPUT_OR_BODY_INVALID");
        }
        const bool continuous=ready_&&actor_==geometry.actor&&mesh_==geometry.mesh&&asset_==geometry.asset&&
            generation_==generation&&now>=tick_&&now-tick_<=250;
        // Retain only a path witness across the water boundary. The swim
        // correction envelope is wider and must never carry onto dry land.
        const bool same=continuous&&last_swim_==nominal.swim_head_guard;
        const bool compact_head=nominal.compact_world&&std::strcmp(geometry.parts[0].label,"HEAD")==0;
        const auto previous=same?wuwa_head_rotation::rotate(gravity,local_correction_):Vec{};
        bool query_failed{};
        Vec sweep_origin=origin;unsigned query_limit=12;bool using_head_origin{},using_eye_origin{};
        if(nominal.swim_head_guard&&surface_floor&&water_origin&&wuwa_collision::finite(*water_origin)&&
           std::abs((*water_origin)[0]-origin[0])<0.01f&&std::abs((*water_origin)[1]-origin[1])<0.01f&&
           (*water_origin)[2]>=*surface_floor&&(*water_origin)[2]>=origin[2]&&(*water_origin)[2]-origin[2]<=200){
            sweep_origin=*water_origin;failure.water_actor=0;++water_origin_frames;
        }
        last_radius=nominal.compact_world?3.0f:12.0f;
        last_skin=nominal.compact_world?1.0f:2.0f;
        const bool water_exit_grace=!nominal.swim_head_guard&&last_swim_tick_&&now>=last_swim_tick_&&now-last_swim_tick_<=500;
        const bool traversal_action=action_kind==2||action_kind==4;
        last_vertical_limit=(nominal.swim_head_guard||water_exit_grace)?24.0f:(traversal_action?16.0f:8.0f);
        std::optional<Vec> wall_limit;
        auto eligible=[&](const Vec& point){
            if(!wuwa_collision::finite(point))return false;
            // Use the waterline for direct, retracted, historical and intermediate candidates.
            if(surface_floor&&(!std::isfinite(*surface_floor)||point[2]<*surface_floor))return false;
            const auto offset=wuwa_self::sub(point,nominal.position);
            if(wuwa_self::length(offset)>24.001f||std::abs(wuwa_self::dot(offset,nominal.gravity_up))>last_vertical_limit+0.001f){++failure.bounds_rejected;return false;}
            auto view=nominal;view.position=point;
            if(wuwa_eye_clearance::contact(view,geometry,wall_limit.has_value()).depth>0.01f){++failure.body_rejected;return false;}
            return true;
        };
        auto sample=[&](const Vec& target){
            wuwa_collision::Request request{sweep_origin,target,last_radius,last_skin,geometry.actor,generation};
            request.water_actor=failure.water_actor;
            ++out.queries;const auto hit=query(context,request);
            if(failure.count<failure.probes.size())failure.probes[failure.count++]={sweep_origin,target,hit};
            if(!hit.valid||!std::isfinite(hit.time)||hit.time<0||hit.time>1||(!hit.blocking&&hit.time!=1)){
                query_failed=true;++invalid_queries;
            }
            return hit;
        };
        // Water uses the game's raised collision start, verified by the same occupancy query.
        // Third-person boom paths can be blocked even when the actor-side head space is clear.
        const auto probe_step=wuwa_self::mul(nominal.gravity_up,0.125f);
        auto origin_end=wuwa_self::add(sweep_origin,probe_step);++origin_probes;
        const auto origin_hit=sample(origin_end);
        const bool blocked_origin=origin_hit.initial_overlap||origin_hit.blocking;
        if(query_failed||blocked_origin)++origin_rejected;
        if(query_failed)return failed("JOINT_ORIGIN_QUERY_INVALID");
        bool blocked_origin_direct_head{};
        if(blocked_origin){
            // A wall or water volume at the feet/capsule root need not cover the head.
            auto live=nominal.masked_live_eye;
            if(!live&&compact_head)live=geometry.parts[0].a;
            const bool have_live=nominal.compact_world&&live&&wuwa_collision::finite(*live)&&
                wuwa_collision::distance(*live,nominal.position)<=48.0f&&
                wuwa_collision::distance(*live,origin)<=600.0f;
            if(!have_live)return failed("JOINT_ORIGIN_WORLD_BLOCKED");
            ++continuity_attempts;
            sweep_origin=*live;
            const auto occupied=sample(wuwa_self::add(sweep_origin,probe_step));
            if(query_failed)return failed("JOINT_EYE_ORIGIN_QUERY_INVALID");
            if(occupied.initial_overlap||occupied.blocking)return failed("JOINT_EYE_ORIGIN_BLOCKED");
            const bool has_cont=continuous&&now-tick_<=100&&wuwa_collision::distance(last_position_,*live)<=96.0f;
            if(has_cont&&wuwa_collision::distance(sweep_origin,last_position_)>0.01f){
                const auto path=sample(last_position_);
                if(query_failed)return failed("JOINT_WORLD_QUERY_INVALID");
                if(path.initial_overlap||path.blocking){
                    // Across a water surface or vault ledge the previous frame's path can cross the boundary
                    // even though the live masked head is already clear in open world space.
                    if(geometry.head_masked)blocked_origin_direct_head=true;
                    else return failed("JOINT_EYE_PATH_BLOCKED");
                }
            }else if(!has_cont){
                if(geometry.head_masked)blocked_origin_direct_head=true;
                else return failed("JOINT_ORIGIN_WORLD_BLOCKED");
            }
        }
        auto test=[&](const Vec& target,bool preserve_height=false)->std::optional<Vec>{
            if(!eligible(target)||out.queries>=query_limit||query_failed)return std::nullopt;
            const float distance=wuwa_collision::distance(sweep_origin,target);
            if(distance>2000)return std::nullopt;
            const auto hit=sample(target);
            if(query_failed)return std::nullopt;
            if(hit.initial_overlap)return std::nullopt;
            if(!hit.blocking)return target;
            if(distance<0.001f)return std::nullopt;
            const float fraction=std::max(0.0f,hit.time-last_skin/distance);
            const auto point=wuwa_self::add(sweep_origin,wuwa_self::mul(wuwa_self::sub(target,sweep_origin),fraction));
            if(preserve_height&&out.queries<query_limit){
                // A diagonal root sweep hits a vertical wall below the eye. Try
                // its horizontal displacement alone, validated from the same origin.
                const float rise=wuwa_self::dot(wuwa_self::sub(target,point),nominal.gravity_up);
                const auto level=wuwa_self::add(point,wuwa_self::mul(nominal.gravity_up,rise));
                if(!wall_limit)wall_limit=level;
                if(std::abs(rise)>0.1f&&eligible(level)){
                    const auto path=sample(level);
                    if(query_failed)return std::nullopt;
                    if(!path.blocking&&!path.initial_overlap){++level_retractions;return level;}
                }
            }
            return eligible(point)?std::optional<Vec>{point}:std::nullopt;
        };
        auto finish=[&](const Vec& point,bool held,const char* reason){
            auto accepted=point;
            const auto next=wuwa_self::sub(point,nominal.position);
            const auto change=wuwa_self::sub(next,previous);const float distance=wuwa_self::length(change);
            const float budget=std::clamp(static_cast<float>(now>=tick_?now-tick_:0)*0.18f,0.5f,4.0f);
            if(same&&distance>budget){
                // Smooth only when the intermediate point passes the same current body/world checks.
                if(out.queries<query_limit){
                    const auto start=wuwa_self::add(nominal.position,previous);
                    const auto middle=wuwa_self::add(start,wuwa_self::mul(change,budget/distance));
                    const auto step=test(middle,nominal.compact_world);
                    if(query_failed)return failed("JOINT_WORLD_QUERY_INVALID");
                    if(step&&wuwa_collision::distance(*step,start)<=budget+0.01f){
                        accepted=*step;++validated_temporal_steps;reason="JOINT_VALIDATED_TEMPORAL_STEP";
                    }else ++necessary_fast_steps;
                }else ++necessary_fast_steps;
            }
            if(blocked_origin&&!blocked_origin_direct_head){
                if(wuwa_collision::distance(last_position_,accepted)>0.01f){
                    sweep_origin=last_position_;
                    const auto path=sample(accepted);
                    if(query_failed)return failed("JOINT_WORLD_QUERY_INVALID");
                    if(path.initial_overlap||path.blocking)return failed("JOINT_EYE_STEP_BLOCKED");
                }
                ++continuity_recovered;reason="JOINT_CONTINUOUS_EYE_VALIDATED";
            }else if(blocked_origin_direct_head){
                ++continuity_recovered;reason="JOINT_LIVE_HEAD_ORIGIN_VALIDATED";
            }
            last_position_=accepted;last_swim_=nominal.swim_head_guard;
            if(nominal.swim_head_guard)last_swim_tick_=now;
            const auto correction=wuwa_self::sub(accepted,nominal.position);
            local_correction_=wuwa_head_rotation::rotate(wuwa_head_rotation::inverse(gravity),correction);
            max_correction=std::max(max_correction,wuwa_self::length(correction));
            if(same)max_correction_step=std::max(max_correction_step,wuwa_collision::distance(correction,previous));
            actor_=geometry.actor;mesh_=geometry.mesh;asset_=geometry.asset;generation_=generation;tick_=now;ready_=true;
            ++solved_frames;if(held)++held_frames;peak_queries=std::max(peak_queries,out.queries);
            head_origin_frames+=using_head_origin;
            eye_origin_frames+=using_eye_origin;
            out.position=accepted;out.valid=true;out.held=held;out.reason=reason;return out;
        };
        auto direct=test(nominal.position,nominal.compact_world);
        const bool try_projection=proposal&&wuwa_collision::distance(*proposal,nominal.position)>0.01f;
        if(!direct&&nominal.compact_world&&try_projection)
            direct=test(*proposal,true);
        if(!blocked_origin&&!query_failed&&(!direct||wuwa_collision::distance(*direct,nominal.position)>=0.01f)&&
           nominal.compact_world&&geometry.head_masked&&eye_origin&&
           wuwa_collision::finite(*eye_origin)&&wuwa_collision::distance(*eye_origin,nominal.position)<=24.001f&&
           wuwa_collision::distance(*eye_origin,origin)>0.125f&&wuwa_collision::distance(*eye_origin,origin)<=600){
            // A blocked root ray must not hold an old correction when the current eye is clear.
            const auto root_origin=sweep_origin;sweep_origin=*eye_origin;++eye_origin_attempts;
            const auto end=wuwa_self::add(sweep_origin,probe_step);
            const auto occupied=sample(end);
            if(query_failed)return failed("JOINT_EYE_ORIGIN_QUERY_INVALID");
            if(!occupied.blocking&&!occupied.initial_overlap){
                const auto eye_direct=test(nominal.position);
                if(query_failed)return failed("JOINT_WORLD_QUERY_INVALID");
                if(eye_direct&&(!direct||wuwa_collision::distance(*eye_direct,nominal.position)<0.01f)){
                    direct=eye_direct;using_eye_origin=true;
                }
            }else ++eye_origin_rejected;
            if(!using_eye_origin)sweep_origin=root_origin;
        }
        const bool nominal_clear=direct&&wuwa_collision::distance(*direct,nominal.position)<0.01f;
        if(query_failed)return failed("JOINT_WORLD_QUERY_INVALID");
        if(same&&wuwa_self::length(previous)>0.01f){
            // Start releasing on the first clear frame. A moving wall or a shrinking
            // body projection can also permit a smaller correction before full clearance.
            if(nominal_clear){
                const float blend=std::exp(-static_cast<float>(now-tick_)/75.0f);
                const auto released=test(wuwa_self::add(nominal.position,wuwa_self::mul(previous,blend)));
                if(query_failed)return failed("JOINT_WORLD_QUERY_INVALID");
                if(released)return finish(*released,false,"JOINT_VALIDATED_RELEASE");
            }else{
                const float limit=wuwa_self::length(previous)-0.1f;
                if(direct&&wuwa_collision::distance(*direct,nominal.position)<limit)
                    return finish(*direct,false,"JOINT_SMALLER_RETRACTION");
                if(!nominal.compact_world&&!direct&&proposal&&wuwa_collision::distance(*proposal,nominal.position)<limit){
                    const auto projected=test(*proposal);
                    if(query_failed)return failed("JOINT_WORLD_QUERY_INVALID");
                    if(projected&&wuwa_collision::distance(*projected,nominal.position)<limit)
                        return finish(*projected,false,"JOINT_SMALLER_PROJECTION");
                }
                const auto held=test(wuwa_self::add(nominal.position,previous),nominal.compact_world);
                if(held)return finish(*held,true,"JOINT_CURRENT_HEAD_CORRECTION_HELD");
            }
        }
        if(query_failed)return failed("JOINT_WORLD_QUERY_INVALID");
        if(direct)return finish(*direct,false,using_eye_origin?"JOINT_CURRENT_EYE_ORIGIN_VALIDATED":"JOINT_NOMINAL_OR_RETRACTION_VALIDATED");
        std::optional<Vec> best;
        float best_score=1.0e30f;
        auto consider=[&](const Vec& target){
            const auto point=test(target,nominal.compact_world);if(!point)return;
            const auto delta=wuwa_self::sub(*point,nominal.position);
            const float score=wuwa_self::length(delta)+(same?2.0f*wuwa_collision::distance(delta,previous):0);
            if(score<best_score){best=*point;best_score=score;}
        };
        if(!nominal.compact_world&&try_projection)consider(*proposal);
        const auto axes=wuwa_self::basis(nominal);
        if(nominal.compact_world&&!blocked_origin){
            if(wall_limit){
                // When a wall and the head compete for the same space, search
                // the contact height before taking a large step to either side.
                const auto radial=wuwa_self::sub(*wall_limit,sweep_origin);
                const auto& up=nominal.gravity_up;
                const Vec tangent{up[1]*radial[2]-up[2]*radial[1],up[2]*radial[0]-up[0]*radial[2],up[0]*radial[1]-up[1]*radial[0]};
                const float size=wuwa_self::length(tangent);
                const auto right=size>0.01f?wuwa_self::mul(tangent,1.0f/size):axes.right;
                const float sign=wuwa_self::dot(previous,up)>0?1.0f:-1.0f;
                for(float distance:{2.0f,4.0f,6.0f,8.0f}){
                    const auto vertical=wuwa_self::mul(up,sign*distance);
                    const auto lateral=wuwa_self::mul(right,distance);
                    consider(wuwa_self::add(*wall_limit,vertical));
                    consider(wuwa_self::sub(*wall_limit,vertical));
                    consider(wuwa_self::add(*wall_limit,lateral));
                    consider(wuwa_self::sub(*wall_limit,lateral));
                    if(query_failed||out.queries>=8)break;
                    if(best&&(!same||wuwa_collision::distance(wuwa_self::sub(*best,nominal.position),previous)<3.0f))break;
                }
            }
            for(float retreat:{2.0f,4.0f,7.0f,11.0f,16.0f}){
                if(query_failed||best||out.queries>=8)break;
                consider(wuwa_self::sub(nominal.position,wuwa_self::mul(axes.flat_forward,retreat)));
            }
        }
        const std::array<Vec,16> local{{{0,4,0},{0,-4,0},{0,8,0},{0,-8,0},
            {0,0,4},{0,0,-4},{0,16,0},{0,-16,0},
            {-8,16,0},{-8,-16,0},{-16,16,0},{-16,-16,0},
            {-8,8,4},{-8,-8,4},{-8,8,-4},{-8,-8,-4}}};
        // Keep the last viable side in a corner. Score both mirrored candidates
        // against this frame's geometry before increasing the search radius.
        for(size_t i=0;i<local.size();i+=2){
            if(out.queries>=query_limit||query_failed||(nominal.compact_world&&best))break;
            const bool negative=wuwa_self::dot(previous,local[i][1]!=0?axes.right:nominal.gravity_up)<0;
            for(bool second:{false,true}){
                const auto& offset=local[i+(negative!=second)];
                consider(wuwa_self::add(nominal.position,wuwa_self::add(wuwa_self::mul(axes.flat_forward,offset[0]),
                    wuwa_self::add(wuwa_self::mul(axes.right,offset[1]),wuwa_self::mul(nominal.gravity_up,offset[2])))));
            }
        }
        if(best&&!query_failed)return finish(*best,false,"JOINT_BOUNDED_RECOVERY_VALIDATED");
        if(!blocked_origin&&!query_failed){
            // A root-to-eye sweep can cross a surface below the physical head. Prove head-side
            // occupancy and the new head-to-eye segment instead of reusing an old world result.
            Vec head{};unsigned heads{};
            for(size_t i=0;i<geometry.count;++i)if(std::strcmp(geometry.parts[i].label,"HEAD")==0){
                head=geometry.parts[i].a;++heads;
            }
            if(heads==1&&wuwa_collision::distance(head,origin)<=600&&wuwa_collision::distance(head,origin)>0.125f){
                query_limit=22;sweep_origin=head;++head_origin_attempts;
                const auto end=wuwa_self::add(head,probe_step);
                const auto hit=sample(end);
                if(query_failed)return failed("JOINT_HEAD_ORIGIN_QUERY_INVALID");
                if(!hit.blocking&&!hit.initial_overlap){
                    using_head_origin=true;
                    const auto head_direct=test(nominal.position,nominal.compact_world);
                    if(head_direct)return finish(*head_direct,false,"JOINT_CURRENT_HEAD_ORIGIN_VALIDATED");
                    if(proposal&&wuwa_collision::distance(*proposal,nominal.position)>0.01f){
                        const auto projected=test(*proposal,nominal.compact_world);
                        if(projected)return finish(*projected,false,"JOINT_CURRENT_HEAD_ORIGIN_VALIDATED");
                    }
                    for(float z:{4.0f,-4.0f}){
                        const auto vertical=test(wuwa_self::add(nominal.position,wuwa_self::mul(nominal.gravity_up,z)),nominal.compact_world);
                        if(vertical)return finish(*vertical,false,"JOINT_CURRENT_HEAD_ORIGIN_VALIDATED");
                    }
                    for(float retreat:{4.0f,8.0f,12.0f}){
                        const auto backed=test(wuwa_self::sub(nominal.position,wuwa_self::mul(axes.flat_forward,retreat)),nominal.compact_world);
                        if(backed)return finish(*backed,false,"JOINT_CURRENT_HEAD_ORIGIN_VALIDATED");
                    }
                    // When squeezed between a wall and raised climbing/vaulting arms, keep a
                    // world-verified first-person point instead of ejecting to third-person stock.
                    if(nominal.compact_world&&!query_failed){
                        auto test_world_only=[&](const Vec& target)->std::optional<Vec>{
                            if(!wuwa_collision::finite(target)||out.queries>=query_limit||query_failed)return std::nullopt;
                            if(surface_floor&&(!std::isfinite(*surface_floor)||target[2]<*surface_floor))return std::nullopt;
                            const float dist=wuwa_collision::distance(sweep_origin,target);
                            if(dist>2000)return std::nullopt;
                            if(dist<0.01f){
                                const auto off=wuwa_self::sub(target,nominal.position);
                                return wuwa_self::length(off)<=24.001f?std::optional<Vec>{target}:std::nullopt;
                            }
                            const auto h=sample(target);
                            if(query_failed||h.initial_overlap)return std::nullopt;
                            Vec pt=target;
                            if(h.blocking){
                                const float frac=std::max(0.0f,h.time-last_skin/dist);
                                pt=wuwa_self::add(sweep_origin,wuwa_self::mul(wuwa_self::sub(target,sweep_origin),frac));
                            }
                            if(surface_floor&&pt[2]<*surface_floor)return std::nullopt;
                            if(wuwa_self::length(wuwa_self::sub(pt,nominal.position))>24.001f)return std::nullopt;
                            return pt;
                        };
                        if(const auto w_nom=test_world_only(nominal.position))
                            return finish(*w_nom,false,"JOINT_HEAD_WALL_SQUEEZE_SAFE");
                        if(const auto w_up=test_world_only(wuwa_self::add(head,wuwa_self::mul(nominal.gravity_up,6.0f))))
                            return finish(*w_up,false,"JOINT_HEAD_WALL_SQUEEZE_SAFE");
                        if(const auto w_head=test_world_only(head))
                            return finish(*w_head,false,"JOINT_HEAD_WALL_SQUEEZE_SAFE");
                    }
                }else ++head_origin_rejected;
            }
        }
        if(!query_failed)++no_bounded_point;
        return failed(query_failed?"JOINT_WORLD_QUERY_INVALID":"JOINT_NO_BOUNDED_WORLD_AND_BODY_POINT");
    }
    void report_failures(std::ostream& file)const{
        auto number=[&](float value){if(std::isfinite(value))file<<value;else file<<"null";};
        auto vec=[&](const Vec& v){file<<'[';for(size_t i=0;i<3;++i){if(i)file<<',';number(v[i]);}file<<']';};
        file<<"\"joint_failure_context_count\":"<<failure_count_<<",\"joint_failure_contexts\":[";
        const auto count=std::min<uint64_t>(failure_count_,failures_.size());
        for(uint64_t i=0;i<count;++i){if(i)file<<',';const auto& f=failures_[(failure_count_-count+i)%failures_.size()];
            file<<"{\"tick\":"<<f.tick<<",\"generation\":"<<f.generation<<",\"reason\":\""<<f.reason
                <<"\",\"bounds_rejected\":"<<f.bounds_rejected<<",\"body_rejected\":"<<f.body_rejected<<",\"origin\":";vec(f.origin);
            file<<",\"nominal\":";vec(f.nominal.position);file<<",\"pitch\":";number(f.nominal.pitch);
            file<<",\"yaw\":";number(f.nominal.yaw);file<<",\"fov\":";number(f.nominal.fov);
            file<<",\"aspect\":";number(f.nominal.aspect);
            file<<",\"action_kind\":"<<f.action_kind
                <<",\"swim_head_guard\":"<<(f.nominal.swim_head_guard?"true":"false")
                <<",\"compact_world\":"<<(f.nominal.compact_world?"true":"false")
                <<",\"head_masked\":"<<(f.geometry.head_masked?"true":"false")
                <<",\"physical_only\":"<<(f.nominal.physical_only?"true":"false")
                <<",\"full_rotation\":"<<(f.nominal.full_rotation?"true":"false")<<",\"roll\":";number(f.nominal.roll);
            file<<",\"water_actor\":"<<f.water_actor<<",\"actor\":"<<f.geometry.actor<<",\"mesh\":"<<f.geometry.mesh<<",\"asset\":"<<f.geometry.asset<<",\"parts\":[";
            for(size_t p=0;p<std::min(f.geometry.count,f.geometry.parts.size());++p){if(p)file<<',';const auto& c=f.geometry.parts[p];
                file<<"{\"label\":\""<<c.label<<"\",\"a\":";vec(c.a);file<<",\"b\":";vec(c.b);file<<",\"radius\":";number(c.radius);file<<'}';}
            file<<"],\"probes\":[";
            for(unsigned p=0;p<f.count;++p){if(p)file<<',';const auto& q=f.probes[p];file<<"{\"from\":";vec(q.from);
                file<<",\"target\":";vec(q.target);file<<",\"valid\":"<<(q.hit.valid?"true":"false")
                    <<",\"blocking\":"<<(q.hit.blocking?"true":"false")<<",\"initial_overlap\":"<<(q.hit.initial_overlap?"true":"false")
                    <<",\"time\":";number(q.hit.time);file<<'}';}
            file<<"]}";
        }
        file<<"],";
    }
};
}
